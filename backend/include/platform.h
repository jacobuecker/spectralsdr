#pragma once
#include <atomic>

// Implemented in platform/platform_linux.cpp or platform/platform_macos.cpp.
// Registers OS signal handlers and performs platform-specific startup checks.
void platform_init(std::atomic<bool>& running);
