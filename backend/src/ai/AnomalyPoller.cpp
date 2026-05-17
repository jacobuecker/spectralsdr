#include "AnomalyPoller.h"
#include "WebSocketServer.h"
#include "Spectrometer.h"

#include <nlohmann/json.hpp>
#include <curl/curl.h>

#include <chrono>
#include <cmath>
#include <sstream>

using json = nlohmann::json;

static size_t curl_write_cb(char* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* s = static_cast<std::string*>(userdata);
    s->append(ptr, size * nmemb);
    return size * nmemb;
}

AnomalyPoller::AnomalyPoller(const Config& config,
                               WebSocketServer& ws_server,
                               Spectrometer& spectrometer)
    : config_(config)
    , ws_server_(ws_server)
    , spectrometer_(spectrometer)
{}

AnomalyPoller::~AnomalyPoller() {
    stop();
}

void AnomalyPoller::start() {
    running_ = true;
    thread_  = std::thread(&AnomalyPoller::run, this);
}

void AnomalyPoller::stop() {
    running_ = false;
    if (thread_.joinable()) thread_.join();
}

void AnomalyPoller::run() {
    constexpr int TICK_MS = 10;

    // Initial offset so anomaly polls interleave with classifier polls.
    int ticks_remaining = INITIAL_DELAY_MS / TICK_MS;
    bool initial_delay_done = false;

    while (running_) {
        std::this_thread::sleep_for(std::chrono::milliseconds(TICK_MS));
        if (--ticks_remaining > 0) continue;

        if (!initial_delay_done) {
            initial_delay_done = true;
        }
        ticks_remaining = POLL_INTERVAL_MS / TICK_MS;

        double center_freq = 0.0, sample_rate = 0.0;
        std::vector<float> fft = spectrometer_.getLatestFFT(center_freq, sample_rate);
        if (fft.empty()) continue;

        // Detect retuning — reset baseline if frequency shifted significantly.
        if (last_center_freq_ != 0.0 &&
            std::abs(center_freq - last_center_freq_) > RETUNE_THRESHOLD_HZ)
        {
            resetBaseline(center_freq);
        }
        last_center_freq_ = center_freq;

        const std::string req = buildRequestJson(fft, center_freq, sample_rate);
        postAndBroadcast(req, center_freq);
    }
}

std::string AnomalyPoller::buildRequestJson(const std::vector<float>& fft_bins,
                                             double center_freq_hz,
                                             double sample_rate_hz) const {
    json j;
    j["fft_bins"]       = fft_bins;
    j["center_freq_hz"] = center_freq_hz;
    j["sample_rate_hz"] = sample_rate_hz;
    return j.dump();
}

void AnomalyPoller::postAndBroadcast(const std::string& json_body,
                                      double center_freq_hz) {
    CURL* curl = curl_easy_init();
    if (!curl) {
        LOG_ERROR("AnomalyPoller: curl_easy_init failed");
        return;
    }

    std::string response_body;
    const std::string url = config_.ai_sidecar_url + "/anomaly";

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");
    headers = curl_slist_append(headers, "Accept: application/json");

    curl_easy_setopt(curl, CURLOPT_URL,           url.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS,    json_body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, (long)json_body.size());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER,    headers);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS,    400L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA,     &response_body);
    curl_easy_setopt(curl, CURLOPT_FAILONERROR,   0L);

    const CURLcode res = curl_easy_perform(curl);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        LOG_WARN("AnomalyPoller request failed: " << curl_easy_strerror(res));
        return;
    }

    if (response_body.empty()) return;

    auto j = json::parse(response_body, nullptr, /*allow_exceptions=*/false);
    if (j.is_discarded()) {
        LOG_WARN("AnomalyPoller: non-JSON response from sidecar");
        return;
    }

    const bool is_anomaly   = j.value("is_anomaly", false);
    const std::string desc  = j.value("description", "");
    const bool warming_up   = !is_anomaly && desc.find('%') != std::string::npos;

    // Broadcast if there's an active anomaly or the baseline is still warming up.
    if (!is_anomaly && !warming_up) return;

    j["type"] = "anomaly";
    j["center_freq_hz"] = center_freq_hz;
    j["timestamp_ms"] = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();

    ws_server_.broadcastText(j.dump());
}

void AnomalyPoller::resetBaseline(double center_freq_hz) {
    CURL* curl = curl_easy_init();
    if (!curl) return;

    const std::string url = config_.ai_sidecar_url +
        "/anomaly/reset?center_freq_hz=" + std::to_string(center_freq_hz);

    curl_easy_setopt(curl, CURLOPT_URL,         url.c_str());
    curl_easy_setopt(curl, CURLOPT_POST,        1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS,  "");
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS,  400L);
    curl_easy_setopt(curl, CURLOPT_FAILONERROR, 0L);

    curl_easy_perform(curl);
    curl_easy_cleanup(curl);

    LOG_INFO("[INFO] Anomaly baseline reset for new frequency");
}
