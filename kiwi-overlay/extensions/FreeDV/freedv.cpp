// Copyright (c) 2025-2026 John Seamons, ZL4VO/KF6VO
// FreeDV external camper transport additions copyright (c) 2026.

#include "ext.h"
#include "freedv.h"
#include "freedv_poll_wire.h"

#include "kiwi.h"
#include "misc.h"
#include "mem.h"
#include "rx.h"
#include "conn.h"
#include "cfg.h"
#include "str.h"
#include "sha256.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include <fcntl.h>
#include <regex.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#define FREEDV_PROTOCOL 2
#define FREEDV_RELEASE "0.1.48"
#define FREEDV_STATUS_TIMEOUT 5
#define FREEDV_NONCES 64

typedef struct freedv_test_s freedv_test_t;

typedef struct {
    int rx_chan;
    bool setup;
    bool running;
    bool test;
    bool test_job_seen;
    bool test_done_sent;
    bool decoder_online;
    bool reporter_requested;
    char mode[16];
    char reporter_callsign[32];
    char reporter_grid[16];
    char reporter_message[129];
    u4_t input_rate;
    u64_t frequency_hz;
    u4_t generation;
    u4_t last_status;
    u4_t status_diag_generation;
    u1_t status_diag_code;
    freedv_test_t *test_signal;
    s2_t *test_sample;
    u4_t test_samples_sent;
    int test_last_percent;
} freedv_t;

struct freedv_test_s {
    char *mapping;
    size_t mapping_size;
    s2_t *samples;
    s2_t *samples_end;
    u4_t sample_count;
};

typedef struct {
    char value[17];
    time_t seen;
} freedv_nonce_t;

static freedv_t freedv[MAX_RX_CHANS];
static int active_rx = -1;
static u4_t next_generation = 1;
static freedv_nonce_t recent_nonces[FREEDV_NONCES];
static int nonce_position;
static char shared_secret[192];
static bool secret_loaded;
static char reporter_frequencies[768];
static time_t reporter_frequencies_seen;
static freedv_test_t test_700d_signal;
static freedv_test_t test_rade_signal;
static freedv_test_t test_radev2_signal;

static void freedv_test_audio(int rx_chan, int instance, int nsamps,
    TYPEMONO16 *samples, int freq_hz)
{
    (void) instance;
    (void) freq_hz;
    if (rx_chan < 0 || rx_chan >= rx_chans || nsamps <= 0 || !samples) return;
    freedv_t *e = &freedv[rx_chan];
    freedv_test_t *signal = e->test_signal;
    if (!e->running || !e->test || !signal || !e->test_sample) return;

    int copied = 0;
    while (copied < nsamps && e->test_sample < signal->samples_end) {
        // FLIP16 is a macro that evaluates its argument more than once. Never
        // pass test_sample++ directly or every second AU sample is skipped.
        u2_t value = (u2_t) *e->test_sample;
        e->test_sample++;
        samples[copied++] = (s2_t) FLIP16(value);
        e->test_samples_sent++;
    }
    while (copied < nsamps) samples[copied++] = 0;

    bool progress_sent = false;
    if (signal->sample_count) {
        u4_t percent = e->test_samples_sent * 100 / signal->sample_count;
        if (percent > 100) percent = 100;
        if ((int) percent != e->test_last_percent) {
            e->test_last_percent = percent;
            ext_send_msg(rx_chan, false, "EXT test_pct=%u", percent);
            progress_sent = true;
        }
    }
    if (e->test_sample >= signal->samples_end && !e->test_done_sent) {
        // ext_send_msg() has a single pending slot in this callback context.
        // Let the 100% update leave first and send completion next time.
        if (progress_sent) return;
        e->test_done_sent = true;
        ext_send_msg(rx_chan, false, "EXT test_pct=100 test_done");
    }
}

