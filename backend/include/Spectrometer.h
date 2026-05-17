#pragma once
#include "Config.h"
#include "RingBuffer.h"
#include <vector>
#include <thread>
#include <atomic>
#include <mutex>
#include <functional>
#include <string>

class AISidecarClient;

// Owns the SoapySDR device and FFTW3 pipeline.
// Runs on a dedicated DSP thread; pushes FFT magnitude frames into output.
class Spectrometer {
public:
    explicit Spectrometer(const Config& config, RingBuffer<std::vector<float>>& output);
    ~Spectrometer();

    void start();
    void stop();

    // Thread-safe tuning; changes are applied at the top of the next read loop iteration.
    void set_center_freq(double hz);
    void set_sample_rate(double hz);
    void set_gain(double db);

    double get_center_freq() const;
    double get_sample_rate() const;
    double get_gain() const;

    // Wire up optional AI sidecar (called before start()).
    void attachAISidecar(AISidecarClient* client) { ai_sidecar_ = client; }

    // Wire up device status callback for broadcasting device_error / device_connected JSON.
    void setDeviceStatusCallback(std::function<void(const std::string&)> cb) {
        device_status_cb_ = std::move(cb);
    }

    // Returns a copy of the most recent FFT magnitude frame (dBFS, DC-centered).
    // Returns empty vector if no frame has been produced yet.
    std::vector<float> getLatestFFT(double& center_freq_out, double& sample_rate_out) const;

private:
    void run();

    Config config_;
    RingBuffer<std::vector<float>>& output_;
    std::thread thread_;
    std::atomic<bool> running_{false};

    // Shared between the public setter methods and the DSP thread.
    mutable std::mutex params_mutex_;
    double center_freq_;
    double sample_rate_;
    double gain_{0.0};
    bool   gain_set_{false};
    bool   freq_dirty_{false};
    bool   rate_dirty_{false};
    bool   gain_dirty_{false};

    // Latest FFT frame — written by DSP thread, read by AnomalyPoller thread.
    mutable std::mutex      fft_mutex_;
    std::vector<float>      latest_fft_;
    double                  latest_fft_center_freq_{0.0};
    double                  latest_fft_sample_rate_{0.0};

    // Optional AI sidecar — null until attachAISidecar() is called.
    AISidecarClient* ai_sidecar_{nullptr};

    // Optional device status callback — broadcasts JSON to WebSocket clients.
    std::function<void(const std::string&)> device_status_cb_;
    bool had_device_error_{false};
};
