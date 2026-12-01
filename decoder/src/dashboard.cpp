#include "freedv/dashboard.hpp"

#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include "freedv/io_deadline.hpp"
#include <fftw3.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <cstdlib>
#include <cctype>
#include <ctime>
#include <deque>
#include <fstream>
#include <iomanip>
#include <map>
#include <mutex>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#ifdef __linux__
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace asio = boost::asio;
namespace beast = boost::beast;
namespace http = beast::http;
namespace websocket = beast::websocket;
using tcp = asio::ip::tcp;
using json = nlohmann::json;

namespace kfd {
namespace {

constexpr std::size_t kFftSize = 1024;
constexpr std::size_t kBins = kFftSize / 2;
constexpr std::size_t kAudioRingSize = 32768;

std::string env_or(const char* name, const char* fallback) {
  const char* value = std::getenv(name);
  return value ? value : fallback;
}

bool env_bool(const char* name, bool fallback) {
  const std::string value = env_or(name, fallback ? "1" : "0");
  return value == "1" || value == "true" || value == "yes" || value == "on";
}

unsigned env_unsigned(const char* name, unsigned fallback, unsigned low, unsigned high) {
  try {
    return std::clamp(static_cast<unsigned>(std::stoul(env_or(name, ""))), low, high);
  } catch (...) {
    return fallback;
  }
}

std::string read_file(const std::string& path) {
  std::ifstream input(path, std::ios::binary);
  if (!input) throw std::runtime_error("unable to read dashboard file: " + path);
  std::ostringstream output;
  output << input.rdbuf();
  return output.str();
}

void put_u16(std::vector<uint8_t>& output, std::size_t offset, uint16_t value) {
  output[offset] = static_cast<uint8_t>(value & 0xff);
  output[offset + 1] = static_cast<uint8_t>((value >> 8) & 0xff);
}

void put_u32(std::vector<uint8_t>& output, std::size_t offset, uint32_t value) {
  for (unsigned i = 0; i < 4; i++) output[offset + i] = static_cast<uint8_t>(value >> (8 * i));
}

template <typename T>
void json_optional(json& output, const char* name, const std::optional<T>& value) {
  if (value) output[name] = *value;
  else output[name] = nullptr;
}

http::response<http::string_body> response(http::status status, unsigned version,
                                           const std::string& content_type,
                                           std::string body) {
  http::response<http::string_body> result{status, version};
  result.set(http::field::server, "freedv-dashboard/" FREEDV_RELEASE_STRING);
  result.set(http::field::content_type, content_type);
  result.set(http::field::cache_control, "no-store");
  result.set("X-Content-Type-Options", "nosniff");
  result.set("X-Frame-Options", "DENY");
  result.set("Referrer-Policy", "no-referrer");
  result.set("Permissions-Policy", "camera=(), microphone=(), geolocation=()");
  result.set("Cross-Origin-Resource-Policy", "same-origin");
  result.set("Content-Security-Policy",
             "default-src 'self'; script-src 'self'; style-src 'self'; connect-src 'self'");
  result.keep_alive(false);
  result.body() = std::move(body);
  result.prepare_payload();
  return result;
}

void write_response(tcp::socket& socket, http::response<http::string_body> result) {
  kfd::timed_io(socket, [&](auto cb) { http::async_write(socket, result, cb); });
}

void lower_current_thread_priority() {
#ifdef __linux__
  (void)setpriority(PRIO_PROCESS, static_cast<id_t>(syscall(SYS_gettid)), 5);
#endif
}

class FftEncoder {
 public:
  FftEncoder() {
    constexpr float pi = 3.14159265358979323846f;
    for (std::size_t i = 0; i < kFftSize; i++)
      window_[i] = 0.5f - 0.5f * std::cos(2.0f * pi * i / (kFftSize - 1));
    plan_ = fftwf_plan_dft_r2c_1d(static_cast<int>(kFftSize), input_.data(),
                                   spectrum_.data(), FFTW_ESTIMATE);
    if (!plan_) throw std::runtime_error("unable to create dashboard FFT plan");
  }

  ~FftEncoder() { fftwf_destroy_plan(plan_); }
  FftEncoder(const FftEncoder&) = delete;
  FftEncoder& operator=(const FftEncoder&) = delete;