static void freedv_load_test_signal(freedv_test_t *signal, const char *path,
    const char *fallback, const char *name)
{
    if (access(path, R_OK) != 0 && fallback)
        path = fallback;
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        printf("FreeDV: %s test signal unavailable: %s\n", name, path);
        return;
    }
    struct stat st;
    if (fstat(fd, &st) != 0 || st.st_size < 28) {
        close(fd);
        printf("FreeDV: invalid test signal header\n");
        return;
    }
    char *mapping = (char *) mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (mapping == MAP_FAILED) {
        printf("FreeDV: unable to map test signal\n");
        return;
    }

    const u1_t *header = (const u1_t *) mapping;
    u4_t offset = ((u4_t) header[4] << 24) | ((u4_t) header[5] << 16) |
        ((u4_t) header[6] << 8) | header[7];
    u4_t encoding = ((u4_t) header[12] << 24) | ((u4_t) header[13] << 16) |
        ((u4_t) header[14] << 8) | header[15];
    u4_t sample_rate = ((u4_t) header[16] << 24) | ((u4_t) header[17] << 16) |
        ((u4_t) header[18] << 8) | header[19];
    u4_t channels = ((u4_t) header[20] << 24) | ((u4_t) header[21] << 16) |
        ((u4_t) header[22] << 8) | header[23];
    if (memcmp(mapping, ".snd", 4) != 0 || offset < 24 || offset >= (u4_t) st.st_size ||
        (offset & 1) || encoding != 3 || sample_rate != 12000 || channels != 1) {
        munmap(mapping, st.st_size);
        printf("FreeDV: unsupported test signal format\n");
        return;
    }

    signal->mapping = mapping;
    signal->mapping_size = st.st_size;
    signal->samples = (s2_t *) (mapping + offset);
    signal->sample_count = (st.st_size - offset) / sizeof(s2_t);
    signal->samples_end = signal->samples + signal->sample_count;
    printf("FreeDV: loaded %s test: %u samples at 12 kHz\n",
        name, signal->sample_count);
}

static bool freedv_mode_valid(const char *mode)
{
    static const char *modes[] = { "1600", "700C", "700D", "700E", "2400A", "2400B", "800XA", "RADEV1", "RADEV2" };
    for (unsigned i = 0; i < ARRAY_LEN(modes); i++) {
        if (strcmp(mode, modes[i]) == 0) return true;
    }
    return false;
}

static bool freedv_mode_enabled(const char *mode)
{
    if (strcmp(mode, "RADEV2") == 0) return cfg_true("freedv.radev2_enabled");
    return strcmp(mode, "RADEV1") != 0 || cfg_true("freedv.rade_enabled");
}

static void freedv_json_escape(char *out, size_t out_size, const char *in)
{
    size_t j = 0;
    if (!in) in = "";
    for (size_t i = 0; in[i] && j + 2 < out_size; i++) {
        unsigned char c = in[i];
        if (c == '"' || c == '\\') {
            out[j++] = '\\';
            out[j++] = c;
        } else if (c >= 0x20 && c < 0x7f) {
            out[j++] = c;
        }
    }
    out[j] = 0;
}

static bool freedv_encoded_status_valid(const char *value)
{
    if (!value) return false;
    size_t length = strlen(value);
    if (length < 6 || length > 2048) return false;
    if (!(value[0] == '{' ||
        (value[0] == '%' && value[1] == '7' && tolower(value[2]) == 'b'))) return false;
    if (!(value[length-1] == '}' ||
        (length >= 3 && value[length-3] == '%' && value[length-2] == '7' &&
         tolower(value[length-1]) == 'd'))) return false;
    for (size_t i = 0; i < length; i++) {
        unsigned char c = value[i];
        if (c <= 0x20 || c >= 0x7f) return false;
        if (c == '%') {
            if (i + 2 >= length || !isxdigit(value[i+1]) || !isxdigit(value[i+2])) return false;
            i += 2;
        }
    }
    return true;
}

static bool freedv_load_secret()
{
    if (secret_loaded) return strlen(shared_secret) >= 32;
    secret_loaded = true;
    FILE *file = fopen("/root/decoder.env", "r");
    if (!file) return false;
    char line[256];
    while (fgets(line, sizeof(line), file)) {
        static const char key[] = "FREEDV_SHARED_SECRET=";
        if (strncmp(line, key, sizeof(key)-1) != 0) continue;
        char *value = &line[sizeof(key)-1];
        value[strcspn(value, "\r\n")] = 0;
        kiwi_strncpy(shared_secret, value, sizeof(shared_secret));
        break;
    }
    fclose(file);
    return strlen(shared_secret) >= 32;
}

static const char *freedv_current_reporter_frequencies()
{
    time_t now = time(NULL);
    if (!reporter_frequencies[0] || !reporter_frequencies_seen ||
        now < reporter_frequencies_seen || now - reporter_frequencies_seen > 120)
        return "-";
    return reporter_frequencies;
}

