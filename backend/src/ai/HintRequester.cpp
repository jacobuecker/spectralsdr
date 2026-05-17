#include "HintRequester.h"
#include "WebSocketServer.h"

#include <nlohmann/json.hpp>
#include <curl/curl.h>

#include <chrono>
#include <thread>

using json = nlohmann::json;

// ---------------------------------------------------------------------------
// libcurl write callback
// ---------------------------------------------------------------------------
static size_t hint_curl_write_cb(char* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* s = static_cast<std::string*>(userdata);
    s->append(ptr, size * nmemb);
    return size * nmemb;
}

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------
HintRequester::HintRequester(const Config& config, WebSocketServer& ws_server)
    : config_(config)
    , ws_server_(ws_server)
{}

// ---------------------------------------------------------------------------
// requestHintAsync — called from the WS thread, must not block.
// ---------------------------------------------------------------------------
void HintRequester::requestHintAsync(const std::string& hint_payload_json,
                                     double center_freq_hz)
{
    if (in_flight_.exchange(true)) {
        LOG_WARN("HintRequester: request already in flight, dropping new request");
        return;
    }

    // Broadcast hint_thinking immediately so the frontend shows a spinner.
    {
        json thinking;
        thinking["type"]          = "hint_thinking";
        thinking["center_freq_hz"] = center_freq_hz;
        ws_server_.broadcastText(thinking.dump());
    }

    // Detached thread does the slow HTTP call.
    std::thread([this, hint_payload_json, center_freq_hz]() {
        doRequest(hint_payload_json, center_freq_hz);
        in_flight_.store(false);
    }).detach();
}

// ---------------------------------------------------------------------------
// doRequest — runs on a detached background thread.
// ---------------------------------------------------------------------------
void HintRequester::doRequest(const std::string& hint_payload_json, double center_freq_hz)
{
    // Build the /hint request body from the browser command JSON.
    // Strip "cmd" and keep the rest; the sidecar /hint schema matches.
    std::string post_body;
    {
        auto j = json::parse(hint_payload_json, nullptr, /*allow_exceptions=*/false);
        if (j.is_discarded()) {
            LOG_WARN("HintRequester: invalid hint payload JSON");
            json err;
            err["type"]          = "hint";
            err["hint"]          = "[Error: malformed hint request]";
            err["source"]        = "error";
            err["center_freq_hz"] = center_freq_hz;
            err["timestamp_ms"]  = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count();
            ws_server_.broadcastText(err.dump());
            return;
        }
        j.erase("cmd");
        post_body = j.dump();
    }

    CURL* curl = curl_easy_init();
    if (!curl) {
        LOG_ERROR("HintRequester: curl_easy_init failed");
        return;
    }

    std::string response_body;
    const std::string url = config_.ai_sidecar_url + "/hint";

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");
    headers = curl_slist_append(headers, "Accept: application/json");

    curl_easy_setopt(curl, CURLOPT_URL,           url.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS,    post_body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, (long)post_body.size());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER,    headers);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS,    30000L);  // 30 s — LLM can be slow
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, hint_curl_write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA,     &response_body);
    curl_easy_setopt(curl, CURLOPT_FAILONERROR,   0L);

    const CURLcode res = curl_easy_perform(curl);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    const long timestamp_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();

    if (res != CURLE_OK) {
        LOG_WARN("HintRequester: sidecar request failed: " << curl_easy_strerror(res));
        json err;
        err["type"]          = "hint";
        err["hint"]          = std::string("[Error: could not reach AI sidecar — ") + curl_easy_strerror(res) + "]";
        err["source"]        = "error";
        err["center_freq_hz"] = center_freq_hz;
        err["timestamp_ms"]  = timestamp_ms;
        ws_server_.broadcastText(err.dump());
        return;
    }

    // Parse sidecar response and re-broadcast as a "hint" WS message.
    auto sidecar = json::parse(response_body, nullptr, /*allow_exceptions=*/false);
    if (sidecar.is_discarded()) {
        LOG_WARN("HintRequester: non-JSON response from sidecar");
        json err;
        err["type"]          = "hint";
        err["hint"]          = "[Error: invalid response from AI sidecar]";
        err["source"]        = "error";
        err["center_freq_hz"] = center_freq_hz;
        err["timestamp_ms"]  = timestamp_ms;
        ws_server_.broadcastText(err.dump());
        return;
    }

    json out;
    out["type"]          = "hint";
    out["hint"]          = sidecar.value("hint", "");
    out["source"]        = sidecar.value("source", "unknown");
    out["center_freq_hz"] = center_freq_hz;
    out["timestamp_ms"]  = timestamp_ms;

    LOG_INFO("HintRequester: hint received (" << out["source"].get<std::string>()
             << "), " << out["hint"].get<std::string>().size() << " chars");

    ws_server_.broadcastText(out.dump());
}