  std::vector<uint8_t> encode(const int16_t* samples, std::size_t count,
                              uint32_t sample_rate, uint32_t sequence,
                              uint8_t flags) {
    if (!samples || count < kFftSize || sample_rate == 0)
      throw std::invalid_argument("dashboard FFT requires 1024 samples and a sample rate");
    const int16_t* source = samples + count - kFftSize;
    for (std::size_t i = 0; i < kFftSize; i++)
      input_[i] = static_cast<float>(source[i]) * window_[i];
    fftwf_execute(plan_);

    std::vector<uint8_t> frame(16 + kBins);
    frame[0] = 'F'; frame[1] = 'D'; frame[2] = 'W'; frame[3] = 'F';
    frame[4] = 1;
    frame[5] = flags;
    put_u16(frame, 6, static_cast<uint16_t>(kBins));
    put_u32(frame, 8, sample_rate);
    put_u32(frame, 12, sequence);
    const float normalization = 2.0f / (kFftSize * 32768.0f * 0.5f);
    for (std::size_t i = 0; i < kBins; i++) {
      const float magnitude = std::hypot(spectrum_[i][0], spectrum_[i][1]) * normalization;
      const float db = std::clamp(20.0f * std::log10(std::max(magnitude, 1.0e-6f)),
                                  -120.0f, 0.0f);
      frame[16 + i] = static_cast<uint8_t>(
          std::lround((db + 120.0f) * 255.0f / 120.0f));
    }
    return frame;
  }

 private:
  std::array<float, kFftSize> window_{};
  std::array<float, kFftSize> input_{};
  std::array<fftwf_complex, kBins + 1> spectrum_{};
  fftwf_plan plan_ = nullptr;
};

}  // namespace

nlohmann::json dashboard_reporter_activity(const std::string& path, int64_t now) {
  json output = {{"state", "unavailable"}, {"updated", nullptr},
                 {"transmitters", json::array()}, {"receptions", json::array()}};
  try {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input || input.tellg() <= 0 || input.tellg() > 65536) return output;
    input.seekg(0);
    const auto source = json::parse(input);
    const auto updated = source.value("updated", int64_t{0});
    if (source.value("version", 0) != 1 || updated <= 0 || updated > now + 30 || now - updated > 120) {
      output["state"] = "stale";
      return output;
    }
    output["updated"] = updated;
    output["state"] = source.value("connected", false) ? "online" : "offline";
    if (output["state"] != "online") return output;
    const auto label = [](const json& row, const char* field, bool empty = false) {
      if (!row.contains(field) || row[field].is_null()) return empty;
      if (!row[field].is_string()) return false;
      const auto& value = row[field].get_ref<const std::string&>();
      return (empty || !value.empty()) && value.size() <= 31 &&
          std::all_of(value.begin(), value.end(), [](unsigned char c) {
            return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '/';
          });
    };
    const auto frequency = [](const json& row) -> json {
      if (!row.contains("frequency_hz") || !row["frequency_hz"].is_number_integer()) return nullptr;
      const auto hz = row["frequency_hz"].get<int64_t>();
      return hz >= 100000 && hz <= 100000000000LL ? json(hz) : json(nullptr);
    };
    for (const char* group : {"transmitters", "receptions"}) {
      if (!source.contains(group) || !source[group].is_array()) continue;
      unsigned examined = 0;
      for (const auto& row : source[group]) {
        if (++examined > 64) break;
        if (!row.is_object() || !label(row, "mode")) continue;
        if (std::string(group) == "transmitters") {
          if (!label(row, "callsign") || frequency(row).is_null()) continue;
          output[group].push_back({{"callsign", row["callsign"]}, {"mode", row["mode"]},
                                   {"frequency_hz", frequency(row)}});
        } else {
          if (!label(row, "receiver_callsign") || !label(row, "heard_callsign", true)) continue;
          const auto timestamp = row.value("timestamp", int64_t{0});
          if (timestamp <= 0 || timestamp > now + 30 || now - timestamp > 600) continue;
          json snr = nullptr;
          if (row.contains("snr_db") && !row["snr_db"].is_null()) {
            if (!row["snr_db"].is_number()) continue;
            const auto value = row["snr_db"].get<double>();
            if (!std::isfinite(value) || value < -50 || value > 100) continue;
            snr = value;
          }
          output[group].push_back({{"receiver_callsign", row["receiver_callsign"]},
              {"heard_callsign", row.value("heard_callsign", json(nullptr))},
              {"mode", row["mode"]}, {"snr_db", snr}, {"frequency_hz", frequency(row)},
              {"timestamp", std::min(timestamp, now)}});
        }
        if (output[group].size() >= (std::string(group) == "transmitters" ? 16U : 32U)) break;
      }
    }
  } catch (...) {
    output = {{"state", "unavailable"}, {"updated", nullptr},
              {"transmitters", json::array()}, {"receptions", json::array()}};
  }
  return output;
}