static bool freedv_store_reporter_frequencies(const char *value)
{
    if (!value || strcmp(value, "-") == 0) {
        reporter_frequencies[0] = 0;
        reporter_frequencies_seen = time(NULL);
        return true;
    }
    char input[768];
    kiwi_strncpy(input, value, sizeof(input));
    char normalized[768] = {0};
    size_t used = 0;
    unsigned count = 0;
    char *save = NULL;
    for (char *token = strtok_r(input, ";", &save); token;
         token = strtok_r(NULL, ";", &save)) {
        if (!*token) return false;
        char *end = NULL;
        unsigned long long frequency = strtoull(token, &end, 10);
        if (!end || (*end && *end != ':') || frequency < 100000ULL || frequency > 100000000000ULL)
            return false;
        if (*end) {
            const char *separator = strchr(end + 1, ':');
            if (!separator || strchr(separator + 1, ':')) return false;
            char call[32], mode[16], extra;
            if (sscanf(end, ":%31[^:]:%15s%c", call, mode, &extra) != 2) return false;
            for (const char *p = end + 1; *p; p++)
                if (!((*p >= 'A' && *p <= 'Z') || isdigit((unsigned char)*p) || *p == '/' || *p == ':')) return false;
        }
        char number[80];
        int length = snprintf(number, sizeof(number), "%s%s", count? ";":"", token);
        if (length <= 0 || used + (size_t) length >= sizeof(normalized)) return false;
        memcpy(normalized + used, number, length);
        used += length;
        normalized[used] = 0;
        if (++count >= 48) break;
    }
    kiwi_strncpy(reporter_frequencies, normalized, sizeof(reporter_frequencies));
    reporter_frequencies_seen = time(NULL);
    return true;
}

static void freedv_hmac_sha256(const char *key, const char *message, BYTE digest[SHA256_BLOCK_SIZE])
{
    BYTE key_block[64] = {0};
    size_t key_len = strlen(key);
    if (key_len > sizeof(key_block)) {
        SHA256_CTX key_ctx;
        sha256_init(&key_ctx);
        sha256_update(&key_ctx, (const BYTE *) key, key_len);
        sha256_final(&key_ctx, key_block);
        key_len = SHA256_BLOCK_SIZE;
    } else {
        memcpy(key_block, key, key_len);
    }

    BYTE inner_pad[64], outer_pad[64];
    for (unsigned i = 0; i < sizeof(key_block); i++) {
        inner_pad[i] = key_block[i] ^ 0x36;
        outer_pad[i] = key_block[i] ^ 0x5c;
    }
    BYTE inner[SHA256_BLOCK_SIZE];
    SHA256_CTX ctx;
    sha256_init(&ctx);
    sha256_update(&ctx, inner_pad, sizeof(inner_pad));
    sha256_update(&ctx, (const BYTE *) message, strlen(message));
    sha256_final(&ctx, inner);
    sha256_init(&ctx);
    sha256_update(&ctx, outer_pad, sizeof(outer_pad));
    sha256_update(&ctx, inner, sizeof(inner));
    sha256_final(&ctx, digest);
}

static bool freedv_constant_hex_equal(const BYTE digest[SHA256_BLOCK_SIZE], const char *hex)
{
    static const char digits[] = "0123456789abcdef";
    unsigned difference = 0;
    if (strlen(hex) != SHA256_BLOCK_SIZE * 2) return false;
    for (unsigned i = 0; i < SHA256_BLOCK_SIZE; i++) {
        difference |= (unsigned) (digits[digest[i] >> 4] ^ hex[i*2]);
        difference |= (unsigned) (digits[digest[i] & 0xf] ^ hex[i*2+1]);
    }
    return difference == 0;
}

static bool freedv_nonce_seen(const char *nonce, time_t now)
{
    for (unsigned i = 0; i < FREEDV_NONCES; i++) {
        if (recent_nonces[i].seen && now - recent_nonces[i].seen <= 60 &&
            strcmp(recent_nonces[i].value, nonce) == 0) return true;
    }
    kiwi_strncpy(recent_nonces[nonce_position].value, nonce, sizeof(recent_nonces[nonce_position].value));
    recent_nonces[nonce_position].seen = now;
    nonce_position = (nonce_position + 1) % FREEDV_NONCES;
    return false;
}

static bool freedv_source_allowed(conn_t *conn_mon)
{
    if (!conn_mon || !conn_mon->isLocal_ip) return false;
    char *configured = (char *) cfg_string("freedv.decoder_ip", NULL, CFG_OPTIONAL);
    const char *expected = configured && *configured? configured : "192.168.10.145";
    const char *actual = conn_mon->remote_ip;
    if (strncmp(actual, "::ffff:", 7) == 0) actual += 7;
    bool allowed = strcmp(actual, expected) == 0;
    if (configured) cfg_string_free(configured);
    return allowed;
}

