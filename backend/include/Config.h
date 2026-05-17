#pragma once
#include <string>

struct Config {
    std::string device;         // SoapySDR device string, e.g. "driver=rtlsdr"
    double      sample_rate;    // Hz, default 2400000
    double      center_freq;    // Hz, default 100000000
    std::string host;           // Bind address, default "0.0.0.0"
    int         ws_port;        // WebSocket port, default 7373
    std::string ai_sidecar_url; // e.g. "http://localhost:8080"
    std::string llm_backend;    // "ollama" or "claude"
    std::string ollama_url;     // default "http://localhost:11434"
    std::string claude_api_key; // default ""
    std::string frontend_path;  // absolute path to frontend/dist; auto-detected if empty

    // Parse spectralsdr.conf; returns defaults() if file is missing.
    static Config load(const std::string& path);
    static Config defaults();
};
