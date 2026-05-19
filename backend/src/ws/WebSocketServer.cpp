#include "WebSocketServer.h"
#include "HintRequester.h"
#include "log.h"

#include <libwebsockets.h>
#include <nlohmann/json.hpp>

#include <cstring>
#include <algorithm>
#include <sstream>
#include <filesystem>

#ifdef __linux__
#  include <unistd.h>
#  include <limits.h>
#endif
#ifdef __APPLE__
#  include <mach-o/dyld.h>
#endif

using json = nlohmann::json;

// ---------------------------------------------------------------------------
// Wire protocol constants
// ---------------------------------------------------------------------------
static constexpr int     FFT_SIZE         = 2048;
static constexpr size_t  FRAME_HDR_SIZE   = 4 + 4 + 8 + 8 + 4; // magic+seq+cf+sr+bins
static constexpr size_t  FRAME_SIZE       = FRAME_HDR_SIZE + FFT_SIZE * sizeof(float);

// ---------------------------------------------------------------------------
// Per-session data (allocated by libwebsockets for each connected client)
// ---------------------------------------------------------------------------
struct PerSession {
    bool send_status{false}; // set to true when this client needs a status JSON push
    bool send_text{false};   // set to true when a classification broadcast is pending
};

// ---------------------------------------------------------------------------
// File-scope singletons (acceptable: spectrald is single-instance)
// ---------------------------------------------------------------------------
static WebSocketServer*  g_server  = nullptr;
static std::vector<lws*> g_clients;

// ---------------------------------------------------------------------------
// Protocol table — HTTP (static files) + WebSocket
// ---------------------------------------------------------------------------
static struct lws_protocols g_protocols[] = {
    {
        /* name             */ "http",
        /* callback         */ lws_callback_http_dummy,
        /* per_session_data */ 0,
        /* rx_buffer_size   */ 0,
    },
    {
        /* name              */ "spectrald",
        /* callback          */ WebSocketServer::lws_callback,
        /* per_session_data  */ sizeof(PerSession),
        /* rx_buffer_size    */ 65536,
        /* id                */ 0,
        /* user              */ nullptr,
        /* tx_packet_size    */ 0,
    },
    { nullptr, nullptr, 0, 0, 0, nullptr, 0 }
};

// ---------------------------------------------------------------------------
// Resolve the path to frontend/dist/
// ---------------------------------------------------------------------------
static std::string resolve_frontend_path(const std::string& configured) {
    if (!configured.empty()) return configured;

    std::filesystem::path exe_dir;

#ifdef __linux__
    char buf[PATH_MAX] = {};
    ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n > 0) exe_dir = std::filesystem::path(buf).parent_path();
#elif defined(__APPLE__)
    char buf[4096] = {};
    uint32_t sz = sizeof(buf);
    if (_NSGetExecutablePath(buf, &sz) == 0)
        exe_dir = std::filesystem::path(buf).parent_path();
#endif

    if (!exe_dir.empty()) {
        auto candidate = (exe_dir / "../../frontend/dist").lexically_normal();
        return candidate.string();
    }
    return "../frontend/dist";
}

