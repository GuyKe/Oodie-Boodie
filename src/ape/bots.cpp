#include "ape/bots.h"

using glm::vec3;

float BotApe::walk(const NavGraph& g, const CollisionWorld* w, const vec3& target, float maxSpeed, float dt, float groundY) {
    const vec3 before = nav.pos;
    nav.step(g, w, target, maxSpeed, dt);
    if (w) {   // follow the floor (stairs, ramps)
        CastHit fh;
        if (w->sphereCast(nav.pos + vec3(0, 0.9f, 0), 0.05f, {0, -1, 0}, 1.6f, fh)) nav.pos.y = glm::mix(nav.pos.y, fh.point.y, 0.5f);
    }
    const vec3 d = nav.pos - before;
    const float moved = std::hypot(d.x, d.z);
    (void)groundY;
    const float sp = dt > 0 ? moved / dt : 0;
    if (moved > 1e-4f) fig.yaw = std::atan2(d.x, d.z);
    fig.pos = nav.pos + vec3(0, 0.62f * fig.scale, 0);
    speed = glm::mix(speed, sp, 0.3f);
    apeGait(fig, nav.pos.y, speed, phase, dt);
    return sp;
}

int buildGridNav(NavGraph& g, const CollisionWorld& w, const vec3& lo, const vec3& hi, float step, float y, int tag) {
    int n = 0;
    for (float x = lo.x; x <= hi.x + 1e-3f; x += step)
        for (float z = lo.z; z <= hi.z + 1e-3f; z += step) {
            const vec3 p(x, y, z), body = p + vec3(0, 0.8f, 0);
            vec3 push;
            if (w.depenetrate(body, 0.42f, push) || w.depenetrate(p + vec3(0, 0.5f, 0), 0.3f, push)) continue;
            CastHit h;
            if (!w.sphereCast(p + vec3(0, 0.5f, 0), 0.05f, {0, -1, 0}, 0.8f, h)) continue;   // nothing to stand on
            g.add(vec3(x, h.point.y, z), tag);
            ++n;
        }
    return n;
}

ApeLook botLook(int i) {
    static const int fur[8] = {DC_FUR_GREY, DC_FUR_BLACK, DC_FUR_GOLD, DC_FUR_WHITE, DC_FUR_RED, DC_FUR_BLUE, DC_FUR_GREEN, DC_FUR_BROWN};
    static const int wrap[8] = {DC_CYAN, -1, DC_RED, DC_YELLOW, -1, DC_PINK, DC_WHITE, DC_ORANGE};
    ApeLook l;
    l.fur = fur[i & 7];
    l.wrap = wrap[i & 7];
    return l;
}

bool canSee(const CollisionWorld* w, const vec3& a, const vec3& b) {
    if (!w) return true;
    const vec3 d = b - a;
    const float L = glm::length(d);
    if (L < 1e-3f) return true;
    CastHit h;
    return !w->sphereCast(a, 0.0f, d / L, L, h);
}

void drawSpark(DecorBuilder& b, const vec3& p, float size, int color) { b.box(p, vec3(size), 0, color, true); }