static void freedv_set_return_audio(int rx_chan, bool enabled)
{
    if (rx_chan < 0 || rx_chan >= rx_chans) return;
    freedv_return_audio(rx_chan, enabled);
}

static void freedv_uppercase(char *value)
{
    for (char *p = value; p && *p; p++) *p = toupper((unsigned char) *p);
}

static bool freedv_reporter_callsign_valid(const char *value)
{
    if (!value || strlen(value) >= sizeof(freedv[0].reporter_callsign)) return false;
    regex_t expression;
    const char *pattern =
        "^(([A-Z0-9]+/)?[A-Z0-9]{1,3}[0-9][A-Z0-9]*[A-Z](/[A-Z0-9]+)?)$";
    if (regcomp(&expression, pattern, REG_EXTENDED | REG_NOSUB) != 0) return false;
    bool valid = regexec(&expression, value, 0, NULL, 0) == 0;
    regfree(&expression);
    return valid;
}

static bool freedv_reporter_grid_valid(const char *value)
{
    if (!value) return false;
    size_t length = strlen(value);
    if (length != 4 && length != 6) return false;
    if (value[0] < 'A' || value[0] > 'R' || value[1] < 'A' || value[1] > 'R' ||
        !isdigit((unsigned char) value[2]) || !isdigit((unsigned char) value[3])) return false;
    return length == 4 ||
        (value[4] >= 'A' && value[4] <= 'X' && value[5] >= 'A' && value[5] <= 'X');
}

static bool freedv_reporter_message_valid(const char *value)
{
    if (!value || strlen(value) >= sizeof(freedv[0].reporter_message)) return false;
    for (const unsigned char *p = (const unsigned char *) value; *p; p++) {
        if (*p < 0x20 || *p == 0x7f) return false;
    }
    return true;
}

static void freedv_ensure_setup(int rx_chan)
{
    if (rx_chan < 0 || rx_chan >= rx_chans) return;
    freedv_t *e = &freedv[rx_chan];
    // SND/EXT connections can be torn down and recreated independently while
    // this per-channel flag survives. Re-registering is idempotent and avoids
    // retaining a stale real-sample callback after a reconnect.
    if (test_700d_signal.sample_count || test_rade_signal.sample_count)
        ext_register_receive_real_samps(freedv_test_audio, rx_chan);
    e->setup = true;
}

static void freedv_stop(int rx_chan)
{
    if (rx_chan < 0 || rx_chan >= rx_chans) return;
    freedv_t *e = &freedv[rx_chan];
    if (e->running) {
        e->generation = next_generation++;
        e->running = false;
    }
    e->test = false;
    e->test_job_seen = false;
    e->test_done_sent = false;
    e->test_signal = NULL;
    e->test_sample = NULL;
    e->test_samples_sent = 0;
    e->test_last_percent = -1;
    e->decoder_online = false;
    e->reporter_requested = false;
    e->reporter_callsign[0] = 0;
    e->reporter_grid[0] = 0;
    e->reporter_message[0] = 0;
    e->last_status = 0;
    freedv_set_return_audio(rx_chan, false);
    if (active_rx == rx_chan) active_rx = -1;
}

void freedv_close(int rx_chan)
{
    freedv_stop(rx_chan);
    ext_unregister_receive_cmds(rx_chan);
    ext_unregister_receive_real_samps(rx_chan);
    freedv[rx_chan].setup = false;
}

// Called in the sound/waterfall/monitor task context.
static void freedv_status_diag(freedv_t *e, int rx_chan, unsigned long generation,
    u1_t code, const char *reason)
{
    if (e->status_diag_generation == e->generation && e->status_diag_code == code) return;
    e->status_diag_generation = e->generation;
    e->status_diag_code = code;
    printf("FreeDV: rev_txt rx=%d received_generation=%lu expected_generation=%u %s\n",
        rx_chan, generation, e->generation, reason);
}

