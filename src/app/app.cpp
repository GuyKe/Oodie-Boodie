#include "app.h"

#include "common/log.h"
#include "scene.h"

bool App::init(const PlatformInfo& platform) {
    if (!xr_.init(platform, &vk_)) return false;
    if (!renderer_.init(&vk_, xr_.colorFormat(), xr_.extent(), xr_.images())) {
        LOGE("Renderer init failed");
        return false;
    }
    statsStart_ = std::chrono::steady_clock::now();
    LOGI("Initialised. Waiting for the session to become ready...");
    return true;
}

void App::tick() {
    xr_.pollEvents();
    if (!xr_.sessionRunning()) return;

    auto t0 = std::chrono::steady_clock::now();
    XrFrame frame;
    if (!xr_.beginFrame(frame)) return;  // blocks in xrWaitFrame: this is the vsync
    auto t1 = std::chrono::steady_clock::now();

    bool submitted = false;
    if (frame.shouldRender) {
        // Haptic tick when a trigger is pulled: quick way to check input + output on a real headset.
        for (int h = 0; h < 2; ++h) {
            bool down = frame.hands[h].trigger > 0.8f;
            if (down && !prevTrigger_[h]) xr_.vibrate((Hand)h, 0.5f, 0.05f);
            prevTrigger_[h] = down;
        }
        uint32_t idx;
        if (xr_.acquireImage(idx)) {
            SceneFrame scene;
            buildScene(scene, frame);
            renderer_.render(idx, scene);
            xr_.releaseImage();
            submitted = true;
        }
    }
    xr_.endFrame(frame, submitted);

    auto t2 = std::chrono::steady_clock::now();
    statCpuMs_ += std::chrono::duration<double, std::milli>(t2 - t1).count();  // work excluding the vsync wait
    statPeriodMs_ += frame.displayPeriod / 1e6;
    ++statFrames_;
    (void)t0;
    logStats(frame);
}

void App::logStats(const XrFrame&) {
    auto now = std::chrono::steady_clock::now();
    double secs = std::chrono::duration<double>(now - statsStart_).count();
    if (secs < 2.0 || statFrames_ == 0) return;
    LOGI("%.1f fps | app CPU %.2f ms/frame | display period %.2f ms (%.1f Hz)", statFrames_ / secs, statCpuMs_ / statFrames_,
         statPeriodMs_ / statFrames_, 1000.0 / (statPeriodMs_ / statFrames_));
    statsStart_ = now;
    statFrames_ = 0;
    statCpuMs_ = statPeriodMs_ = 0;
}

void App::shutdown() {
    if (vk_.device) vkDeviceWaitIdle(vk_.device);
    renderer_.shutdown();
    xr_.shutdown();
    vk_.destroy();
}