DashboardConfig dashboard_config_from_environment() {
  DashboardConfig config;
  config.enabled = env_bool("FREEDV_DASHBOARD_ENABLED", true);
  config.bind_address = env_or("FREEDV_DASHBOARD_BIND", "0.0.0.0");
  config.port = static_cast<uint16_t>(
      env_unsigned("FREEDV_DASHBOARD_PORT", 8076, 1024, 65535));
  config.asset_directory = env_or("FREEDV_DASHBOARD_ASSET_DIR",
                                   "/usr/local/share/freedv-dashboard/current");
  config.history_seconds = env_unsigned("FREEDV_DASHBOARD_HISTORY_SECONDS", 600, 60, 3600);
  config.waterfall_fps = env_unsigned("FREEDV_DASHBOARD_WATERFALL_FPS", 10, 1, 10);
  config.capture_seconds = env_unsigned("FREEDV_DIAGNOSTIC_CAPTURE_SECONDS", 60, 0, 300);
  config.public_enabled = env_bool("FREEDV_PUBLIC_DASHBOARD_ENABLED", false);
  config.public_bind_address = env_or("FREEDV_PUBLIC_DASHBOARD_BIND", "127.0.0.1");
  config.public_port = static_cast<uint16_t>(
      env_unsigned("FREEDV_PUBLIC_DASHBOARD_PORT", 8077, 1024, 65535));
  config.public_asset_directory = env_or(
      "FREEDV_PUBLIC_DASHBOARD_ASSET_DIR", "/usr/local/share/freedv-public-dashboard/current");
  config.public_max_clients = env_unsigned(
      "FREEDV_PUBLIC_DASHBOARD_MAX_CLIENTS", 16, 1, 128);
  return config;
}

std::vector<uint8_t> dashboard_fft_frame(const int16_t* samples, std::size_t count,
                                         uint32_t sample_rate, uint32_t sequence,
                                         uint8_t flags) {
  FftEncoder encoder;
  return encoder.encode(samples, count, sample_rate, sequence, flags);
}

struct Dashboard::Impl : std::enable_shared_from_this<Dashboard::Impl> {
  explicit Impl(DashboardConfig input, StatusProvider status)
      : config(std::move(input)), provider(std::move(status)), audio(kAudioRingSize) {}

