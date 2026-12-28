#pragma once
#include <atomic>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

#include "audio/audio.h"
#include "game/game.h"
#include "locomotion/arm_locomotion.h"
#include "platform/xr_runtime.h"
#include "render/renderer.h"

class App {
public:
    bool init(const PlatformInfo& platform);
    void tick();  // one iteration of the main loop; call repeatedly
    void shutdown();
    bool exitRequested() const { return failed_ || xr_.exitRequested(); }
    bool sessionRunning() const { return xr_.sessionRunning(); }

private:
    void logStats(const XrFrame& f);
    void handleEvents(const XrFrame& frame, const glm::vec3 handLocal[2]);
    void takeCollision();
    bool finishLoading();      // uploads what the loader thread has made

    // Building the maps takes seconds. It happens on its own thread, so Android and the headset are answered all the while
    // (an app that goes quiet for five seconds is offered to the player to be closed).
    std::thread loader_;
    std::atomic<bool> built_{false};
    std::vector<ZoneMesh> zones_;
    bool ready_ = false, failed_ = false;

    VkContext vk_;
    XrRuntime xr_;
    Renderer renderer_;
    bool audioOn_ = false;
    Audio audio_;
    Game game_;
    std::string savePath_;
    CollisionWorld world_;
    ArmLocomotion loco_{&world_};
    bool locoReady_ = false;
    std::chrono::steady_clock::time_point lastFrameTime_{};
    double clock_ = 0;
    bool prevTouch_[2] = {false, false};

    std::chrono::steady_clock::time_point statsStart_{};
    int statFrames_ = 0;
    double statCpuMs_ = 0, statPeriodMs_ = 0;
};
