#include "Spectrometer.h"
#include "AISidecarClient.h"
#include "log.h"

#include <SoapySDR/Device.hpp>
#include <SoapySDR/Formats.hpp>
#include <SoapySDR/Errors.hpp>
#include <fftw3.h>

#include <complex>
#include <cmath>
#include <algorithm>
#include <stdexcept>
#include <chrono>
#include <thread>

static constexpr int FFT_SIZE = 2048;

static std::vector<float> make_hann_window() {
    std::vector<float> w(FFT_SIZE);
    for (int i = 0; i < FFT_SIZE; ++i)
        w[i] = 0.5f * (1.0f - std::cos(2.0f * M_PI * i / (FFT_SIZE - 1)));
    return w;
}

Spectrometer::Spectrometer(const Config& config, RingBuffer<std::vector<float>>& output)
    : config_(config)
    , output_(output)
    , center_freq_(config.center_freq)
    , sample_rate_(config.sample_rate)
{}

Spectrometer::~Spectrometer() { stop(); }

void Spectrometer::start() {
    running_ = true;
    thread_ = std::thread(&Spectrometer::run, this);
}

void Spectrometer::stop() {
    running_ = false;
    if (thread_.joinable()) thread_.join();
}

void Spectrometer::set_center_freq(double hz) {
    std::lock_guard<std::mutex> lk(params_mutex_);
    center_freq_ = hz;
    freq_dirty_  = true;
}

void Spectrometer::set_sample_rate(double hz) {
    std::lock_guard<std::mutex> lk(params_mutex_);
    sample_rate_ = hz;
    rate_dirty_  = true;
}

void Spectrometer::set_gain(double db) {
    std::lock_guard<std::mutex> lk(params_mutex_);
    gain_       = db;
    gain_set_   = true;
    gain_dirty_ = true;
}

double Spectrometer::get_center_freq() const {
    std::lock_guard<std::mutex> lk(params_mutex_);
    return center_freq_;
}

double Spectrometer::get_sample_rate() const {
    std::lock_guard<std::mutex> lk(params_mutex_);
    return sample_rate_;
}

double Spectrometer::get_gain() const {
    std::lock_guard<std::mutex> lk(params_mutex_);
    return gain_;
}

std::vector<float> Spectrometer::getLatestFFT(double& center_freq_out, double& sample_rate_out) const {
    std::lock_guard<std::mutex> lk(fft_mutex_);
    center_freq_out  = latest_fft_center_freq_;
    sample_rate_out  = latest_fft_sample_rate_;
    return latest_fft_;
}

