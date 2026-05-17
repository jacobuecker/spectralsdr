#pragma once
#include "Config.h"
#include "log.h"
#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <mutex>

class WebSocketServer;
class Spectrometer;

// ---------------------------------------------------------------------------
// AnomalyPoller
//
// Runs a background thread at 2 Hz (500 ms interval, 250 ms initial offset
// to interleave with AISidecarClient). On each tick it:
//   1. Fetches the latest FFT magnitude frame from Spectrometer.
//   2. POSTs it to spectral-ai /anomaly via libcurl.
//   3. If is_anomaly is true OR the baseline is still warming up, broadcasts
//      the result to all WebSocket clients as type="anomaly".
//   4. If center frequency has shifted > 100 kHz, resets the baseline.
// ---------------------------------------------------------------------------
class AnomalyPoller {
public:
    AnomalyPoller(const Config& config,
                  WebSocketServer& ws_server,
                  Spectrometer& spectrometer);
    ~AnomalyPoller();

    void start();
    void stop();

    static constexpr int POLL_INTERVAL_MS = 500;
    static constexpr int INITIAL_DELAY_MS = 250;  // offset from classifier

private:
    void        run();
    std::string buildRequestJson(const std::vector<float>& fft_bins,
                                 double center_freq_hz,
                                 double sample_rate_hz) const;
    void        postAndBroadcast(const std::string& json_body,
                                 double center_freq_hz);
    void        resetBaseline(double center_freq_hz);

    Config           config_;
    WebSocketServer& ws_server_;
    Spectrometer&    spectrometer_;

    std::atomic<bool> running_{false};
    std::thread       thread_;

    double last_center_freq_{0.0};
    static constexpr double RETUNE_THRESHOLD_HZ = 100'000.0;
};
