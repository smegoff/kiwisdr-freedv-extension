#pragma once
#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <chrono>

namespace kfd {
// Dedicated per-client context. Drain completion before releasing stack state.
template<class Start>
void timed_io(boost::asio::ip::tcp::socket& socket, Start start) {
  auto& io = static_cast<boost::asio::io_context&>(socket.get_executor().context());
  io.restart();
  bool done = false;
  boost::system::error_code result;
  start([&](boost::system::error_code error, auto...) { result = error; done = true; });
  const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(3);
  while (!done && std::chrono::steady_clock::now() < end) io.run_one_until(end);
  if (!done) {
    boost::system::error_code ignored;
    socket.close(ignored);
    while (!done) io.run_one();
    throw boost::system::system_error(boost::asio::error::timed_out);
  }
  if (result) throw boost::system::system_error(result);
}

inline auto read_request(boost::asio::ip::tcp::socket& socket) {
  namespace http = boost::beast::http;
  boost::beast::flat_buffer buffer(8192);
  http::request_parser<http::string_body> parser;
  parser.header_limit(8192);
  parser.body_limit(1024);
  timed_io(socket, [&](auto cb) { http::async_read(socket, buffer, parser, cb); });
  return parser.release();
}
}
