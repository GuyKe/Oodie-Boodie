#include "app.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <string>

#include <glm/gtc/matrix_transform.hpp>

#include "avatar/avatar_asset.h"
#include "common/log.h"
#include "level.h"
#include "scene.h"

constexpr uint32_t kDynVertices = 90000, kDynIndices = 270000;

bool App::init(const PlatformInfo& platform) {
    if (!xr_.init(platform, &vk_)) return false;
    if (!renderer_.init(&vk_, xr_.colorFormat(), xr_.extent(), xr_.images())) {
        LOGE("Renderer init failed");
        return false;
    }
    if (!renderer_.initLevel(dummyLevelModel())) LOGW("Level pipeline unavailable");
    {   // the player model is optional: if anything about it fails the game still runs with hand markers
        std::string err;
        if (loadGorillaModel(avatarModel_, &err) && avatar_.init(&avatarModel_) && renderer_.initAvatar(avatarModel_)) avatarOn_ = true;
        else LOGW("Ape avatar unavailable (%s); using hand markers", err.c_str());
    }
    savePath_ = std::string(platform.dataPath ? platform.dataPath : ".") + "/hollow_ape.sav";
    Progress prog;
    if (!loadProgress(savePath_, prog)) LOGI("No save file yet (%s)", savePath_.c_str());
    game_.init(prog, (int)(std::time(nullptr) / 86400), (uint32_t)std::time(nullptr));
    game_.setWorld(&world_);
    {
        std::vector<DecorMesh> zones;
        game_.buildStatic(zones);
        size_t tris = 0;
        for (const DecorMesh& z : zones) tris += (z.solid.size() + z.glow.size()) / 3;
        if (renderer_.initDecor(decorPaletteImage(), zones, kDynVertices, kDynIndices)) {
            decorOn_ = true;
            LOGI("Decor ready: %zu zones, %zu triangles", zones.size(), tris);
        } else {
            LOGW("Decor unavailable");
        }
    }
    {
        std::vector<glm::vec3> p;
        std::vector<uint32_t> i;
        if (game_.takeStaticCollision(p, i)) world_.setMesh(p, i);
        if (game_.takeExtraCollision(p, i)) world_.setExtraMesh(p, i);
    }
    audioOn_ = audio_.init();
    defaultRest_ = loco_.params().restHeight;
    statsStart_ = std::chrono::steady_clock::now();
    LOGI("Initialised. Waiting for the session to become ready...");
    return true;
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
            loco_.params().restHeight = ev.amount < 0 ? defaultRest_ : 0.75f;
            glm::vec3 origin = ev.pos;
            CastHit fh;
            if (ev.amount > 0 && world_.sphereCast(ev.pos + glm::vec3(0, 0.8f, 0), 0.05f, {0, -1, 0}, 3.0f, fh)) origin.y = fh.point.y;
            loco_.reset(frame.head, handLocal, origin);
            break;
        }
        }
    }
}

void App::tick() {
    xr_.pollEvents();
    audio_.setPaused(!xr_.sessionRunning());
    if (!xr_.sessionRunning()) return;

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
        // An untracked hand counts as released: tuck it near the chest so it cannot leave a phantom grip on a surface.
        glm::vec3 handLocal[2];
        for (int h = 0; h < 2; ++h)
            handLocal[h] = frame.hands[h].active ? frame.hands[h].pos : frame.head + glm::vec3(h == 0 ? -0.2f : 0.2f, -0.2f, -0.3f);
        if (!locoReady_) {
            loco_.params().restHeight = 0.75f;
            loco_.reset(frame.head, handLocal, HubMap::spawn());
            locoReady_ = true;
        }
        loco_.update(dt, frame.head, handLocal);

        // ---- the game ----
        Game::Input gi;
        gi.dt = dt;
        gi.head = loco_.headWorld();
        gi.headFwd = -glm::vec3(glm::inverse(frame.eyes[0].view)[2]);
        for (int h = 0; h < 2; ++h) {
            gi.hands[h].active = frame.hands[h].active;
            gi.hands[h].pos = loco_.handWorld(h);
            gi.hands[h].rot = frame.hands[h].rot;
            gi.hands[h].trigger = frame.hands[h].trigger;
            gi.hands[h].squeeze = frame.hands[h].squeeze;
        }
        gi.pauseDown = frame.hands[0].active && frame.hands[0].secondary > 0.8f;
        game_.update(gi);
        handleEvents(frame, handLocal);
        audio_.setMusicVolume(game_.progress().settings.music);
        audio_.setSfxVolume(game_.progress().settings.sfx);
        if (game_.takeSaveRequest() && !saveProgress(savePath_, game_.progress())) LOGW("Could not write save file %s", savePath_.c_str());
        {
            std::vector<glm::vec3> p;
            std::vector<uint32_t> i;
            if (game_.takeStaticCollision(p, i)) world_.setMesh(p, i);
            if (game_.takeExtraCollision(p, i)) world_.setExtraMesh(p, i);
        }

        // Haptic tap when a hand lands on a surface.
        for (int h = 0; h < 2; ++h) {
            bool touch = loco_.handTouching(h);
            if (touch && !prevTouch_[h]) xr_.vibrate((Hand)h, 0.4f, 0.04f);
            prevTouch_[h] = touch;
        }

        const glm::vec3 headForward = -glm::vec3(glm::inverse(frame.eyes[0].view)[2]);
        // Render in world space: shift the cameras by the rig (plus a little shake), and draw hands where they are pinned.
        glm::vec3 shake(0.0f);
        if (game_.shake() > 0.01f) {
            const float k = game_.shake() * 0.025f;
            shake = glm::vec3(std::sin((float)clock_ * 71.0f), std::sin((float)clock_ * 53.0f + 1.0f), std::sin((float)clock_ * 61.0f + 2.0f)) * k;
        }
        glm::mat4 toWorld = glm::translate(glm::mat4(1.0f), -loco_.rig() + shake);
        for (int e = 0; e < 2; ++e) frame.eyes[e].view = frame.eyes[e].view * toWorld;
        for (int h = 0; h < 2; ++h)
            if (frame.hands[h].active) frame.hands[h].pos = loco_.handWorld(h);

        const float t = (float)clock_;
        if (decorOn_) {
            DecorMesh dyn;
            const bool any = game_.buildDynamic(dyn, loco_.headWorld(), t);
            if (any || dynShown_) {
                renderer_.updateDynamicDecor(dyn);
                dynShown_ = any;
            }
        }
        AvatarDraw avatarDraw;
        if (avatarOn_ && game_.playerVisible()) {
            glm::vec3 handsW[2] = {loco_.handWorld(0), loco_.handWorld(1)};
            glm::quat handsRot[2] = {frame.hands[0].rot, frame.hands[1].rot};
            avatar_.pose(loco_.headWorld(), headForward, handsW, avatarDraw, nullptr, handsRot);
            avatarDraw.fur = game_.avatarFur();
        }
        uint32_t idx;
        if (xr_.acquireImage(idx)) {
            SceneFrame scene;
            buildScene(scene, frame, !avatarOn_, decorOn_);
            if (decorOn_) game_.applyLighting(scene.eyePos[0], t, scene);
            scene.avatar = avatarDraw;
            if (decorOn_ && avatarOn_ && game_.playerVisible()) scene.mirror = game_.mirror(loco_.headWorld());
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
    audio_.shutdown();
    if (vk_.device) vkDeviceWaitIdle(vk_.device);
    renderer_.shutdown();
    xr_.shutdown();
    vk_.destroy();
}
