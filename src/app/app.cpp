#include "app.h"

#include "common/log.h"
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <string>

#include "avatar/avatar_asset.h"
#include "level.h"
#include "scene.h"
#include "world/world_decor.h"
#include "map_build.h"

// The spawn hub (boards, mirror, name computer, cosmetics, game modes) and the scattered mine props are built and
// tested, but switched off while the map is the focus. Set to true to bring them back.
constexpr bool kEnableHub = false;

bool App::init(const PlatformInfo& platform) {
    if (!xr_.init(platform, &vk_)) return false;
    if (!renderer_.init(&vk_, xr_.colorFormat(), xr_.extent(), xr_.images())) {
        LOGE("Renderer init failed");
        return false;
    }
    {   // the cave map; if anything about it fails, fall back to the gray-box level
        std::string err;
        auto t0 = std::chrono::steady_clock::now();
        GltfStaticModel map;
        if (loadMapModel(map, &err) && renderer_.initLevel(map)) {
            buildMapCollision(map, world_);
            mapBounds(map, mapLo_, mapHi_);
            if (findMapSpawn(world_, spawn_)) {
                mapOn_ = true;
                LOGI("Map ready in %.0f ms: %zu triangles, spawn (%.1f, %.1f, %.1f)", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(),
                     map.indices.size() / 3, spawn_.x, spawn_.y, spawn_.z);
            } else {
                LOGW("Map has no spawn point; using the gray-box level");
            }
        } else {
            LOGW("Map unavailable (%s); using the gray-box level", err.c_str());
        }
        if (!mapOn_) {
            world_ = CollisionWorld();
            buildLevelCollision(world_);
        }
    }
    {   // the player model is optional: if anything about it fails the game still runs with hand markers
        std::string err;
        auto t0 = std::chrono::steady_clock::now();
        if (loadGorillaModel(avatarModel_, &err) && avatar_.init(&avatarModel_) && renderer_.initAvatar(avatarModel_)) {
            avatarOn_ = true;
            LOGI("Gorilla avatar ready in %.0f ms", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        } else {
            LOGW("Gorilla avatar unavailable (%s); using hand markers", err.c_str());
        }
    }
    {   // spawn hub, mirror, cosmetics and cave props (need the map, the level pipeline and the avatar pipeline)
        savePath_ = std::string(platform.dataPath ? platform.dataPath : ".") + "/primal_soul.sav";
        {
            SaveFile sf;
            if (!loadSaveFile(savePath_, sf)) LOGI("No save file yet (%s)", savePath_.c_str());
            game_.init(mapLayout(), spawn_, sf);
        }
        profilePath_ = std::string(platform.dataPath ? platform.dataPath : ".") + "/oodie_profile.txt";
        Profile prof;
        loadProfile(profilePath_, prof);
        hub_.setProfile(prof);
        if (mapOn_) {
            DecorMesh decor;
            if (kEnableHub) buildWorldDecor(world_, spawn_, mapLo_, mapHi_, hub_, decor);
            else {  // the ruins' and the Deep's scenery (and a degenerate triangle in case there were none)
                game_.buildStatic(decor);
                decor.vertices.insert(decor.vertices.end(), 3, StaticVertex{glm::vec3(0.0f), glm::vec3(0, 1, 0), glm::vec2(0.0f)});
                decor.solid.insert(decor.solid.end(), {(uint32_t)decor.vertices.size() - 3, (uint32_t)decor.vertices.size() - 2, (uint32_t)decor.vertices.size() - 1});
            }
            if (renderer_.initDecor(decorPaletteImage(), decor, kDecorDynVertices, kDecorDynIndices)) {
                decorOn_ = true;
                DecorMesh beam;
                buildShaftBeam(beam, mapLayout().shaftCenter.y);
                if (!renderer_.initBeam(beam, mapLayout().shaftCenter.y, mapLayout().shaftTop - 1.0f)) LOGW("Light shaft unavailable");
                LOGI("Decor ready: %zu vertices, %zu triangles (%d lanterns, %d arches, %d crate piles, %d signs)", decor.vertices.size(),
                     (decor.solid.size() + decor.glow.size()) / 3, g_scatterStats.lanterns, g_scatterStats.arches, g_scatterStats.crates, g_scatterStats.signs);
            } else {
                LOGW("Decor unavailable");
            }
        }
    }
    audioOn_ = audio_.init();
    defaultRest_ = loco_.params().restHeight;
    statsStart_ = std::chrono::steady_clock::now();
    LOGI("Initialised. Waiting for the session to become ready...");
    return true;
}

void App::tick() {
    xr_.pollEvents();
    audio_.setPaused(!xr_.sessionRunning());
    if (!xr_.sessionRunning()) return;

    auto t0 = std::chrono::steady_clock::now();
    XrFrame frame;
    if (!xr_.beginFrame(frame)) return;  // blocks in xrWaitFrame: this is the vsync
    auto t1 = std::chrono::steady_clock::now();

    bool submitted = false;
    if (frame.shouldRender) {
        // ---- locomotion: tracked (stage-space) poses in, rig offset + pinned hand positions out ----
        auto now = std::chrono::steady_clock::now();
        float dt = lastFrameTime_.time_since_epoch().count() == 0
                       ? 1.0f / 90.0f
                       : std::chrono::duration<float>(now - lastFrameTime_).count();
        lastFrameTime_ = now;
        dt = std::clamp(dt, 1.0f / 240.0f, 1.0f / 30.0f);  // never let a hitch launch the player
        // An untracked hand counts as released: tuck it near the chest so it cannot leave a phantom grip on a surface.
        glm::vec3 handLocal[2];
        for (int h = 0; h < 2; ++h)
            handLocal[h] = frame.hands[h].active ? frame.hands[h].pos : frame.head + glm::vec3(h == 0 ? -0.2f : 0.2f, -0.2f, -0.3f);
        if (!locoReady_) {
            loco_.reset(frame.head, handLocal, mapOn_ ? spawn_ : glm::vec3(0));
            locoReady_ = true;
        }
        // In the stone arena (dodging, battles) the hands are free and the thumbstick walks: pinned hands on the floor made the
        // pointers and the dodging impossible. Everywhere else the arm locomotion is untouched.
        const bool freeMode = mapOn_ && game_.freeMode();
        loco_.setFreeHands(freeMode);
        loco_.update(dt, frame.head, handLocal);
        if (freeMode) {
            glm::vec2 st(0.0f);
            for (int h = 0; h < 2; ++h)
                if (frame.hands[h].active && glm::length(frame.hands[h].stick) > glm::length(st)) st = frame.hands[h].stick;
            if (glm::length(st) > 0.15f) {
                glm::vec3 f = -glm::vec3(glm::inverse(frame.eyes[0].view)[2]);
                f.y = 0;
                f = glm::length(f) > 1e-3f ? glm::normalize(f) : glm::vec3(0, 0, -1);
                const glm::vec3 r(-f.z, 0, f.x);
                loco_.walk((f * st.y + r * st.x) * (2.4f * dt), dt);
            }
        }
        lastRig_ = loco_.rig();

        // ---- the game (title menu, Snappy's story, the ruins and the Deep, battles): events from it drive sound, music, haptics and teleports ----
        if (mapOn_) {
            // A (right) or X (left) skips dialogue; the triggers click the laser pointers; Y pauses
            const float a = std::max(frame.hands[0].active ? frame.hands[0].primary : 0.0f, frame.hands[1].active ? frame.hands[1].primary : 0.0f);
            Game::Input gi;
            gi.dt = dt;
            gi.skip = a > 0.8f && !prevPress_;
            prevPress_ = a > 0.8f;
            gi.pauseDown = frame.hands[0].active && frame.hands[0].secondary > 0.8f;
            gi.head = loco_.headWorld();
            gi.headFwd = -glm::vec3(glm::inverse(frame.eyes[0].view)[2]);
            for (int h = 0; h < 2; ++h) {
                gi.hands[h].active = frame.hands[h].active;
                gi.hands[h].pos = loco_.handWorld(h);
                gi.hands[h].rot = frame.hands[h].rot;
                gi.hands[h].trigger = frame.hands[h].trigger;
            }
            game_.update(gi);
            audio_.setMusicVolume(game_.saveFile().settings.music);
            audio_.setSfxVolume(game_.saveFile().settings.sfx);
            for (const StoryEvent& ev : game_.takeEvents()) {
                switch (ev.type) {
                case StoryEvent::Blip:
                    storyClock_ = std::fmod(storyClock_ + 0.381966f, 1.0f);  // a little pitch variety so it does not drone
                    audio_.playSound(ev.id, 0.9f, ev.amount > 0 ? ev.amount : 0.94f + 0.12f * storyClock_);
                    break;
                case StoryEvent::Thump: audio_.playSound(SND_THUMP, 1.0f); break;
                case StoryEvent::Sfx: audio_.playSound(ev.id, ev.pos.x > 0 ? ev.pos.x : 1.0f, ev.amount > 0 ? ev.amount : 1.0f); break;
                case StoryEvent::Music: audio_.playMusic(ev.id, 2.5f); break;
                case StoryEvent::Hit: audio_.playSound(SND_THUMP, 0.7f * ev.amount + 0.3f, 1.6f); break;
                case StoryEvent::Haptic:
                    if (ev.id != 1) xr_.vibrate(HAND_LEFT, ev.amount, 0.25f);
                    if (ev.id != 0) xr_.vibrate(HAND_RIGHT, ev.amount, 0.25f);
                    break;
                case StoryEvent::Teleport:
                    // Flat rooms need a head height the hands can reach the floor from (the arm locomotion moves you by
                    // pushing on surfaces: standing upright leaves you floating with nothing to push on), but not so low
                    // that the floor feels like it is up to your chin. Snap onto the real floor under the target point.
                    // amount < 0: the caves, where the normal crawl height applies.
                    loco_.params().restHeight = ev.amount < 0 ? defaultRest_ : 0.75f;
                    const bool drop = ev.amount < -1.5f;  // keep the height: gravity brings you down
                    glm::vec3 origin = ev.pos;
                    {
                        CastHit fh;
                        if (!drop && world_.sphereCast(ev.pos + glm::vec3(0, 0.8f, 0), 0.05f, {0, -1, 0}, 3.0f, fh)) origin.y = fh.point.y;
                    }
                    loco_.reset(frame.head, handLocal, origin);
                    lastRig_ = loco_.rig();
                    break;
                }
            }
            if (game_.takeSaveRequest() && !writeSaveFile(savePath_, game_.saveFile())) LOGW("Could not write save file %s", savePath_.c_str());
            std::vector<glm::vec3> cp;
            std::vector<uint32_t> ci;
            if (game_.takeCollision(cp, ci)) world_.setExtraMesh(cp, ci);
        }

        // Haptic tap when a hand lands on a surface.
        for (int h = 0; h < 2; ++h) {
            bool touch = loco_.handTouching(h);
            if (touch && !prevTouch_[h]) xr_.vibrate((Hand)h, 0.4f, 0.04f);
            prevTouch_[h] = touch;
        }

        // Which way the head faces (horizontal part is used to turn the body), taken before the world shift.
        glm::vec3 headForward = -glm::vec3(glm::inverse(frame.eyes[0].view)[2]);

        // Render in world space: shift the cameras by the rig, and draw hands where they are pinned.
        glm::mat4 toWorld = glm::translate(glm::mat4(1.0f), -loco_.rig());
        for (int e = 0; e < 2; ++e) frame.eyes[e].view = frame.eyes[e].view * toWorld;
        for (int h = 0; h < 2; ++h)
            if (frame.hands[h].active) frame.hands[h].pos = loco_.handWorld(h);

        if (decorOn_ && kEnableHub) {
            glm::vec3 handsW[2] = {loco_.handWorld(0), loco_.handWorld(1)};
            bool act[2] = {frame.hands[0].active, frame.hands[1].active};
            int buzz = hub_.update(dt, handsW, act);
            for (int h = 0; h < 2; ++h)
                if (buzz & (1 << h)) xr_.vibrate((Hand)h, 0.6f, 0.05f);
            DecorMesh dyn;
            if (hub_.takeDynamicMesh(dyn)) renderer_.updateDynamicDecor(dyn);
            if (hub_.takeSaveRequest() && !saveProfile(profilePath_, hub_.profile())) LOGW("Could not save profile to %s", profilePath_.c_str());
        }

        if (decorOn_ && mapOn_ && !kEnableHub) {  // menus, dialogue, battles and the moving parts of the rooms: one dynamic mesh
            DecorMesh dyn;
            const float t = (float)lastFrameTime_.time_since_epoch().count() * 1e-9f;
            const bool any = game_.buildDynamic(dyn, loco_.headWorld(), t);
            if (any || dynShown_) {
                renderer_.updateDynamicDecor(dyn);
                dynShown_ = any;
            }
        }

        AvatarDraw avatarDraw;
        if (avatarOn_) {
            glm::vec3 handsW[2] = {loco_.handWorld(0), loco_.handWorld(1)};
            glm::quat handsRot[2] = {frame.hands[0].rot, frame.hands[1].rot};
            avatar_.pose(loco_.headWorld(), headForward, handsW, avatarDraw, nullptr, handsRot);
        }
        uint32_t idx;
        if (xr_.acquireImage(idx)) {
            SceneFrame scene;
            buildScene(scene, frame, !avatarOn_, mapOn_);
            if (mapOn_) game_.applyLighting(scene.eyePos[0], (float)lastFrameTime_.time_since_epoch().count() * 1e-9f, scene);
            scene.avatar = avatarDraw;
            scene.objectVisible = mapOn_ && game_.story().snappyVisible();
            if (scene.objectVisible) scene.objectModel = game_.story().snappyMatrix();
            if (decorOn_ && kEnableHub && avatarOn_) {
                scene.mirror = hub_.mirror();
                glm::vec3 top;
                float yaw;
                hatFrame(loco_.headWorld(), headForward, top, yaw);
                hub_.buildHats(top, yaw, scene.hats);
            }
            if (decorOn_ && mapOn_ && avatarOn_ && !kEnableHub) {   // the lobby's mirror shows you (and the cosmetic you wear)
                const MirrorSetup mir = game_.lobbyMirror(loco_.headWorld());
                if (mir.enabled) {
                    scene.mirror = mir;
                    Profile p = hub_.profile();
                    p.cosmetic = game_.saveFile().settings.cosmetic;
                    hub_.setProfile(p);
                    glm::vec3 top;
                    float yaw;
                    hatFrame(loco_.headWorld(), headForward, top, yaw);
                    hub_.buildHats(top, yaw, scene.hats);
                }
            }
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
    LOGI("%.1f fps | app CPU %.2f ms/frame | display %.1f Hz | head y=%.2f pos=(%.1f, %.1f) speed=%.1f touch=%d%d hands y=%.2f/%.2f",
         statFrames_ / secs, statCpuMs_ / statFrames_, 1000.0 / (statPeriodMs_ / statFrames_), loco_.headWorld().y,
         loco_.headWorld().x, loco_.headWorld().z, glm::length(loco_.velocity()), (int)loco_.handTouching(0), (int)loco_.handTouching(1),
         loco_.handWorld(0).y, loco_.handWorld(1).y);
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