  DashboardConfig config;
  StatusProvider provider;
  std::atomic<bool> stopping{false};
  std::atomic<bool> started{false};
  std::atomic<uint64_t> audio_write{0};
  std::atomic<uint64_t> audio_read{0};
  std::atomic<uint64_t> spectrum_drops{0};
  std::atomic<uint64_t> waterfall_frames{0};
  std::atomic<uint64_t> dashboard_clients{0};
  std::atomic<uint64_t> public_clients{0};
  std::atomic<unsigned> management_workers{0}, public_workers{0};
  std::vector<int16_t> audio;
  std::atomic<uint32_t> audio_rate{12000};
  std::thread server_thread;
  std::thread public_server_thread;
  std::thread fft_thread;
  std::thread history_thread;
  asio::io_context server_ioc;
  std::shared_ptr<tcp::acceptor> acceptor;
  std::shared_ptr<tcp::acceptor> public_acceptor;
  std::mutex frame_mutex;
  std::vector<uint8_t> latest_frame;
  uint32_t latest_sequence = 0;
  // Seed the browser relay sequence from wall time so a process restart does
  // not require a long-running viewer to wait for the old counter to catch up.
  const uint64_t proxy_sequence_origin = static_cast<uint64_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::system_clock::now().time_since_epoch()).count());
  std::mutex state_mutex;
  json session = {{"active", false}};
  std::deque<json> history;
  std::mutex capture_mutex;
  std::vector<int16_t> capture;
  uint64_t capture_write = 0;
  uint32_t capture_rate = 0;
  std::string index_html;
  std::string app_js;
  std::string styles_css;
  std::string public_index_html;
  std::string public_app_js;
  std::string public_styles_css;

  json status_json() {
    json output = provider ? provider() : json::object();
    {
      std::lock_guard<std::mutex> lock(state_mutex);
      output["session"] = session;
    }
    const auto queued = audio_write.load(std::memory_order_acquire) -
                        audio_read.load(std::memory_order_acquire);
    json capture_status;
    {
      std::lock_guard<std::mutex> lock(capture_mutex);
      const auto samples = std::min<uint64_t>(capture_write, capture.size());
      capture_status = {{"enabled", config.capture_seconds != 0},
                        {"available", samples != 0},
                        {"sample_rate", capture_rate},
                        {"samples", samples},
                        {"seconds", capture_rate ? samples / static_cast<double>(capture_rate) : 0.0}};
    }
    output["dashboard"] = {{"enabled", config.enabled}, {"release", FREEDV_RELEASE_STRING},
                            {"clients", dashboard_clients.load()},
                            {"public_enabled", config.public_enabled},
                            {"public_clients", public_clients.load()},
                            {"waterfall_frames", waterfall_frames.load()},
                            {"spectrum_drops", spectrum_drops.load()},
                            {"capture", std::move(capture_status)},
                            {"audio_queue_ms", audio_rate.load() ?
                                queued * 1000.0 / audio_rate.load() : 0.0}};
    // Management-only public Reporter data. Never add this to the spectator
    // allowlist; file parsing happens here, outside the decoder/audio callback.
    output["reporter_activity"] = dashboard_reporter_activity(
        env_or("FREEDV_REPORTER_FREQUENCIES_FILE", "/run/freedv-reporter/frequencies.json"),
        std::time(nullptr));
    return output;
  }

  json public_status_json() {
    const auto full = status_json();
    json safe_session = {{"active", false}};
    if (full.contains("session") && full["session"].is_object()) {
      const auto& source = full["session"];
      for (const char* key : {"active", "mode", "frequency_hz", "input_rate", "test",
                              "sync", "snr_db", "frequency_offset_hz"}) {
        if (source.contains(key)) safe_session[key] = source[key];
      }
    }
    return {{"version", 1},
            {"release", full.value("release", "unknown")},
            {"kiwi_connected", full.value("kiwi_connected", false)},
            {"session", std::move(safe_session)}};
  }

  json public_history_json() {
    json safe = json::array();
    std::lock_guard<std::mutex> lock(state_mutex);
    for (const auto& source : history) {
      json sample;
      for (const char* key : {"timestamp_ms", "sync", "snr_db", "frequency_offset_hz"}) {
        if (source.contains(key)) sample[key] = source[key];
      }
      safe.push_back(std::move(sample));
    }
    return safe;
  }

  std::string capture_wav() {
    std::lock_guard<std::mutex> lock(capture_mutex);
    const std::size_t samples = static_cast<std::size_t>(
        std::min<uint64_t>(capture_write, capture.size()));
    if (!samples || !capture_rate) return {};
    const std::size_t data_bytes = samples * sizeof(int16_t);
    std::string wav(44 + data_bytes, '\0');
    auto put16 = [&wav](std::size_t offset, uint16_t value) {
      wav[offset] = static_cast<char>(value & 0xff);
      wav[offset + 1] = static_cast<char>((value >> 8) & 0xff);
    };
    auto put32 = [&wav](std::size_t offset, uint32_t value) {
      for (unsigned i = 0; i < 4; i++) wav[offset + i] = static_cast<char>(value >> (8 * i));
    };
    std::memcpy(wav.data(), "RIFF", 4);
    put32(4, static_cast<uint32_t>(36 + data_bytes));
    std::memcpy(wav.data() + 8, "WAVEfmt ", 8);
    put32(16, 16);
    put16(20, 1);
    put16(22, 1);
    put32(24, capture_rate);
    put32(28, capture_rate * 2);
    put16(32, 2);
    put16(34, 16);
    std::memcpy(wav.data() + 36, "data", 4);
    put32(40, static_cast<uint32_t>(data_bytes));
    const uint64_t first = capture_write > capture.size() ? capture_write - capture.size() : 0;
    for (std::size_t i = 0; i < samples; i++) {
      const uint16_t value = static_cast<uint16_t>(capture[(first + i) % capture.size()]);
      wav[44 + 2 * i] = static_cast<char>(value & 0xff);
      wav[45 + 2 * i] = static_cast<char>((value >> 8) & 0xff);
    }
    return wav;
  }

  json history_json() {
    std::lock_guard<std::mutex> lock(state_mutex);
    return history;
  }

  void websocket_stream(tcp::socket socket, http::request<http::string_body> request,
                        std::atomic<uint64_t>& clients) {
    struct ClientGuard {
      std::atomic<uint64_t>& value;
      ~ClientGuard() { value--; }
    } client_guard{clients};
    beast::tcp_stream stream(std::move(socket));
    websocket::stream<beast::tcp_stream> ws(std::move(stream));
    ws.read_message_max(3);
    auto& peer = beast::get_lowest_layer(ws).socket();
    uint32_t sent = 0;
    auto next_heartbeat = std::chrono::steady_clock::now();
    try {
      timed_io(peer, [&](auto cb) { ws.async_accept(request, cb); });
      while (!stopping.load()) {
        std::vector<uint8_t> frame;
        uint32_t sequence = 0;
        {
          std::lock_guard<std::mutex> lock(frame_mutex);
          sequence = latest_sequence;
          if (sequence != sent) frame = latest_frame;
        }
        if (!frame.empty()) {
          ws.binary(true);
          timed_io(peer, [&](auto cb) { ws.async_write(asio::buffer(frame), cb); });
          sent = sequence;
        } else if (std::chrono::steady_clock::now() >= next_heartbeat) {
          ws.text(true);
          timed_io(peer, [&](auto cb) { ws.async_write(asio::buffer("ping", 4), cb); });
        } else {
          std::this_thread::sleep_for(std::chrono::milliseconds(50));
          continue;
        }
        next_heartbeat = std::chrono::steady_clock::now() +
                         std::chrono::seconds(config.websocket_heartbeat_seconds);
        beast::flat_buffer acknowledgement;
        timed_io(peer, [&](auto cb) { ws.async_read(acknowledgement, cb); });
        if (!ws.got_text() || beast::buffers_to_string(acknowledgement.data()) != "ack")
          break;
      }
    } catch (...) {}
  }

  void handle(tcp::socket socket, bool public_view) {
    try {
      auto request = read_request(socket);
      const std::string target = request.target().to_string();
      if (target == "/api/v1/stream" && websocket::is_upgrade(request)) {
        auto& clients = public_view ? public_clients : dashboard_clients;
        const uint64_t previous = clients.fetch_add(1);
        if (public_view && previous >= config.public_max_clients) {
          clients--;
          write_response(socket, response(http::status::too_many_requests, request.version(),
                                          "application/json", "{\"error\":\"viewer-limit\"}\n"));
          return;
        }
        websocket_stream(std::move(socket), std::move(request), clients);
        return;
      }
      if ((target == "/" || target == "/index.html") && request.method() == http::verb::get) {
        write_response(socket, response(http::status::ok, request.version(), "text/html; charset=utf-8",
                                        public_view ? public_index_html : index_html));
      } else if (target == "/app.js" && request.method() == http::verb::get) {
        write_response(socket, response(http::status::ok, request.version(), "text/javascript; charset=utf-8",
                                        public_view ? public_app_js : app_js));
      } else if (target == "/styles.css" && request.method() == http::verb::get) {
        write_response(socket, response(http::status::ok, request.version(), "text/css; charset=utf-8",
                                        public_view ? public_styles_css : styles_css));
      } else if (target == "/api/v1/status" && request.method() == http::verb::get) {
        write_response(socket, response(http::status::ok, request.version(), "application/json",
                                        (public_view ? public_status_json() : status_json()).dump() + "\n"));
      } else if (target == "/api/v1/history" && request.method() == http::verb::get) {
        write_response(socket, response(http::status::ok, request.version(), "application/json",
                                        (public_view ? public_history_json() : history_json()).dump() + "\n"));
      } else if (!public_view && target == "/api/v1/capture.wav" &&
                 request.method() == http::verb::get) {
        auto wav = capture_wav();
        const bool available = !wav.empty();
        const auto status = available ? http::status::ok : http::status::not_found;
        const char* type = available ? "audio/wav" : "application/json";
        if (!available) wav = "{\"error\":\"capture-unavailable\"}\n";
        write_response(socket, response(status, request.version(), type, std::move(wav)));
      } else {
        write_response(socket, response(http::status::not_found, request.version(),
                                        "application/json", "{\"error\":\"not-found\"}\n"));
      }
      beast::error_code ignored;
      socket.shutdown(tcp::socket::shutdown_send, ignored);
    } catch (...) {}
  }

  void server_loop(const std::shared_ptr<tcp::acceptor>& listener, bool public_view) {
    while (!stopping.load()) {
      try {
        auto io = std::make_shared<asio::io_context>();
        tcp::socket socket(*io);
        listener->accept(socket);
        auto& workers = public_view ? public_workers : management_workers;
        const unsigned limit = public_view ? config.public_max_clients + 4 : 16;
        if (workers.load() >= limit) continue;
        auto self = shared_from_this();
        ++workers;
        try {
        std::thread([self, io, socket = std::move(socket), public_view]() mutable {
          self->handle(std::move(socket), public_view);
          --(public_view ? self->public_workers : self->management_workers);
        }).detach();
        } catch (const std::system_error&) { --workers; }
      } catch (const boost::system::system_error& error) {
        if (!stopping.load()) throw;
      }
    }
  }

  void fft_loop() {
    lower_current_thread_priority();
    FftEncoder encoder;
    uint32_t sequence = 0;
    const auto delay = std::chrono::milliseconds(1000 / config.waterfall_fps);
    while (!stopping.load()) {
      const uint64_t write = audio_write.load(std::memory_order_acquire);
      const uint64_t read = audio_read.load(std::memory_order_relaxed);
      if (write - read >= kFftSize) {
        std::array<int16_t, kFftSize> samples{};
        const uint64_t start = write - kFftSize;
        for (std::size_t i = 0; i < kFftSize; i++) samples[i] = audio[(start + i) % audio.size()];
        audio_read.store(write, std::memory_order_release);
        uint8_t flags = 0;
        {
          std::lock_guard<std::mutex> lock(state_mutex);
          if (session.value("active", false)) flags |= 1;
          if (session.value("sync", false)) flags |= 2;
        }
        auto frame = encoder.encode(samples.data(), samples.size(), audio_rate.load(),
                                    ++sequence, flags);
        {
          std::lock_guard<std::mutex> lock(frame_mutex);
          latest_sequence = sequence;
          latest_frame = std::move(frame);
        }
        waterfall_frames++;
      }
      std::this_thread::sleep_for(delay);
    }
  }

  void history_loop() {
    while (!stopping.load()) {
      const auto status = status_json();
      json sample = {{"timestamp_ms", std::chrono::duration_cast<std::chrono::milliseconds>(
                         std::chrono::system_clock::now().time_since_epoch()).count()},
                     {"sync", status["session"].value("sync", false)},
                     {"snr_db", status["session"].value("snr_db", 0.0)},
                     {"frequency_offset_hz", status["session"].value("frequency_offset_hz", 0.0)},
                     {"audio_queue_ms", status["dashboard"].value("audio_queue_ms", 0.0)},
                     {"decode_seconds_total", status.value("decode_seconds_total", 0.0)},
                     {"snd_frames_total", status.value("snd_frames_total", 0)},
                     {"decoded_frames_total", status.value("decoded_frames_total", 0)},
                     {"dropped_frames_total", status.value("dropped_frames_total", 0)}};
      {
        std::lock_guard<std::mutex> lock(state_mutex);
        history.push_back(std::move(sample));
        while (history.size() > config.history_seconds) history.pop_front();
      }
      for (unsigned i = 0; i < 10 && !stopping.load(); i++)
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
  }

  void start() {
    if (!config.enabled || started.exchange(true)) return;
    index_html = read_file(config.asset_directory + "/index.html");
    app_js = read_file(config.asset_directory + "/app.js");
    styles_css = read_file(config.asset_directory + "/styles.css");
    const auto address = asio::ip::make_address(config.bind_address);
    acceptor = std::make_shared<tcp::acceptor>(server_ioc, tcp::endpoint(address, config.port));
    auto self = shared_from_this();
    server_thread = std::thread([self] { self->server_loop(self->acceptor, false); });
    if (config.public_enabled) {
      public_index_html = read_file(config.public_asset_directory + "/index.html");
      public_app_js = read_file(config.public_asset_directory + "/app.js");
      public_styles_css = read_file(config.public_asset_directory + "/styles.css");
      const auto public_address = asio::ip::make_address(config.public_bind_address);
      public_acceptor = std::make_shared<tcp::acceptor>(
          server_ioc, tcp::endpoint(public_address, config.public_port));
      public_server_thread = std::thread(
          [self] { self->server_loop(self->public_acceptor, true); });
    }
    fft_thread = std::thread([self] { self->fft_loop(); });
    history_thread = std::thread([self] { self->history_loop(); });
  }

  void stop() {
    if (!started.load() || stopping.exchange(true)) return;
    // A synchronous accept is not guaranteed to unblock when another thread
    // closes the acceptor. Wake it with a local connection before joining.
    try {
      asio::io_context wake_ioc;
      tcp::socket wake_socket(wake_ioc);
      const std::string wake_address = config.bind_address == "::" ? "::1" :
          config.bind_address == "0.0.0.0" ? "127.0.0.1" : config.bind_address;
      wake_socket.connect(tcp::endpoint(asio::ip::make_address(wake_address), config.port));
      beast::error_code wake_ignored;
      wake_socket.close(wake_ignored);
    } catch (...) {}
    if (config.public_enabled) {
      try {
        asio::io_context wake_ioc;
        tcp::socket wake_socket(wake_ioc);
        const std::string wake_address = config.public_bind_address == "::" ? "::1" :
            config.public_bind_address == "0.0.0.0" ? "127.0.0.1" : config.public_bind_address;
        wake_socket.connect(tcp::endpoint(asio::ip::make_address(wake_address), config.public_port));
        beast::error_code wake_ignored;
        wake_socket.close(wake_ignored);
      } catch (...) {}
    }
    beast::error_code ignored;
    if (acceptor) acceptor->close(ignored);
    if (public_acceptor) public_acceptor->close(ignored);
    if (server_thread.joinable()) server_thread.join();
    if (public_server_thread.joinable()) public_server_thread.join();
    if (fft_thread.joinable()) fft_thread.join();
    if (history_thread.joinable()) history_thread.join();
  }
};

