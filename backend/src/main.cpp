// spectrald — SpectralSDR daemon entry point

#include "platform.h"
#include "Config.h"
#include "RingBuffer.h"
#include "Spectrometer.h"
#include "WebSocketServer.h"
#include "AISidecarClient.h"
#include "AnomalyPoller.h"
#include "HintRequester.h"
#include "log.h"

#include <atomic>
#include <chrono>
#include <thread>
#include <stdexcept>
#include <string>
#include <cstring>

#ifndef SPECTRAL_VERSION
#define SPECTRAL_VERSION "dev"
#endif

static void print_banner(const Config& cfg) {
    std::cout
        << "\n"
        << "  ╔══════════════════════════════════════╗\n"
        << "  ║         SpectralSDR  v" SPECTRAL_VERSION "          ║\n"
        << "  ╚══════════════════════════════════════╝\n"
        << "\n";
    LOG_INFO("device         = " << cfg.device);
    LOG_INFO("center_freq    = " << cfg.center_freq << " Hz");
    LOG_INFO("sample_rate    = " << cfg.sample_rate << " Hz");
    LOG_INFO("host           = " << cfg.host);
    LOG_INFO("ws_port        = " << cfg.ws_port);
    LOG_INFO("ai_sidecar_url = " << cfg.ai_sidecar_url);
    LOG_INFO("llm_backend    = " << cfg.llm_backend);
    std::cout << "\n";
}

int main(int argc, char* argv[]) {
    // --- Parse command line ---
    std::string config_path = "spectralsdr.conf";
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--config") == 0 && i + 1 < argc) {
            config_path = argv[++i];
        }
    }

    // --- Platform init (installs signal handlers, runs OS-specific checks) ---
    std::atomic<bool> running{true};
    platform_init(running);

    // --- Load config ---
    Config cfg;
    try {
        cfg = Config::load(config_path);
    } catch (const std::exception& e) {
        LOG_ERROR("Config error: " << e.what());
        return 1;
    }

    print_banner(cfg);

    // --- Shared ring buffer (capacity = 32 FFT frames) ---
    RingBuffer<std::vector<float>> ring(32);

    // --- Subsystems ---
    Spectrometer    spectrometer(cfg, ring);
    WebSocketServer server(cfg, ring, spectrometer);
    AISidecarClient ai_client(cfg, server);
    AnomalyPoller   anomaly_poller(cfg, server, spectrometer);
    HintRequester   hint_requester(cfg, server);

    // Wire AI sidecar so Spectrometer pushes IQ snapshots to it.
    spectrometer.attachAISidecar(&ai_client);

    // Wire device status callback so Spectrometer can broadcast reconnect events.
    spectrometer.setDeviceStatusCallback([&server](const std::string& json) {
        server.broadcastText(json);
    });

    // Wire HintRequester so WebSocketServer can dispatch get_hint commands.
    server.setHintRequester(&hint_requester);

    // --- Start threads ---
    spectrometer.start();
    server.start();
    ai_client.start();
    anomaly_poller.start();

    LOG_INFO("spectrald running — press Ctrl+C to stop");

    // --- Block until SIGINT / SIGTERM sets running = false ---
    while (running.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    LOG_INFO("Shutting down...");

    // --- Stop in reverse order ---
    anomaly_poller.stop();
    ai_client.stop();
    server.stop();
    spectrometer.stop();

    LOG_INFO("Shutdown complete.");
    return 0;
}
