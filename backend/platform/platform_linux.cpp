#ifdef __linux__

#include "platform.h"
#include "log.h"
#include <csignal>
#include <sys/stat.h>

// Signal handler must be async-signal-safe; all it does is write to an atomic.
static std::atomic<bool>* g_running = nullptr;

static void signal_handler(int sig) {
    if (g_running) {
        g_running->store(false, std::memory_order_relaxed);
    }
    // Re-raise so the process exits with the correct status if stop() stalls.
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

    // Warn if the RTL-SDR udev rule is absent — the device will require root without it.
    struct stat st{};
    if (stat("/etc/udev/rules.d/20-rtlsdr.rules", &st) != 0) {
        LOG_WARN("RTL-SDR udev rule not found at /etc/udev/rules.d/20-rtlsdr.rules");
        LOG_WARN("The device may require root access. See README for setup instructions.");
    }
}

#endif // __linux__