Dashboard::Dashboard(DashboardConfig config, StatusProvider provider)
    : impl_(std::make_shared<Impl>(std::move(config), std::move(provider))) {}
Dashboard::~Dashboard() { stop(); }
void Dashboard::start() { impl_->start(); }
void Dashboard::stop() { impl_->stop(); }
bool Dashboard::enabled() const { return impl_->config.enabled; }

nlohmann::json Dashboard::proxy_spectrum() {
  std::unique_lock<std::mutex> lock(impl_->frame_mutex, std::try_to_lock);
  if (!lock.owns_lock() || impl_->latest_frame.size() != 528) return nullptr;
  const auto& frame = impl_->latest_frame;
  static const char digits[] = "0123456789abcdef";
  std::string bins;
  bins.reserve(512);
  // Pairwise peak preserves narrow carriers, while halving relay bandwidth.
  for (std::size_t i = 16; i < frame.size(); i += 2) {
    const uint8_t value = static_cast<uint8_t>(
        (static_cast<unsigned>(std::max(frame[i], frame[i + 1])) * 120 + 127) / 255);
    bins.push_back(digits[value >> 4]);
    bins.push_back(digits[value & 15]);
  }
  uint32_t rate = 0;
  for (unsigned i = 0; i < 4; ++i) rate |= static_cast<uint32_t>(frame[8 + i]) << (8 * i);
  return {{"version", 1}, {"sequence", impl_->proxy_sequence_origin + impl_->latest_sequence},
          {"sample_rate", rate}, {"bins", std::move(bins)}};
}

