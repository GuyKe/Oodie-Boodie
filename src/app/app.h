#pragma once
#include <chrono>
#include <string>

#include "ape/game.h"
#include "audio/audio.h"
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
    void handleEvents(const XrFrame& frame, const glm::vec3 handLocal[2]);

    VkContext vk_;
    XrRuntime xr_;
    Renderer renderer_;
    GltfSkinnedModel avatarModel_;
    GorillaAvatar avatar_;
    bool avatarOn_ = false, decorOn_ = false, audioOn_ = false;
    Audio audio_;
    Game game_;
    std::string savePath_;
    bool dynShown_ = false;
    CollisionWorld world_;
    ArmLocomotion loco_{&world_};
    bool locoReady_ = false;
    float defaultRest_ = 0.35f;
    std::chrono::steady_clock::time_point lastFrameTime_{};
    double clock_ = 0;
    bool prevTouch_[2] = {false, false};

    std::chrono::steady_clock::time_point statsStart_{};
    int statFrames_ = 0;
    double statCpuMs_ = 0, statPeriodMs_ = 0;
};