// Interruptible sleep: breaks early if running_ becomes false.
static void interruptible_sleep(std::atomic<bool>& running, int ms) {
    for (int i = 0; i < ms / 100 && running.load(); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
}

void Spectrometer::run() {
    const auto hann = make_hann_window();

    std::vector<std::complex<float>> iq(FFT_SIZE);
    fftwf_complex* fft_out = fftwf_alloc_complex(FFT_SIZE);
    fftwf_plan plan = fftwf_plan_dft_1d(
        FFT_SIZE,
        reinterpret_cast<fftwf_complex*>(iq.data()),
        fft_out,
        FFTW_FORWARD,
        FFTW_MEASURE);

    std::vector<float> magnitude(FFT_SIZE);

    // ── Outer reconnect loop ────────────────────────────────────────────────
    while (running_) {
        SoapySDR::Device* device = nullptr;
        SoapySDR::Stream* stream = nullptr;

        // --- Attempt to open device with retries ---
        static constexpr int MAX_RETRIES = 5;
        bool opened = false;

        for (int attempt = 1; attempt <= MAX_RETRIES && running_; ++attempt) {
            try {
                device = SoapySDR::Device::make(config_.device);
                if (!device) throw std::runtime_error("Device::make returned null");

                {
                    std::lock_guard<std::mutex> lk(params_mutex_);
                    device->setSampleRate(SOAPY_SDR_RX, 0, sample_rate_);
                    device->setFrequency(SOAPY_SDR_RX, 0, center_freq_);
                    if (gain_set_) {
                        device->setGain(SOAPY_SDR_RX, 0, gain_);
                    } else {
                        device->setGainMode(SOAPY_SDR_RX, 0, true); // AGC
                    }
                    freq_dirty_ = rate_dirty_ = gain_dirty_ = false;
                }

                stream = device->setupStream(SOAPY_SDR_RX, SOAPY_SDR_CF32);
                device->activateStream(stream);
                LOG_INFO("SoapySDR opened: " << config_.device
                         << "  cf=" << center_freq_ << " Hz"
                         << "  sr=" << sample_rate_ << " Hz");
                opened = true;
                break;

            } catch (const std::exception& e) {
                LOG_ERROR("Failed to open device (attempt " << attempt << "/" << MAX_RETRIES
                          << "): " << e.what());
                if (device) { SoapySDR::Device::unmake(device); device = nullptr; }
                if (attempt < MAX_RETRIES && running_)
                    interruptible_sleep(running_, 5000);
            }
        }

        if (!opened) {
            if (device_status_cb_) {
                device_status_cb_(R"({"type":"device_error","message":"RTL-SDR device disconnected"})");
            }
            had_device_error_ = true;
            LOG_ERROR("All reconnect attempts failed. Polling every 10 s for device re-plug...");

            // Poll until device reappears or we're asked to stop.
            while (running_) {
                interruptible_sleep(running_, 10000);
                if (!running_) break;
                try {
                    auto* probe = SoapySDR::Device::make(config_.device);
                    SoapySDR::Device::unmake(probe);
                    LOG_INFO("Device detected — attempting reconnect");
                    break;
                } catch (...) {
                    // Still absent
                }
            }
            continue; // back to outer reconnect loop
        }

        // Broadcast reconnect event if the device was previously lost.
        if (had_device_error_ && device_status_cb_) {
            device_status_cb_(R"({"type":"device_connected","message":"RTL-SDR reconnected successfully"})");
            had_device_error_ = false;
        }

        // ── Inner read loop ─────────────────────────────────────────────────
        void* rx_bufs[1] = { iq.data() };
        int consecutive_errors = 0;

        while (running_) {
            // Apply any pending parameter changes.
            {
                std::lock_guard<std::mutex> lk(params_mutex_);
                if (freq_dirty_) {
                    device->setFrequency(SOAPY_SDR_RX, 0, center_freq_);
                    freq_dirty_ = false;
                    LOG_INFO("Retuned to " << center_freq_ << " Hz");
                }
                if (rate_dirty_) {
                    device->setSampleRate(SOAPY_SDR_RX, 0, sample_rate_);
                    rate_dirty_ = false;
                    LOG_INFO("Sample rate set to " << sample_rate_ << " Hz");
                }
                if (gain_dirty_ && gain_set_) {
                    device->setGain(SOAPY_SDR_RX, 0, gain_);
                    gain_dirty_ = false;
                    LOG_INFO("Gain set to " << gain_ << " dB");
                }
            }

            int flags = 0;
            long long time_ns = 0;
            int ret = device->readStream(stream, rx_bufs, FFT_SIZE, flags, time_ns, 100000);

            if (ret == SOAPY_SDR_OVERFLOW) {
                LOG_WARN("SDR overflow — dropping samples");
                consecutive_errors = 0;
                continue;
            }
            if (ret < 0) {
                LOG_WARN("readStream error: " << ret);
                if (++consecutive_errors >= 10) {
                    LOG_ERROR("Too many consecutive read errors — device likely disconnected");
                    if (device_status_cb_) {
                        device_status_cb_(R"({"type":"device_error","message":"RTL-SDR device disconnected"})");
                    }
                    had_device_error_ = true;
                    break; // exit inner loop to trigger reconnect
                }
                continue;
            }
            consecutive_errors = 0;
            if (ret < FFT_SIZE) continue;

            // --- Push raw IQ snapshot to AI sidecar (before windowing) ---
            if (ai_sidecar_) {
                constexpr int N = AISidecarClient::SNAPSHOT_SAMPLES;
                std::vector<float> iq_flat;
                iq_flat.reserve(N * 2);
                for (int k = 0; k < N && k < FFT_SIZE; ++k) {
                    iq_flat.push_back(iq[k].real());
                    iq_flat.push_back(iq[k].imag());
                }
                double cf, sr;
                {
                    std::lock_guard<std::mutex> lk(params_mutex_);
                    cf = center_freq_;
                    sr = sample_rate_;
                }
                ai_sidecar_->pushIQSnapshot(iq_flat, cf, sr);
            }

            // --- Hann window ---
            for (int i = 0; i < FFT_SIZE; ++i)
                iq[i] *= hann[i];

            // --- FFT ---
            fftwf_execute(plan);

            // --- dBFS magnitude ---
            for (int i = 0; i < FFT_SIZE; ++i) {
                float re  = fft_out[i][0];
                float im  = fft_out[i][1];
                float mag = std::sqrt(re * re + im * im) / static_cast<float>(FFT_SIZE);
                magnitude[i] = 20.0f * std::log10f(mag + 1e-12f);
            }

            // --- FFT shift: move DC bin to center ---
            std::rotate(magnitude.begin(),
                        magnitude.begin() + FFT_SIZE / 2,
                        magnitude.end());

            // Store latest FFT frame for the AnomalyPoller thread.
            {
                double cf, sr;
                {
                    std::lock_guard<std::mutex> lk(params_mutex_);
                    cf = center_freq_;
                    sr = sample_rate_;
                }
                std::lock_guard<std::mutex> lk(fft_mutex_);
                latest_fft_             = magnitude;
                latest_fft_center_freq_ = cf;
                latest_fft_sample_rate_ = sr;
            }

            output_.push(magnitude);
        }

        // Cleanup device resources before reconnect or final exit.
        try {
            device->deactivateStream(stream);
            device->closeStream(stream);
            SoapySDR::Device::unmake(device);
        } catch (const std::exception& e) {
            LOG_WARN("Device cleanup error: " << e.what());
        }

        if (running_) {
            LOG_INFO("Reconnecting SDR device in 5 s...");
            interruptible_sleep(running_, 5000);
        }
    }

    fftwf_destroy_plan(plan);
    fftwf_free(fft_out);

    LOG_INFO("DSP thread exited cleanly");
}
