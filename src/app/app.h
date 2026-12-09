#pragma once
#include <chrono>

#include "platform/xr_runtime.h"
#include "render/renderer.h"

class App {
public:
    bool init(const PlatformInfo& platform);
    void tick();  // one iteration of the main loop; call repeatedly
    void shutdown();
    bool exitRequested() const { return xr_.exitRequested(); }
    bool sessionRunning() const { return xr_.sessionRunning(); }

private:
    void logStats(const XrFrame& f);

    VkContext vk_;
    XrRuntime xr_;
    Renderer renderer_;
    bool prevTrigger_[2] = {false, false};

    std::chrono::steady_clock::time_point statsStart_{};
    int statFrames_ = 0;
    double statCpuMs_ = 0, statPeriodMs_ = 0;
};