bool freedv_receive_cmds(u2_t key, char *cmd, int rx_chan)
{
    (void) key;
    if (strncmp(cmd, "SET rev_txt=", 12) != 0) return false;
    if (rx_chan < 0 || rx_chan >= rx_chans) {
        printf("FreeDV: rev_txt invalid rx=%d\n", rx_chan);
        return true;
    }
    freedv_t *e = &freedv[rx_chan];
    char *end;
    unsigned long generation = strtoul(&cmd[12], &end, 10);
    if (*end != ',') {
        freedv_status_diag(e, rx_chan, generation, 1, "invalid-generation-field");
        return true;
    }
    if (!e->running) {
        freedv_status_diag(e, rx_chan, generation, 2, "receiver-not-running");
        return true;
    }
    if (generation != e->generation) {
        freedv_status_diag(e, rx_chan, generation, 3, "stale-generation");
        return true;
    }
    if (!freedv_encoded_status_valid(end + 1)) {
        freedv_status_diag(e, rx_chan, generation, 4, "invalid-encoded-status");
        ext_send_msg_encoded(rx_chan, false, "EXT", "error", "invalid decoder status");
        return true;
    }
    char status[2049];
    kiwi_strncpy(status, end + 1, sizeof(status));
    kiwi_str_decode_inplace(status);
    size_t status_length = strlen(status);
    if (status_length < 2 || status[0] != '{' || status[status_length-1] != '}') {
        freedv_status_diag(e, rx_chan, generation, 5, "invalid-decoded-status");
        ext_send_msg_encoded(rx_chan, false, "EXT", "error", "invalid decoded status");
        return true;
    }
    freedv_status_diag(e, rx_chan, generation, 6, "accepted");
    e->last_status = timer_sec();
    e->decoder_online = true;
    freedv_set_return_audio(rx_chan, true);
    // Do not arm the reference waveform from rev_txt. That status can arrive
    // before the monitor camper has completed the SND transition, causing the
    // live receiver stream to be decoded while the UI claims the test is
    // running. Only freedv_monitor_poll() may complete the authenticated
    // two-poll test handshake and start the real-sample callback.
    // Decode the monitor transport once and let the extension helper perform
    // the single browser-safe encoding. This follows John's FreeDV/TDoA relay
    // pattern and avoids passing transport escapes through two subsystems.
    ext_send_msg_encoded(rx_chan, false, "EXT", "status_json", "%s", status);
    return true;
}

static void freedv_poll(int rx_chan)
{
    freedv_t *e = &freedv[rx_chan];
    if (!e->running || !e->decoder_online || !e->last_status) return;
    if (timer_sec() - e->last_status <= FREEDV_STATUS_TIMEOUT) return;
    e->decoder_online = false;
    // Keep ownership of the receiver audio stream while FreeDV is running.
    // The return-audio gate supplies silence until the decoder reconnects.
    freedv_set_return_audio(rx_chan, true);
    ext_send_msg(rx_chan, false, "EXT state=decoder-offline");
}

