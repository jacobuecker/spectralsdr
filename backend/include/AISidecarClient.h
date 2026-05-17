#pragma once
#include "Config.h"
#include "log.h"
#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <mutex>
#include <condition_variable>

// Forward declaration — avoids circular header dependency.
class WebSocketServer;

// ---------------------------------------------------------------------------
// AISidecarClient
//
// Runs a background thread that periodically:
//   1. Takes the latest IQ snapshot pushed by Spectrometer.
//   2. POSTs it to spectral-ai /classify via libcurl.
//   3. Forwards the JSON classification result to all WebSocket clients.
//
// Thread model:
//   DSP thread     → pushIQSnapshot()      (stores snapshot, no blocking)
//   AI thread      → run() / curl POST     (reads snapshot, does HTTP)
//   WS thread      → ws_server_.broadcastText() (called from AI thread)
// ---------------------------------------------------------------------------
class AISidecarClient {
public:
    explicit AISidecarClient(const Config& config, WebSocketServer& ws_server);
    ~AISidecarClient();

    void start();
    void stop();

    // Called by the Spectrometer DSP thread after each readStream success.
    // iq: interleaved I,Q float32 values, length = 2 * SNAPSHOT_SAMPLES
    void pushIQSnapshot(const std::vector<float>& iq,
                        double center_freq_hz,
                        double sample_rate_hz);

    // Number of raw IQ pairs captured per classify request.
    static constexpr int SNAPSHOT_SAMPLES     = 256;
    // How often the AI thread fires a classify request (milliseconds).
    static constexpr int CLASSIFY_INTERVAL_MS = 500;

private:
    void        run();
    std::string buildRequestJson(const std::vector<float>& iq,
                                 double center_freq_hz,
                                 double sample_rate_hz) const;
    void        postAndBroadcast(const std::string& json_body);
    std::string enrichClassificationJson(const std::string& response_json,
                                         double center_freq_hz) const;

    Config           config_;
    WebSocketServer& ws_server_;

    std::atomic<bool>       running_{false};
    std::thread             thread_;

    // Shared between DSP thread (writer) and AI thread (reader).
    std::mutex              snapshot_mutex_;
    std::vector<float>      latest_iq_;
    double                  latest_center_freq_{0.0};
    double                  latest_sample_rate_{0.0};
    bool                    snapshot_ready_{false};
};
