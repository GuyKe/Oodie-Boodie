#include "app.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <string>

#include <glm/gtc/matrix_transform.hpp>

#include "common/log.h"

bool App::init(const PlatformInfo& platform) {
    if (!xr_.init(platform, &vk_)) return false;
    if (!renderer_.init(&vk_, xr_.colorFormat(), xr_.extent(), xr_.images())) {
        LOGE("Renderer init failed");
        return false;
    }
    savePath_ = std::string(platform.dataPath ? platform.dataPath : ".") + "/facility.sav";
    loader_ = std::thread([this] {
        const auto t0 = std::chrono::steady_clock::now();
        Save save;
        if (!loadSave(savePath_, save)) LOGI("No save file yet (%s)", savePath_.c_str());
        game_.init(save, (uint32_t)std::time(nullptr), Z_NEXUS);
        for (int z = 0; z < Z_COUNT; ++z) zones_.push_back(game_.map(z).zone());
        LOGI("Maps built in %.1f s", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        built_ = true;
    });
    return true;
}

bool App::finishLoading() {   // the graphics queue belongs to this thread
    loader_.join();
    const auto t0 = std::chrono::steady_clock::now();
    if (!renderer_.loadAssets()) { LOGE("The built-in textures or characters could not be loaded"); return false; }
    xr_.pollEvents();
    size_t tris = 0;
    for (int z = 0; z < Z_COUNT; ++z) tris += game_.map(z).triangles();
    if (!renderer_.setZones(zones_)) { LOGE("The maps could not be uploaded"); return false; }
    zones_ = {};
    LOGI("Maps ready: %zu triangles in %d zones, uploaded in %.1f s", tris, (int)Z_COUNT, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    takeCollision();
    audioOn_ = audio_.init();
    statsStart_ = std::chrono::steady_clock::now();
    ready_ = true;
    return true;
}

void App::takeCollision() {
    std::vector<glm::vec3> p;
    std::vector<uint32_t> i;
    if (game_.takeStatic(p, i)) world_.setMesh(p, i);
    if (game_.takeDoors(p, i)) world_.setExtraMesh(p, i);
}

void App::handleEvents(const XrFrame& frame, const glm::vec3 handLocal[2]) {
    const glm::vec3 head = loco_.headWorld();
    const glm::vec3 headFwd = -glm::vec3(glm::inverse(frame.eyes[0].view)[2]);
    glm::vec3 right = glm::cross(headFwd, glm::vec3(0, 1, 0));
    right = glm::length(right) > 1e-3f ? glm::normalize(right) : glm::vec3(1, 0, 0);
    for (const GameEvent& ev : game_.takeEvents()) {
        switch (ev.type) {
        case GameEvent::Sfx: {
            float gain = ev.gain, pan = 0;
            if (ev.positional) {
                const glm::vec3 d = ev.pos - head;
                const float dist = glm::length(d);
                gain *= std::clamp(1.25f - dist / 28.0f, 0.06f, 1.0f);
                if (dist > 0.3f) pan = std::clamp(glm::dot(d / dist, right), -1.0f, 1.0f);
            }
            audio_.playSound(ev.id, gain, ev.amount > 0 ? ev.amount : 1.0f, pan);
            break;
        }
        case GameEvent::Music: audio_.playMusic(ev.id, 2.0f); break;
        case GameEvent::Haptic:
            if (ev.id != 1) xr_.vibrate(HAND_LEFT, ev.amount, 0.2f);
            if (ev.id != 0) xr_.vibrate(HAND_RIGHT, ev.amount, 0.2f);
            break;
        case GameEvent::Launch: loco_.launch(ev.pos); break;
        case GameEvent::Carry: loco_.shift(ev.pos); break;
        case GameEvent::Teleport: {
            takeCollision();   // the new map first
            loco_.params().restHeight = game_.restHeight();
            const glm::vec3 origin = ev.pos;
            loco_.reset(frame.head, handLocal, origin);
            break;
        }
        }
    }
}

void App::tick() {
    if (failed_) return;
    xr_.pollEvents();
    if (!ready_) {
        if (built_ && !finishLoading()) { failed_ = true; return; }
        if (!ready_) {
            XrFrame idle;   // empty frames keep the headset's compositor content while we build
            if (xr_.sessionRunning() && xr_.beginFrame(idle)) xr_.endFrame(idle, false);
            else std::this_thread::sleep_for(std::chrono::milliseconds(10));
            return;
        }
    }
    audio_.setPaused(!xr_.sessionRunning());
    if (!xr_.sessionRunning()) { std::this_thread::sleep_for(std::chrono::milliseconds(10)); return; }

    XrFrame frame;
    if (!xr_.beginFrame(frame)) return;  // blocks in xrWaitFrame: this is the vsync
    auto t1 = std::chrono::steady_clock::now();

    bool submitted = false;
    if (frame.shouldRender) {
        auto now = std::chrono::steady_clock::now();
        float dt = lastFrameTime_.time_since_epoch().count() == 0 ? 1.0f / 90.0f : std::chrono::duration<float>(now - lastFrameTime_).count();
        lastFrameTime_ = now;
        dt = std::clamp(dt, 1.0f / 240.0f, 1.0f / 30.0f);
        clock_ += dt;
        // An untracked (or lost!) hand counts as released: tuck it near the chest so it cannot leave a phantom grip on a surface.
        glm::vec3 handLocal[2];
        for (int h = 0; h < 2; ++h) {
            if (game_.handMissing(h)) frame.hands[h].active = false;
            handLocal[h] = frame.hands[h].active ? frame.hands[h].pos : frame.head + glm::vec3(h == 0 ? -0.2f : 0.2f, -0.2f, -0.3f);
        }
        if (!locoReady_) {
            loco_.params().restHeight = game_.restHeight();
            loco_.reset(frame.head, handLocal, game_.map().marker("spawn")->pos);
            locoReady_ = true;
        }
        // tall in the safe rooms, low outside: change gently when walking through the airlock
        loco_.params().restHeight += std::clamp(game_.restHeight() - loco_.params().restHeight, -dt * 0.5f, dt * 0.5f);
        glm::vec3 grabbed;
        const bool held = game_.held(grabbed);
        loco_.update(dt, frame.head, handLocal, !held);
        if (held) { loco_.launch(glm::vec3(0)); loco_.shift(grabbed - loco_.headWorld()); }

        // ---- the game ----
        Game::Input gi;
        gi.dt = dt;
        gi.head = loco_.headWorld();
        const glm::mat3 cam = glm::mat3(glm::inverse(frame.eyes[0].view));
        gi.look = glm::normalize(glm::quat_cast(glm::mat3(-cam[0], cam[1], -cam[2])));
        for (int h = 0; h < 2; ++h) {
            gi.hands[h].active = frame.hands[h].active;
            gi.hands[h].pos = held ? loco_.handFree(h) : loco_.handWorld(h);
            gi.hands[h].rot = frame.hands[h].rot;
            gi.hands[h].trigger = frame.hands[h].trigger;
            gi.hands[h].squeeze = frame.hands[h].squeeze;
            gi.touch[h] = !held && loco_.handTouching(h);
            gi.lamp |= frame.hands[h].active && frame.hands[h].secondary > 0.8f;
        }
        loco_.setFlying(game_.flying());
        gi.a = frame.hands[1].active && frame.hands[1].primary > 0.8f;
        game_.update(gi);
        loco_.setFlying(game_.flying());
        loco_.shift(game_.flight());
        handleEvents(frame, handLocal);
        audio_.setMusicVolume(game_.save().music);
        audio_.setSfxVolume(game_.save().sfx);
        audio_.setEcho(game_.echo());
        if (game_.takeSave() && !storeSave(savePath_, game_.save())) LOGW("Could not write save file %s", savePath_.c_str());
        takeCollision();

        // Haptic tap when a hand lands on a surface.
        for (int h = 0; h < 2; ++h) {
            bool touch = loco_.handTouching(h);
            if (touch && !prevTouch_[h]) xr_.vibrate((Hand)h, 0.4f, 0.04f);
            prevTouch_[h] = touch;
        }

        // Render in world space: shift the cameras by the rig (plus a little shake), and draw hands where they are pinned.
        glm::vec3 shake(0.0f);
        if (game_.shake() > 0.01f) {
            const float k = game_.shake() * 0.025f;
            shake = glm::vec3(std::sin((float)clock_ * 71.0f), std::sin((float)clock_ * 53.0f + 1.0f), std::sin((float)clock_ * 61.0f + 2.0f)) * k;
        }
        glm::mat4 toWorld = glm::translate(glm::mat4(1.0f), -loco_.rig() + shake);
        for (int e = 0; e < 2; ++e) frame.eyes[e].view = frame.eyes[e].view * toWorld;
        uint32_t idx;
        if (xr_.acquireImage(idx)) {
            SceneFrame scene;
            for (int e = 0; e < 2; ++e) {
                scene.viewProj[e] = frame.eyes[e].proj * frame.eyes[e].view;
                scene.eye[e] = glm::vec3(glm::inverse(frame.eyes[e].view)[3]);
            }
            MeshData dyn;
            game_.picture(scene, dyn);
            renderer_.updateDynamic(std::move(dyn));
            renderer_.render(idx, scene);
            xr_.releaseImage();
            submitted = true;
        }
    }
    xr_.endFrame(frame, submitted);

    auto t2 = std::chrono::steady_clock::now();
    statCpuMs_ += std::chrono::duration<double, std::milli>(t2 - t1).count();
    statPeriodMs_ += frame.displayPeriod / 1e6;
    ++statFrames_;
    logStats(frame);
}

void App::logStats(const XrFrame&) {
    auto now = std::chrono::steady_clock::now();
    double secs = std::chrono::duration<double>(now - statsStart_).count();
    if (secs < 2.0 || statFrames_ == 0) return;
    LOGI("%.1f fps | app CPU %.2f ms/frame | display %.1f Hz | head y=%.2f pos=(%.1f, %.1f) speed=%.1f zone=%d", statFrames_ / secs, statCpuMs_ / statFrames_,
         1000.0 / (statPeriodMs_ / statFrames_), loco_.headWorld().y, loco_.headWorld().x, loco_.headWorld().z, glm::length(loco_.velocity()), game_.zone());
    statsStart_ = now;
    statFrames_ = 0;
    statCpuMs_ = statPeriodMs_ = 0;
}

void App::shutdown() {
    if (loader_.joinable()) loader_.join();
    audio_.shutdown();
    if (vk_.device) vkDeviceWaitIdle(vk_.device);
    renderer_.shutdown();
    xr_.shutdown();
    vk_.destroy();
}