bool freedv_msgs(char *msg, int rx_chan)
{
    freedv_t *e = &freedv[rx_chan];
    e->rx_chan = rx_chan;

    if (strcmp(msg, "SET ext_server_init") == 0) {
        ext_send_msg(rx_chan, false,
            "EXT rade_enabled=%d radev2_enabled=%d reporter_enabled=%d ready protocol=%d backend=external release=%s "
            "test_available=%d test_700d_available=%d test_rade_available=%d test_radev2_available=%d reporter_freqs=%s",
            cfg_true("freedv.rade_enabled")? 1:0,
            cfg_true("freedv.radev2_enabled")? 1:0,
            cfg_true("freedv.reporter_enabled")? 1:0, FREEDV_PROTOCOL, FREEDV_RELEASE,
            test_700d_signal.sample_count? 1:0,
            test_700d_signal.sample_count? 1:0,
            test_rade_signal.sample_count? 1:0,
            test_radev2_signal.sample_count? 1:0,
            freedv_current_reporter_frequencies());
        return true;
    }
    if (strcmp(msg, "SET freedv_setup") == 0) {
        freedv_ensure_setup(rx_chan);
        return true;
    }
    if (strcmp(msg, "SET freedv_reporter_refresh") == 0) {
        ext_send_msg(rx_chan, false, "EXT reporter_freqs=%s",
            freedv_current_reporter_frequencies());
        return true;
    }

    int start, reporter_requested = 0;
    char mode[16], reporter_callsign[32] = {0}, reporter_grid[16] = {0};
    char reporter_message_encoded[385] = {0}, extra[2] = {0};
    int start_fields = sscanf(msg,
        "SET freedv_start=%d mode=%15s reporter=%d call=%31s grid=%15s msg=%384s %1s",
        &start, mode, &reporter_requested, reporter_callsign, reporter_grid,
        reporter_message_encoded, extra);
    if (start_fields == 2 || start_fields == 5 || start_fields == 6 || start_fields == 7) {
        // A cached pre-v0.1.39 browser sends only the first two fields. Keep
        // decoding compatible, but never fall back to the Kiwi owner's identity.
        if (start_fields == 7 || (start_fields != 2 && reporter_requested != 0 && reporter_requested != 1)) {
            ext_send_msg_encoded(rx_chan, false, "EXT", "error", "invalid FreeDV start request");
            return true;
        }
        if (!start) {
            freedv_stop(rx_chan);
            ext_send_msg(rx_chan, false, "EXT state=stopped");
            return true;
        }
        if (!freedv_mode_valid(mode)) {
            ext_send_msg_encoded(rx_chan, false, "EXT", "error", "unsupported FreeDV mode");
            return true;
        }
        if (!freedv_mode_enabled(mode)) {
            ext_send_msg_encoded(rx_chan, false, "EXT", "error", "RADEv1 is disabled by the administrator");
            return true;
        }
        if (start_fields == 5 && reporter_requested) {
            reporter_message_encoded[0] = 0;
        }
        if ((start_fields == 5 || start_fields == 6) && reporter_requested) {
            freedv_uppercase(reporter_callsign);
            freedv_uppercase(reporter_grid);
            if (strcmp(reporter_message_encoded, "-") == 0) reporter_message_encoded[0] = 0;
            kiwi_str_decode_inplace(reporter_message_encoded);
            if (!freedv_reporter_callsign_valid(reporter_callsign) ||
                !freedv_reporter_grid_valid(reporter_grid) ||
                !freedv_reporter_message_valid(reporter_message_encoded)) {
                ext_send_msg_encoded(rx_chan, false, "EXT", "error",
                    "invalid Reporter callsign, Maidenhead locator or message");
                return true;
            }
        } else {
            reporter_requested = 0;
            reporter_callsign[0] = 0;
            reporter_grid[0] = 0;
            reporter_message_encoded[0] = 0;
        }
        freedv_ensure_setup(rx_chan);
        if (active_rx != -1 && active_rx != rx_chan && freedv[active_rx].running) {
            ext_send_msg_encoded(rx_chan, false, "EXT", "error", "FreeDV decoder is already in use");
            return true;
        }
        active_rx = rx_chan;
        e->running = true;
        e->test = false;
        e->test_job_seen = false;
        e->test_done_sent = false;
        e->test_signal = NULL;
        e->test_sample = NULL;
        e->test_samples_sent = 0;
        e->test_last_percent = -1;
        e->decoder_online = false;
        e->reporter_requested = reporter_requested != 0;
        kiwi_strncpy(e->reporter_callsign, reporter_callsign, sizeof(e->reporter_callsign));
        kiwi_strncpy(e->reporter_grid, reporter_grid, sizeof(e->reporter_grid));
        kiwi_strncpy(e->reporter_message, reporter_message_encoded, sizeof(e->reporter_message));
        e->last_status = 0;
        e->generation = next_generation++;
        kiwi_strncpy(e->mode, mode, sizeof(e->mode));
        e->input_rate = (u4_t) (ext_update_get_sample_rateHz(rx_chan) + 0.5);
        e->frequency_hz = (u64_t) (ext_get_displayed_freq_kHz(rx_chan) * 1000.0 + 0.5);
        freedv_set_return_audio(rx_chan, true);
        ext_send_msg(rx_chan, false, "EXT state=waiting-for-decoder generation=%u", e->generation);
        return true;
    }

    int test;
    if (sscanf(msg, "SET freedv_test=%d mode=%15s", &test, mode) == 2) {
        if (!test) {
            freedv_stop(rx_chan);
            ext_send_msg(rx_chan, false, "EXT state=stopped");
            return true;
        }
        if (!freedv_mode_valid(mode)) {
            ext_send_msg_encoded(rx_chan, false, "EXT", "error", "unsupported FreeDV test mode");
            return true;
        }
        if (!freedv_mode_enabled(mode)) {
            ext_send_msg_encoded(rx_chan, false, "EXT", "error", "RADEv1 is disabled by the administrator");
            return true;
        }
        freedv_test_t *selected_signal =
            strcmp(mode, "RADEV2") == 0? &test_radev2_signal :
            strcmp(mode, "RADEV1") == 0? &test_rade_signal : &test_700d_signal;
        if (!selected_signal->sample_count) {
            ext_send_msg_encoded(rx_chan, false, "EXT", "error",
                strcmp(mode, "RADEV1") == 0?
                    "RADEV1 test signal is unavailable":"700D test signal is unavailable");
            return true;
        }
        freedv_ensure_setup(rx_chan);
        if (active_rx != -1 && active_rx != rx_chan && freedv[active_rx].running) {
            ext_send_msg_encoded(rx_chan, false, "EXT", "error", "FreeDV decoder is already in use");
            return true;
        }
        active_rx = rx_chan;
        e->running = true;
        e->test = true;
        e->test_job_seen = false;
        e->test_done_sent = false;
        e->test_signal = selected_signal;
        // The sample starts only after the decoder confirms the camper is running.
        e->test_sample = NULL;
        e->test_samples_sent = 0;
        e->test_last_percent = -1;
        e->decoder_online = false;
        e->reporter_requested = false;
        e->reporter_callsign[0] = 0;
        e->reporter_grid[0] = 0;
        e->reporter_message[0] = 0;
        e->last_status = 0;
        e->generation = next_generation++;
        kiwi_strncpy(e->mode, mode, sizeof(e->mode));
        e->input_rate = (u4_t) (ext_update_get_sample_rateHz(rx_chan) + 0.5);
        e->frequency_hz = (u64_t) (ext_get_displayed_freq_kHz(rx_chan) * 1000.0 + 0.5);
        freedv_set_return_audio(rx_chan, true);
        ext_send_msg(rx_chan, false, "EXT state=testing generation=%u", e->generation);
        return true;
    }
    if (strcmp(msg, "SET freedv_stop") == 0 || strcmp(msg, "SET freedv_close") == 0) {
        freedv_stop(rx_chan);
        ext_send_msg(rx_chan, false, "EXT state=stopped");
        return true;
    }
    return false;
}