// ---------------------------------------------------------------------------
// Static callback (libwebsockets C interface)
// ---------------------------------------------------------------------------
int WebSocketServer::lws_callback(struct lws* wsi,
                                  enum lws_callback_reasons reason,
                                  void* user, void* in, size_t len)
{
    auto* sess = static_cast<PerSession*>(user);

    switch (reason) {

    case LWS_CALLBACK_ESTABLISHED:
        g_clients.push_back(wsi);
        LOG_INFO("WS client connected (" << g_clients.size() << " total)");
        if (sess) sess->send_status = true;
        lws_callback_on_writable(wsi);
        break;

    case LWS_CALLBACK_CLOSED:
        g_clients.erase(std::remove(g_clients.begin(), g_clients.end(), wsi),
                        g_clients.end());
        LOG_INFO("WS client disconnected (" << g_clients.size() << " remaining)");
        break;

    case LWS_CALLBACK_RECEIVE: {
        std::string msg(static_cast<char*>(in), len);
        if (g_server) g_server->handle_text_message(msg);
        break;
    }

    case LWS_CALLBACK_SERVER_WRITEABLE: {
        if (!g_server) break;
        if (sess && sess->send_text) {
            // Highest priority: AI classification text frame.
            sess->send_text = false;
            const std::string& txt = g_server->active_broadcast_text_;
            if (!txt.empty()) {
                std::vector<uint8_t> buf(LWS_PRE + txt.size());
                std::memcpy(buf.data() + LWS_PRE, txt.data(), txt.size());
                int rc = lws_write(wsi, buf.data() + LWS_PRE, txt.size(), LWS_WRITE_TEXT);
                if (rc < 0) {
                    LOG_WARN("lws_write text failed — client may have disconnected");
                    return -1;
                }
            }
            if ((sess && sess->send_status) || g_server->has_frame_)
                lws_callback_on_writable(wsi);
        } else if (sess && sess->send_status) {
            sess->send_status = false;
            g_server->send_status_to(wsi);
            if (g_server->has_frame_) lws_callback_on_writable(wsi);
        } else if (g_server->has_frame_) {
            g_server->send_fft_to(wsi);
        }
        break;
    }

    case LWS_CALLBACK_ADD_HEADERS: {
        // Add CORS header so the Svelte dev server (different port) can connect.
        auto* args = static_cast<struct lws_process_html_args*>(in);
        unsigned char* p   = reinterpret_cast<unsigned char*>(args->p);
        unsigned char* end = p + static_cast<size_t>(args->len);
        if (lws_add_http_header_by_name(
                wsi,
                reinterpret_cast<const unsigned char*>("Access-Control-Allow-Origin:"),
                reinterpret_cast<const unsigned char*>("*"),
                1, &p, end) != 0) {
            return 1;
        }
        args->p = reinterpret_cast<char*>(p);
        break;
    }

    default:
        break;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// WebSocketServer implementation
// ---------------------------------------------------------------------------
WebSocketServer::WebSocketServer(const Config& config,
                                 RingBuffer<std::vector<float>>& fft_buffer,
                                 Spectrometer& spectrometer)
    : config_(config)
    , fft_buffer_(fft_buffer)
    , spectrometer_(spectrometer)
{}

WebSocketServer::~WebSocketServer() { stop(); }

void WebSocketServer::start() {
    running_ = true;
    thread_ = std::thread(&WebSocketServer::run, this);
}

void WebSocketServer::stop() {
    running_ = false;
    if (thread_.joinable()) thread_.join();
}

void WebSocketServer::run() {
    g_server = this;

    // Resolve frontend dist path.
    std::string frontend_dist = resolve_frontend_path(config_.frontend_path);
    LOG_INFO("Serving frontend from: " << frontend_dist);

    // HTTP mount: serve frontend/dist/ as static files with SPA fallback.
    struct lws_http_mount mount = {};
    mount.mountpoint      = "/";
    mount.origin          = frontend_dist.c_str();
    mount.def             = "index.html";
    mount.origin_protocol = LWSMPRO_FILE;
    mount.mountpoint_len  = 1;

    struct lws_context_creation_info info{};
    info.port      = config_.ws_port;
    info.iface     = (config_.host.empty() || config_.host == "0.0.0.0")
                     ? nullptr : config_.host.c_str();
    info.protocols = g_protocols;
    info.mounts    = &mount;
    info.options   = LWS_SERVER_OPTION_VALIDATE_UTF8;
    info.gid       = -1;
    info.uid       = -1;

    context_ = lws_create_context(&info);
    if (!context_) {
        LOG_ERROR("Failed to create libwebsockets context");
        running_ = false;
        return;
    }

    LOG_INFO("WebSocket server listening on " << config_.host << ":" << config_.ws_port);

    while (running_) {
        // Run the lws event loop for up to 5 ms.
        if (lws_service(context_, 5) < 0) break;

        // Drain the ring buffer; keep only the latest frame to avoid latency buildup.
        std::vector<float> frame;
        bool got_frame = false;
        while (fft_buffer_.try_pop(frame))
            got_frame = true;

        if (got_frame) {
            latest_frame_ = std::move(frame);
            has_frame_    = true;
            // WebSocket protocol is at index 1.
            lws_callback_on_writable_all_protocol(context_, &g_protocols[1]);
        }

        // Drain any pending text broadcast from the AI sidecar thread.
        {
            std::lock_guard<std::mutex> lk(broadcast_text_mutex_);
            if (has_broadcast_text_) {
                active_broadcast_text_ = std::move(pending_broadcast_text_);
                has_broadcast_text_    = false;
                for (lws* wsi : g_clients) {
                    auto* s = static_cast<PerSession*>(lws_wsi_user(wsi));
                    if (s) s->send_text = true;
                    lws_callback_on_writable(wsi);
                }
            }
        }
    }

    lws_context_destroy(context_);
    context_ = nullptr;
    g_server = nullptr;
    LOG_INFO("WebSocket thread exited cleanly");
}

// ---------------------------------------------------------------------------
// Sending helpers (called from the lws_callback — same thread as run())
// ---------------------------------------------------------------------------

std::string WebSocketServer::build_status_json() const {
    json j;
    j["type"]        = "status";
    j["center_freq"] = spectrometer_.get_center_freq();
    j["sample_rate"] = spectrometer_.get_sample_rate();
    j["gain"]        = spectrometer_.get_gain();
    j["fft_size"]    = FFT_SIZE;
    return j.dump();
}

void WebSocketServer::send_status_to(struct lws* wsi) {
    std::string s = build_status_json();
    std::vector<uint8_t> buf(LWS_PRE + s.size());
    std::memcpy(buf.data() + LWS_PRE, s.data(), s.size());
    int rc = lws_write(wsi, buf.data() + LWS_PRE, s.size(), LWS_WRITE_TEXT);
    if (rc < 0)
        LOG_WARN("lws_write status failed — client may have disconnected");
}

void WebSocketServer::send_fft_to(struct lws* wsi) {
    if (latest_frame_.empty()) return;

    // Pack the binary frame: SPEC | seq | center_freq | sample_rate | bin_count | bins[]
    std::vector<uint8_t> buf(LWS_PRE + FRAME_SIZE);
    uint8_t* p = buf.data() + LWS_PRE;

    const char magic[4] = {'S', 'P', 'E', 'C'};
    std::memcpy(p, magic, 4);                          p += 4;

    uint32_t seq = frame_seq_++;
    std::memcpy(p, &seq, 4);                           p += 4;

    double cf = spectrometer_.get_center_freq();
    std::memcpy(p, &cf, 8);                            p += 8;

    double sr = spectrometer_.get_sample_rate();
    std::memcpy(p, &sr, 8);                            p += 8;

    uint32_t bin_count = static_cast<uint32_t>(latest_frame_.size());
    std::memcpy(p, &bin_count, 4);                     p += 4;

    std::memcpy(p, latest_frame_.data(), bin_count * sizeof(float));

    int rc = lws_write(wsi, buf.data() + LWS_PRE, FRAME_SIZE, LWS_WRITE_BINARY);
    if (rc < 0)
        LOG_WARN("lws_write FFT frame failed — client may have disconnected");
}

void WebSocketServer::broadcast_status_to_all() {
    for (auto* wsi : g_clients) {
        auto* sess = static_cast<PerSession*>(lws_wsi_user(wsi));
        if (sess) sess->send_status = true;
        lws_callback_on_writable(wsi);
    }
}

// ---------------------------------------------------------------------------
// Control command dispatcher
// ---------------------------------------------------------------------------
void WebSocketServer::handle_text_message(const std::string& msg) {
    auto j = json::parse(msg, nullptr, /*allow_exceptions=*/false);
    if (j.is_discarded()) {
        LOG_WARN("Received invalid JSON: " << msg);
        return;
    }

    std::string cmd = j.value("cmd", "");

    if (cmd == "tune") {
        double freq = j.value("freq", 0.0);
        if (freq > 0.0) {
            spectrometer_.set_center_freq(freq);
            LOG_INFO("Command: tune -> " << freq << " Hz");
            broadcast_status_to_all();
        } else {
            LOG_WARN("tune: missing or invalid freq");
        }

    } else if (cmd == "set_gain") {
        double gain = j.value("gain", -1.0);
        spectrometer_.set_gain(gain);
        LOG_INFO("Command: set_gain -> " << gain << " dB");
        broadcast_status_to_all();

    } else if (cmd == "set_rate") {
        double rate = j.value("rate", 0.0);
        if (rate > 0.0) {
            spectrometer_.set_sample_rate(rate);
            LOG_INFO("Command: set_rate -> " << rate << " Hz");
            broadcast_status_to_all();
        } else {
            LOG_WARN("set_rate: missing or invalid rate");
        }

    } else if (cmd == "get_status") {
        broadcast_status_to_all();

    } else if (cmd == "get_hint") {
        if (!hint_requester_) {
            LOG_WARN("get_hint: HintRequester not wired up");
        } else {
            double freq = j.value("center_freq_hz", 0.0);
            hint_requester_->requestHintAsync(msg, freq);
            LOG_INFO("Command: get_hint @ " << freq << " Hz");
        }

    } else {
        LOG_WARN("Unknown command: " << cmd);
    }
}

// ---------------------------------------------------------------------------
// broadcastText — thread-safe, called from the AI sidecar background thread.
// ---------------------------------------------------------------------------
void WebSocketServer::broadcastText(const std::string& text) {
    std::lock_guard<std::mutex> lk(broadcast_text_mutex_);
    pending_broadcast_text_ = text;
    has_broadcast_text_     = true;
    // The run() loop picks this up within the next lws_service timeout (≤5 ms).
}