void Dashboard::session_started(uint64_t generation, int rx_channel, const std::string& mode,
                                uint64_t frequency_hz, uint32_t input_rate, bool test,
                                const std::string& backend) {
  {
    std::lock_guard<std::mutex> lock(impl_->frame_mutex);
    impl_->latest_frame.clear();
  }
  {
    std::lock_guard<std::mutex> lock(impl_->state_mutex);
    impl_->session = {{"active", true}, {"generation", generation}, {"rx_channel", rx_channel},
                      {"mode", mode}, {"frequency_hz", frequency_hz},
                      {"input_rate", input_rate}, {"test", test}, {"backend", backend},
                      {"sync", false}, {"snr_db", 0.0}, {"frequency_offset_hz", 0.0},
                      {"callsign", ""}, {"text", ""}, {"decoded_frames", 0}};
  }
  std::lock_guard<std::mutex> capture_lock(impl_->capture_mutex);
  impl_->capture.clear();
  impl_->capture_write = 0;
  impl_->capture_rate = 0;
}

void Dashboard::session_stopped() {
  std::lock_guard<std::mutex> lock(impl_->state_mutex);
  impl_->session = {{"active", false}};
  impl_->audio_read.store(impl_->audio_write.load());
}

void Dashboard::update_status(const DecodeStatus& status, const std::string& backend,
                              uint64_t decoded_frames) {
  std::lock_guard<std::mutex> lock(impl_->state_mutex);
  if (!impl_->session.value("active", false)) return;
  auto& session = impl_->session;
  session["backend"] = backend;
  session["sync"] = status.synced;
  session["snr_db"] = status.snr_db;
  session["frequency_offset_hz"] = status.frequency_offset_hz;
  session["callsign"] = status.callsign;
  if (!status.callsign.empty()) session["last_received_callsign"] = status.callsign;
  session["text"] = status.text;
  session["error"] = status.error;
  session["decoded_frames"] = decoded_frames;
  json modem;
  json_optional(modem, "bits", status.bits);
  json_optional(modem, "bit_errors", status.bit_errors);
  json_optional(modem, "packets", status.packets);
  json_optional(modem, "packet_errors", status.packet_errors);
  json_optional(modem, "resyncs", status.resyncs);
  json_optional(modem, "clock_offset_ppm", status.clock_offset_ppm);
  json_optional(modem, "timing_offset", status.timing_offset);
  json_optional(modem, "sync_metric", status.sync_metric);
  json_optional(modem, "codec_variance", status.codec_variance);
  session["modem"] = std::move(modem);
}