bool freedv_return_allowed(int rx, const freedv_grant_t &grant)
{
    // Preserve non-FreeDV extensions' normal camper behaviour.
    if (rx < 0 || rx != active_rx || !freedv[rx].running) return true;
    return grant.generation != 0 && grant.generation == freedv[rx].generation &&
        (unsigned)(timer_sec() - grant.issued) < 10;
}

bool freedv_monitor_poll(struct conn_st *conn_st, const char *arguments, freedv_grant_t &grant)
{
    grant = {};
    conn_t *conn_mon = (conn_t *) conn_st;
    if (!freedv_source_allowed(conn_mon)) {
        send_msg(conn_mon, false, "MSG freedv_auth=source");
        return true;
    }
    if (!freedv_load_secret()) {
        send_msg(conn_mon, false, "MSG freedv_auth=secret");
        return true;
    }

    int protocol = 0;
    long long timestamp = 0;
    char nonce[17] = {0};
    char supplied_hmac[65] = {0};
    char supplied_frequencies[768] = {0};
    char extra = 0;
    int fields = freedv_parse_poll_arguments(arguments,
        &protocol, &timestamp, nonce, supplied_hmac, supplied_frequencies, &extra);
    if ((fields != 4 && fields != 5) || protocol != FREEDV_PROTOCOL) {
        send_msg(conn_mon, false, "MSG freedv_auth=format");
        return true;
    }
    for (char *p = nonce; *p; p++) *p = tolower(*p);
    for (char *p = supplied_hmac; *p; p++) *p = tolower(*p);
    time_t now = time(NULL);
    if (llabs((long long) now - timestamp) > 30) {
        send_msg(conn_mon, false, "MSG freedv_auth=timestamp");
        return true;
    }

    char signed_value[1024];
    if (fields == 5)
        kiwi_snprintf_buf(signed_value, "%d|%lld|%s|%s",
            protocol, timestamp, nonce, supplied_frequencies);
    else
        kiwi_snprintf_buf(signed_value, "%d|%lld|%s", protocol, timestamp, nonce);
    BYTE digest[SHA256_BLOCK_SIZE];
    freedv_hmac_sha256(shared_secret, signed_value, digest);
    if (!freedv_constant_hex_equal(digest, supplied_hmac)) {
        send_msg(conn_mon, false, "MSG freedv_auth=hmac");
        return true;
    }
    if (freedv_nonce_seen(nonce, now)) {
        send_msg(conn_mon, false, "MSG freedv_auth=replay");
        return true;
    }
    if (fields == 5 && !freedv_store_reporter_frequencies(supplied_frequencies)) {
        send_msg(conn_mon, false, "MSG freedv_auth=frequencies");
        return true;
    }

    char job[1024];
    freedv_t *job_e = NULL;
    bool arm_test_after_response = false;
    u4_t job_generation = 0;
    if (active_rx >= 0 && active_rx < rx_chans && freedv[active_rx].running) {
        freedv_t *e = &freedv[active_rx];
        u64_t current_frequency = (u64_t) (ext_get_displayed_freq_kHz(active_rx) * 1000.0 + 0.5);
        if (current_frequency != e->frequency_hz) {
            e->frequency_hz = current_frequency;
            e->generation = next_generation++;
            e->decoder_online = false;
            if (e->test) {
                e->test_job_seen = false;
                e->test_sample = NULL;
                e->test_samples_sent = 0;
                e->test_last_percent = -1;
            }
        }
        job_e = e;
        job_generation = e->generation;
        grant = {job_generation, timer_sec()};
        // The first response advertises the job with test_ready=false. The
        // decoder can only issue its next poll after processing MON_CAMP and
        // the camper acknowledgement, so that authenticated second poll is a
        // reliable readiness signal even if the first rev_txt status raced
        // the MON-to-SND transition.
        arm_test_after_response = e->test && e->test_job_seen && !e->test_sample;
        bool test_ready = !e->test || e->test_sample || arm_test_after_response;
        char call_j[64], grid_j[32], message_j[260];
        freedv_json_escape(call_j, sizeof(call_j), e->reporter_callsign);
        freedv_json_escape(grid_j, sizeof(grid_j), e->reporter_grid);
        freedv_json_escape(message_j, sizeof(message_j), e->reporter_message);
        kiwi_snprintf_buf(job,
            "{\"protocol\":%d,\"generation\":%u,\"station_feed\":true,\"running\":true,\"rx_chan\":%d,"
            "\"mode\":\"%s\",\"input_rate\":%u,\"frequency_hz\":%llu,\"test\":%s,\"test_ready\":%s,"
            "\"reporter\":{\"enabled\":%s,\"callsign\":\"%s\",\"grid\":\"%s\",\"message\":\"%s\"}}",
            FREEDV_PROTOCOL, e->generation, active_rx, e->mode,
            e->input_rate, (unsigned long long) e->frequency_hz,
            e->test? "true":"false",
            test_ready? "true":"false",
            cfg_true("freedv.reporter_enabled") && e->reporter_requested && !e->test?
                "true":"false",
            call_j, grid_j, message_j);
    } else {
        kiwi_snprintf_buf(job, "{\"protocol\":%d,\"generation\":%u,\"station_feed\":true,\"running\":false}",
            FREEDV_PROTOCOL, next_generation? next_generation - 1 : 0);
    }
    char *encoded = kiwi_str_encode(job);
    send_msg(conn_mon, false, "MSG freedv_job=%s", encoded);
    kiwi_ifree(encoded, "freedv_job");
    if (job_e && job_e->running && job_e->test && job_e->test_signal &&
        job_e->generation == job_generation) {
        job_e->test_job_seen = true;
        if (arm_test_after_response && !job_e->test_sample) {
            // Queue test_ready=true before the real-sample callback can begin
            // advancing the deterministic reference recording.
            job_e->test_sample = job_e->test_signal->samples;
            job_e->test_samples_sent = 0;
            job_e->test_last_percent = -1;
            ext_send_msg(active_rx, false, "EXT state=test-signal-running");
        }
    }
    return true;
}

