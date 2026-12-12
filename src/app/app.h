#pragma once
#include <chrono>

#include "avatar/gorilla_avatar.h"
#include "locomotion/arm_locomotion.h"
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
    GltfSkinnedModel avatarModel_;
    GorillaAvatar avatar_;
    bool avatarOn_ = false;
    bool mapOn_ = false;           // the cave map is loaded (otherwise the gray-box level)
    glm::vec3 spawn_{0};           // world floor point the player starts on
    CollisionWorld world_;
    ArmLocomotion loco_{&world_};
    bool locoReady_ = false;
    std::chrono::steady_clock::time_point lastFrameTime_{};
    glm::vec3 lastRig_{0};
    bool prevTouch_[2] = {false, false};

    std::chrono::steady_clock::time_point statsStart_{};
    int statFrames_ = 0;
    double statCpuMs_ = 0, statPeriodMs_ = 0;
};
