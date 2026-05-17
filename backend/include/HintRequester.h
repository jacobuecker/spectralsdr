#pragma once
#include "Config.h"
#include "log.h"
#include <string>
#include <atomic>
#include <mutex>

// Forward declaration — avoids circular header dependency.
class WebSocketServer;

// ---------------------------------------------------------------------------
// HintRequester
//
// Handles "get_hint" WebSocket commands from browser clients.
// On each request:
//   1. Immediately broadcasts hint_thinking to all WS clients.
//   2. Fires a detached background thread that POSTs to spectral-ai /hint.
//   3. Broadcasts the completed hint (or error) back to all WS clients.
//
// Only one hint request is in flight at a time; concurrent requests are
// dropped with a log warning to avoid piling up LLM calls.
// ---------------------------------------------------------------------------
class HintRequester {
public:
    explicit HintRequester(const Config& config, WebSocketServer& ws_server);

    // Called from the WS thread when a get_hint command arrives.
    // hint_payload_json: the full browser command JSON (with "cmd" field present).
    // center_freq_hz: echoed back in hint_thinking / hint messages.
    void requestHintAsync(const std::string& hint_payload_json,
                          double center_freq_hz);

private:
    void doRequest(const std::string& hint_payload_json, double center_freq_hz);

    Config           config_;
    WebSocketServer& ws_server_;
    std::atomic<bool> in_flight_{false};
};
