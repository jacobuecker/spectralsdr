#pragma once
#include "Config.h"
#include "RingBuffer.h"
#include "Spectrometer.h"
#include <string>
#include <vector>
#include <thread>
#include <atomic>

// Forward declaration — HintRequester is wired in after construction.
class HintRequester;

struct lws;
struct lws_context;
enum lws_callback_reasons;

// Runs the libwebsockets service loop on a dedicated thread.
// Streams binary FFT frames to all connected clients and handles JSON
// control commands (tune, set_gain, set_rate, get_status).
class WebSocketServer {
public:
    explicit WebSocketServer(const Config& config,
                             RingBuffer<std::vector<float>>& fft_buffer,
                             Spectrometer& spectrometer);
    ~WebSocketServer();

    void start();
    void stop();

    // Wire up the HintRequester after construction (avoids circular dependency).
    void setHintRequester(HintRequester* hr) { hint_requester_ = hr; }

    // Thread-safe: broadcast a JSON text frame to every connected client.
    // Called from the AISidecarClient / HintRequester background threads.
    void broadcastText(const std::string& json);

private:
    void run();
    void handle_text_message(const std::string& json);
    void send_status_to(struct lws* wsi);
    void send_fft_to(struct lws* wsi);
    void broadcast_status_to_all();
    std::string build_status_json() const;

    // libwebsockets callback — static so it can be used as a C function pointer.
    // Accesses the WebSocketServer instance via the file-scope g_server pointer.
    static int lws_callback(struct lws* wsi, enum lws_callback_reasons reason,
                            void* user, void* in, size_t len);

    Config config_;
    RingBuffer<std::vector<float>>& fft_buffer_;
    Spectrometer& spectrometer_;
    HintRequester* hint_requester_{nullptr};
    std::thread thread_;
    std::atomic<bool> running_{false};
    struct lws_context* context_{nullptr};

    // Latest FFT frame, updated by the service loop when draining the ring buffer.
    std::vector<float> latest_frame_;
    bool has_frame_{false};
    uint32_t frame_seq_{0};

    // ── Text broadcast (AI classification results) ─────────────────────
    // pending_broadcast_text_ / has_broadcast_text_ are shared between the
    // AI thread (broadcastText) and the WS thread (run), protected by mutex.
    // active_broadcast_text_ is only accessed from the WS thread.
    std::mutex  broadcast_text_mutex_;
    std::string pending_broadcast_text_;
    bool        has_broadcast_text_{false};
    std::string active_broadcast_text_;
};