bool FreeDV_vars()
{
    bool update = false;
    cfg_default_object("freedv", "{}", &update);
    cfg_default_string("freedv.decoder_ip", "192.168.10.145", &update);
    cfg_default_bool("freedv.rade_enabled", false, &update);
    cfg_default_bool("freedv.radev2_enabled", false, &update);
    cfg_default_bool("freedv.reporter_enabled", false, &update);
    cfg_default_string("freedv.reporter_callsign", "", &update);
    cfg_default_string("freedv.reporter_grid", "", &update);
    cfg_default_string("freedv.reporter_message", "", &update);
    return update;
}

void FreeDV_main();

static ext_t freedv_ext = {
    "FreeDV",
    FreeDV_main,
    freedv_close,
    freedv_msgs,
    EXT_NEW_VERSION,
    EXT_NO_FLAGS,
    freedv_poll
};

void FreeDV_main()
{
    freedv_load_test_signal(&test_700d_signal,
        DIR_CFG "/samples/FreeDV.clean.au",
        DIR_CFG "/samples/FreeDV.test.au", "700D");
    freedv_load_test_signal(&test_rade_signal,
        DIR_CFG "/samples/FreeDV.rade.au", NULL, "RADEV1");
    freedv_load_test_signal(&test_radev2_signal,
        DIR_CFG "/samples/FreeDV.rade2.au", NULL, "RADEV2");
    ext_register(&freedv_ext);
}