void Dashboard::push_audio(const int16_t* samples, std::size_t count, uint32_t sample_rate) {
  if (!impl_->config.enabled || !samples || !count) return;
  const uint64_t write = impl_->audio_write.load(std::memory_order_relaxed);
  const uint64_t read = impl_->audio_read.load(std::memory_order_acquire);
  const std::size_t free = impl_->audio.size() -
      static_cast<std::size_t>(std::min<uint64_t>(impl_->audio.size(), write - read));
  if (count > free) {
    impl_->spectrum_drops += count;
    return;
  }
  for (std::size_t i = 0; i < count; i++) impl_->audio[(write + i) % impl_->audio.size()] = samples[i];
  impl_->audio_rate = sample_rate;
  impl_->audio_write.store(write + count, std::memory_order_release);
}

void Dashboard::push_modem_audio(const int16_t* samples, std::size_t count,
                                 uint32_t sample_rate) {
  if (!impl_->config.enabled || impl_->config.capture_seconds == 0 ||
      !samples || !count || !sample_rate) return;
  std::lock_guard<std::mutex> lock(impl_->capture_mutex);
  const std::size_t capacity = static_cast<std::size_t>(sample_rate) *
                               impl_->config.capture_seconds;
  if (impl_->capture_rate != sample_rate || impl_->capture.size() != capacity) {
    impl_->capture.assign(capacity, 0);
    impl_->capture_write = 0;
    impl_->capture_rate = sample_rate;
  }
  for (std::size_t i = 0; i < count; i++)
    impl_->capture[(impl_->capture_write + i) % impl_->capture.size()] = samples[i];
  impl_->capture_write += count;
}

}  // namespace kfd
