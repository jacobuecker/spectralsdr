#ifdef __APPLE__

#include "platform.h"
#include "log.h"
#include <csignal>

static std::atomic<bool>* g_running = nullptr;

static void signal_handler(int sig) {
    if (g_running) {
        g_running->store(false, std::memory_order_relaxed);
    }
    if (sig == SIGINT) std::signal(SIGINT, SIG_DFL);
}

void platform_init(std::atomic<bool>& running) {
    g_running = &running;

    struct sigaction sa{};
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT,  &sa, nullptr);
    sigaction(SIGTERM, &sa, nullptr);

    // On macOS, USB device access is managed by IOKit and does not need udev rules.
    // SoapyRTLSDR must be installed via: brew install --cask soapyrtlsdr
}

#endif // __APPLE__
