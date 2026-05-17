#include "Config.h"
#include "log.h"
#include <fstream>
#include <stdexcept>

Config Config::defaults() {
    Config c;
    c.device         = "driver=rtlsdr";
    c.sample_rate    = 2400000.0;
    c.center_freq    = 100000000.0;
    c.host           = "0.0.0.0";
    c.ws_port        = 7373;
    c.ai_sidecar_url = "http://localhost:8080";
    c.llm_backend    = "ollama";
    c.ollama_url     = "http://localhost:11434";
    c.claude_api_key = "";
    return c;
}

static std::string trim(const std::string& s) {
    const std::string ws = " \t\r\n";
    auto start = s.find_first_not_of(ws);
    if (start == std::string::npos) return {};
    auto end = s.find_last_not_of(ws);
    return s.substr(start, end - start + 1);
}

// Strip an inline comment from a value string.
static std::string strip_comment(const std::string& s) {
    auto pos = s.find('#');
    return (pos == std::string::npos) ? s : trim(s.substr(0, pos));
}

Config Config::load(const std::string& path) {
    Config c = defaults();

    std::ifstream f(path);
    if (!f.is_open()) {
        LOG_WARN("Config file not found: " << path << " — using defaults");
        return c;
    }

    std::string line;
    while (std::getline(f, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;

        auto eq = line.find('=');
        if (eq == std::string::npos) continue;

        std::string key   = trim(line.substr(0, eq));
        std::string value = strip_comment(trim(line.substr(eq + 1)));

        if      (key == "device")            c.device         = value;
        else if (key == "sample_rate")       c.sample_rate    = std::stod(value);
        else if (key == "center_frequency")  c.center_freq    = std::stod(value);
        else if (key == "host")              c.host           = value;
        else if (key == "websocket_port")    c.ws_port        = std::stoi(value);
        else if (key == "ai_sidecar_url")    c.ai_sidecar_url = value;
        else if (key == "llm_backend")       c.llm_backend    = value;
        else if (key == "ollama_url")        c.ollama_url     = value;
        else if (key == "claude_api_key")    c.claude_api_key = value;
        else if (key == "frontend_path")     c.frontend_path  = value;
        else LOG_WARN("Unknown config key: " << key);
    }

    if (c.sample_rate <= 0.0)
        throw std::runtime_error("sample_rate must be a positive non-zero value");
    if (c.center_freq <= 0.0)
        throw std::runtime_error("center_frequency must be a positive non-zero value");
    if (c.ws_port < 1024 || c.ws_port > 65535)
        throw std::runtime_error("websocket_port must be in range 1024–65535");

    LOG_INFO("device         = " << c.device);
    LOG_INFO("sample_rate    = " << c.sample_rate);
    LOG_INFO("center_freq    = " << c.center_freq);
    LOG_INFO("host           = " << c.host);
    LOG_INFO("ws_port        = " << c.ws_port);
    LOG_INFO("ai_sidecar_url = " << c.ai_sidecar_url);
    LOG_INFO("llm_backend    = " << c.llm_backend);
    LOG_INFO("ollama_url     = " << c.ollama_url);

    return c;
}
