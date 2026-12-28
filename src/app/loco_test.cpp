#include "loco_test.h"

#include <cmath>
#include <cstdio>

#include "common/log.h"
#include "level.h"
#include "locomotion/arm_locomotion.h"

namespace {
int g_fail = 0;
void check(bool ok, const char* what, double a = 0, double b = 0) {
    std::printf("  [%s] %s", ok ? "PASS" : "FAIL", what);
    if (!ok || a != 0 || b != 0) std::printf("   (%.3f, %.3f)", a, b);
    std::printf("\n");
    if (!ok) ++g_fail;
}
const float kDt = 1.0f / 90.0f;
}  // namespace

int runLocoTest() {
    CollisionWorld world;
    buildLevelCollision(world);
    const glm::vec3 head(0, 1.7f, 0);  // standing, tracked head height above the real floor
    const float rest = LocoParams{}.restHeight;       // head height above the virtual ground at rest
    const float floorY = head.y - rest;               // tracked hand height (local) that lands exactly on the ground

    // ---------- A: settle ----------
    std::printf("A. Free-fall settle and rest\n");
    {
        ArmLocomotion loco(&world);
        glm::vec3 hands[2] = {{-0.25f, 1.6f, -0.3f}, {0.25f, 1.6f, -0.3f}};
        loco.reset(head, hands);
        glm::vec3 r0 = loco.rig();
        // the player steps onto a 1 m stool: tracked head rises, so the body is airborne and must fall
        const glm::vec3 high(0, 2.7f, 0);
        hands[0].y = hands[1].y = 2.8f;  // hands up and out of the way (they would prop the player up if they reached the floor)
        loco.update(kDt, high, hands);
        check(loco.headWorld().y > 1.0f, "starts airborne", loco.headWorld().y);
        for (int i = 0; i < 270; ++i) loco.update(kDt, high, hands);
        check(std::abs(loco.headWorld().y - rest) < 0.01f, "falls and rests at rest height above ground", loco.headWorld().y);
        check(!loco.handTouching(0) && !loco.handTouching(1), "hands never touched; body alone stopped the fall");
        check(glm::length(loco.velocity()) < 0.2f, "settled, no drift", glm::length(loco.velocity()));
        check(glm::length(glm::vec2(loco.rig().x - r0.x, loco.rig().z - r0.z)) < 0.01f, "no sideways creep");
    }

    // ---------- B: push off the floor, release, fly, land ----------
    std::printf("B. Pull hands along the floor -> body moves opposite, release -> launch\n");
    {
        ArmLocomotion loco(&world);
        glm::vec3 hands[2];
        auto setHands = [&](float y, float z) {
            hands[0] = {-0.25f, y, z};
            hands[1] = {0.25f, y, z};
        };
        setHands(1.6f, -0.5f);
        loco.reset(head, hands);
        for (int i = 0; i < 90; ++i) loco.update(kDt, head, hands);  // settle
        float z0 = loco.rig().z;
        float minHeadDist = 1e9f;
        auto track = [&] { minHeadDist = std::min(minHeadDist, world.distance(loco.headWorld()) - 0.15f); };

        // reach down until the hands are on the floor
        for (int i = 0; i < 18; ++i) { setHands(1.6f + (floorY - 1.6f) * (i + 1) / 18.0f, -0.5f); loco.update(kDt, head, hands); track(); }
        check(loco.handTouching(0) && loco.handTouching(1), "both hands touch the floor");

        // pull toward the body: 0.7 m in 0.3 s
        for (int i = 0; i < 27; ++i) { setHands(floorY, -0.5f + 0.7f * (i + 1) / 27.0f); loco.update(kDt, head, hands); track(); }
        float pulled = loco.rig().z - z0;
        check(pulled < -0.25f, "player moved FORWARD (-z) while hands pulled back", pulled);
        check(std::abs(loco.rig().x) < 0.1f, "no sideways drift", loco.rig().x);
        float speedAtRelease = glm::length(loco.velocity());
        check(speedAtRelease > 1.0f, "launch velocity stored while pushing", speedAtRelease);

        // release: lift hands up and away
        glm::vec3 vAfter(0);
        for (int i = 0; i < 12; ++i) { setHands(floorY + 0.5f * (i + 1) / 12.0f, 0.2f); loco.update(kDt, head, hands); track(); if (i == 1) vAfter = loco.velocity(); }
        check(!loco.handTouching(0) && !loco.handTouching(1), "hands released");
        check(vAfter.z < -0.8f, "keeps forward velocity after release (fling)", vAfter.z);
        check(glm::length(vAfter) <= 6.5f + 1e-3f, "launch speed capped at maxJumpSpeed", glm::length(vAfter));

        for (int i = 0; i < 360; ++i) { loco.update(kDt, head, hands); track(); }
        check(loco.rig().z < z0 - 0.5f, "net travel forward after landing", loco.rig().z - z0);
        check(std::abs(loco.headWorld().y - rest) < 0.05f, "landed back on the ground", loco.headWorld().y);
        check(glm::length(loco.velocity()) < 0.3f, "came to rest (body friction)", glm::length(loco.velocity()));
        check(minHeadDist > -0.01f, "head never penetrated geometry", minHeadDist);
        check(std::isfinite(loco.rig().x + loco.rig().y + loco.rig().z), "no NaN/Inf");
    }

    // ---------- C: wall ----------
    std::printf("C. Run into a box: head must not go through it\n");
    {
        ArmLocomotion loco(&world);
        glm::vec3 hands[2];
        auto setHands = [&](float y, float z) { hands[0] = {-0.25f, y, z}; hands[1] = {0.25f, y, z}; };
        setHands(1.6f, -0.5f);
        loco.reset(head, hands);
        for (int i = 0; i < 90; ++i) loco.update(kDt, head, hands);
        float minDist = 1e9f;
        // five strong strokes toward the 1 m cube at z = -3
        for (int stroke = 0; stroke < 5; ++stroke) {
            for (int i = 0; i < 12; ++i) { setHands(1.6f + (floorY - 1.6f) * (i + 1) / 12.0f, -0.5f); loco.update(kDt, head, hands); }
            for (int i = 0; i < 18; ++i) { setHands(floorY, -0.5f + 0.9f * (i + 1) / 18.0f); loco.update(kDt, head, hands); minDist = std::min(minDist, world.distance(loco.headWorld()) - 0.15f); }
            for (int i = 0; i < 10; ++i) { setHands(floorY + 0.5f * (i + 1) / 10.0f, 0.4f); loco.update(kDt, head, hands); minDist = std::min(minDist, world.distance(loco.headWorld()) - 0.15f); }
        }
        for (int i = 0; i < 400; ++i) { loco.update(kDt, head, hands); minDist = std::min(minDist, world.distance(loco.headWorld()) - 0.15f); }
        check(minDist > -0.01f, "head stayed out of geometry across strokes", minDist);
        check(loco.rig().z < -0.5f, "made forward progress", loco.rig().z);
        check(std::isfinite(loco.rig().z), "no NaN/Inf");
    }

    // ---------- D: crouch ----------
    std::printf("D. Crouch / head bob: body must be pushed out of the ground, never fall through\n");
    {
        ArmLocomotion loco(&world);
        glm::vec3 hands[2] = {{-0.25f, 1.5f, -0.3f}, {0.25f, 1.5f, -0.3f}};  // tucked at the chest, clear of the floor
        loco.reset(head, hands);
        float worstBody = 1e9f, lowestHead = 1e9f;
        for (int i = 0; i < 180; ++i) {
            // head bobs +-0.1 m and does a deep 0.4 m crouch halfway through
            float crouch = (i > 60 && i < 120) ? 0.4f : 0.0f;
            glm::vec3 h(0, 1.7f - crouch + 0.1f * std::sin(i * 0.2f), 0);
            hands[0].y = hands[1].y = h.y - 0.2f;  // hands follow the head, as they would when tucked
            loco.update(kDt, h, hands);
            glm::vec3 body = loco.headWorld() - glm::vec3(0, LocoParams{}.bodyOffset(), 0);
            worstBody = std::min(worstBody, world.distance(body) - 0.15f);
            lowestHead = std::min(lowestHead, loco.headWorld().y);
        }
        check(worstBody > -0.01f, "body sphere never ended up inside the floor", worstBody);
        check(lowestHead > rest - 0.05f, "head never dropped below the body's resting height", lowestHead);
    }

    // ---------- E: the thin mesh floor of the maps ----------
    std::printf("E. Map floor (triangles): pushing or ducking hard must not put the body under it\n");
    for (const float height : {0.35f, 0.5f, 0.75f}) {
        CollisionWorld flat;
        flat.setMesh({{-20, 0, 20}, {20, 0, 20}, {20, 0, -20}, {-20, 0, -20}}, {0, 1, 2, 0, 2, 3});
        LocoParams lp;
        lp.restHeight = height;
        auto run = [&](const char* what, float duck, bool push) {
            ArmLocomotion loco(&flat, lp);
            glm::vec3 h(0, 1.7f, 0), hands[2] = {{-0.3f, 1.4f, -0.3f}, {0.3f, 1.4f, -0.3f}};
            loco.reset(h, hands);
            auto set = [&](float y) { hands[0].y = hands[1].y = y; };
            for (int i = 0; i < 90; ++i) loco.update(kDt, h, hands);
            const float floorLocal = 1.7f - height;   // where the floor is in the player's own room
            if (push) {   // hands on the floor, then pulled up: that drives the body down
                for (int i = 1; i <= 30; ++i) { set(1.4f + (floorLocal - 0.1f - 1.4f) * i / 30.0f); loco.update(kDt, h, hands); }
                for (int i = 1; i <= 30; ++i) { set(floorLocal - 0.1f + 0.8f * i / 30.0f); loco.update(kDt, h, hands); }
            }
            for (int i = 1; i <= 20; ++i) { h.y = 1.7f - duck * i / 20.0f; set(h.y - 0.3f); loco.update(kDt, h, hands); }
            for (int i = 0; i < 90; ++i) loco.update(kDt, h, hands);
            const float down = loco.headWorld().y;
            h.y = 1.7f;
            set(1.4f);
            for (int i = 0; i < 180; ++i) loco.update(kDt, h, hands);
            const bool ok = down > height - 0.05f && std::fabs(loco.headWorld().y - height) < 0.08f;
            check(ok, what, ok ? loco.headWorld().y : down);
        };
        {   // moved to a new place (round start) with the arms hanging: the floor there is above the real hands
            ArmLocomotion loco(&flat, lp);
            const glm::vec3 h(0, 1.7f, 0);
            glm::vec3 hands[2] = {{-0.3f, 0.8f, -0.1f}, {0.3f, 0.8f, -0.1f}};
            loco.reset(h, hands);
            for (int i = 0; i < 90; ++i) loco.update(kDt, h, hands);
            hands[0].y = hands[1].y = 1.5f;   // lift them
            for (int i = 0; i < 90; ++i) loco.update(kDt, h, hands);
            const float y = std::min(loco.handWorld(0).y, loco.handWorld(1).y);
            check(y > 0.03f && std::fabs(loco.headWorld().y - height) < 0.08f, "hands that start under the floor come back up", y);
        }
        run("ducking deep and standing up again", 0.9f, false);
        run("hands pinned to the floor and pulled up", 0.0f, true);
        run("both at once", 0.6f, true);
    }

    std::printf("\n%s (%d failure%s)\n", g_fail ? "FAILED" : "ALL PASSED", g_fail, g_fail == 1 ? "" : "s");
    return g_fail ? 1 : 0;
}
