#include "AISidecarClient.h"
#include "WebSocketServer.h"

#include <nlohmann/json.hpp>
#include <curl/curl.h>

#include <chrono>
#include <sstream>

using json = nlohmann::json;

// ---------------------------------------------------------------------------
// libcurl write callback — appends response bytes to a std::string.
// ---------------------------------------------------------------------------
static size_t curl_write_cb(char* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* s = static_cast<std::string*>(userdata);
    s->append(ptr, size * nmemb);
    return size * nmemb;
}

// ---------------------------------------------------------------------------
// Construction / destruction
// ---------------------------------------------------------------------------
AISidecarClient::AISidecarClient(const Config& config, WebSocketServer& ws_server)
    : config_(config)
    , ws_server_(ws_server)
{
    curl_global_init(CURL_GLOBAL_DEFAULT);
}

AISidecarClient::~AISidecarClient() {
    stop();
    curl_global_cleanup();
}

void AISidecarClient::start() {
    running_ = true;
    thread_  = std::thread(&AISidecarClient::run, this);
}

void AISidecarClient::stop() {
    running_ = false;
    if (thread_.joinable()) thread_.join();
}

// ---------------------------------------------------------------------------
// pushIQSnapshot — called from the Spectrometer DSP thread.
// ---------------------------------------------------------------------------
void AISidecarClient::pushIQSnapshot(const std::vector<float>& iq,
                                     double center_freq_hz,
                                     double sample_rate_hz) {
    std::lock_guard<std::mutex> lk(snapshot_mutex_);
    latest_iq_           = iq;   // copy — DSP buffer may be reused immediately
    latest_center_freq_  = center_freq_hz;
    latest_sample_rate_  = sample_rate_hz;
    snapshot_ready_      = true;
}

// ---------------------------------------------------------------------------
// run — AI background thread, fires every CLASSIFY_INTERVAL_MS.
// ---------------------------------------------------------------------------
void AISidecarClient::run() {
    // Sleep in 10 ms increments so stop() is responsive.
    constexpr int TICK_MS = 10;
    int ticks_remaining   = CLASSIFY_INTERVAL_MS / TICK_MS;

    while (running_) {
        std::this_thread::sleep_for(std::chrono::milliseconds(TICK_MS));
        if (--ticks_remaining > 0) continue;
        ticks_remaining = CLASSIFY_INTERVAL_MS / TICK_MS;

        // Take a snapshot (non-blocking).
        std::vector<float> iq;
        double center_freq, sample_rate;
        {
            std::lock_guard<std::mutex> lk(snapshot_mutex_);
            if (!snapshot_ready_) continue;
            iq            = latest_iq_;
            center_freq   = latest_center_freq_;
            sample_rate   = latest_sample_rate_;
            snapshot_ready_ = false;
        }

        if (iq.empty()) continue;

        const std::string req = buildRequestJson(iq, center_freq, sample_rate);
        postAndBroadcast(req);
    }
}

// ---------------------------------------------------------------------------
// buildRequestJson — serialise IQ to the /classify request body.
// ---------------------------------------------------------------------------
std::string AISidecarClient::buildRequestJson(const std::vector<float>& iq,
                                              double center_freq_hz,
                                              double sample_rate_hz) const {
    // iq is interleaved: [I0, Q0, I1, Q1, ...]
    std::vector<float> i_ch, q_ch;
    i_ch.reserve(iq.size() / 2);
    q_ch.reserve(iq.size() / 2);
    for (size_t k = 0; k + 1 < iq.size(); k += 2) {
        i_ch.push_back(iq[k]);
        q_ch.push_back(iq[k + 1]);
    }

    json j;
    j["i_samples"]      = i_ch;
    j["q_samples"]      = q_ch;
    j["center_freq_hz"] = center_freq_hz;
    j["sample_rate_hz"] = sample_rate_hz;
    return j.dump();
}

// ---------------------------------------------------------------------------
// postAndBroadcast — HTTP POST + forward result to WebSocket clients.
// ---------------------------------------------------------------------------
void AISidecarClient::postAndBroadcast(const std::string& json_body) {
    CURL* curl = curl_easy_init();
    if (!curl) {
        LOG_ERROR("AISidecarClient: curl_easy_init failed");
        return;
    }

    std::string response_body;
    const std::string url = config_.ai_sidecar_url + "/classify";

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
    // Suppress output on error; we log manually.
    curl_easy_setopt(curl, CURLOPT_FAILONERROR,   0L);

    const CURLcode res = curl_easy_perform(curl);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        LOG_WARN("AI sidecar request failed: " << curl_easy_strerror(res));
        return;
    }

    if (response_body.empty()) return;

    // Retrieve center_freq for enrichment (snapshot may have moved on; use what we sent)
    double center_freq = 0.0;
    {
        std::lock_guard<std::mutex> lk(snapshot_mutex_);
        center_freq = latest_center_freq_;
    }

    const std::string enriched = enrichClassificationJson(response_body, center_freq);
    if (!enriched.empty()) {
        ws_server_.broadcastText(enriched);
    }
}

// ---------------------------------------------------------------------------
// enrichClassificationJson — add type + timestamp to the sidecar response.
// ---------------------------------------------------------------------------
std::string AISidecarClient::enrichClassificationJson(const std::string& response_json,
                                                       double center_freq_hz) const {
    auto j = json::parse(response_json, nullptr, /*allow_exceptions=*/false);
    if (j.is_discarded()) {
        LOG_WARN("AISidecarClient: non-JSON response from sidecar");
        return "";
    }

    j["type"] = "classification";
    j["timestamp_ms"] = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();

    // If the sidecar didn't echo center_freq_hz, add it ourselves.
    if (!j.contains("center_freq_hz")) {
        j["center_freq_hz"] = center_freq_hz;
    }

    return j.dump();
}
