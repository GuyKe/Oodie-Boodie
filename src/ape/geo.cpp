#include "ape/geo.h"

#include <glm/gtc/matrix_transform.hpp>

using glm::vec3;

void Geo::collider(const vec3& c, const vec3& h, float yaw) {
    const float kPiece = 8.0f;
    const int nx = std::max(1, (int)std::ceil(h.x * 2 / kPiece)), ny = std::max(1, (int)std::ceil(h.y * 2 / kPiece)), nz = std::max(1, (int)std::ceil(h.z * 2 / kPiece));
    const glm::mat4 R = glm::rotate(glm::mat4(1.0f), yaw, vec3(0, 1, 0));
    for (int i = 0; i < nx; ++i)
        for (int j = 0; j < ny; ++j)
            for (int k = 0; k < nz; ++k) {
                const vec3 half(h.x / nx, h.y / ny, h.z / nz);
                const vec3 off(-h.x + half.x * (2 * i + 1), -h.y + half.y * (2 * j + 1), -h.z + half.z * (2 * k + 1));
                // pieces overlap a hair so that nothing leaks between them
                b.colliderBox(c + vec3(R * glm::vec4(off, 0.0f)), half + vec3(0.003f), yaw);
            }
}

void Geo::solid(const vec3& c, const vec3& h, int color, float yaw, bool glow) {
    b.box(c, h, yaw, color, glow, false);
    collider(c, h, yaw);
}

void Geo::floorSlab(float x0, float z0, float x1, float z1, float y, int color, float thick) {
    solid({(x0 + x1) * 0.5f, y - thick * 0.5f, (z0 + z1) * 0.5f}, {(x1 - x0) * 0.5f, thick * 0.5f, (z1 - z0) * 0.5f}, color);
}

void Geo::ceilingSlab(float x0, float z0, float x1, float z1, float y, int color, float thick) {
    solid({(x0 + x1) * 0.5f, y + thick * 0.5f, (z0 + z1) * 0.5f}, {(x1 - x0) * 0.5f, thick * 0.5f, (z1 - z0) * 0.5f}, color);
}

void Geo::wall(const vec3& a, const vec3& e, float h, float thick, int color, const std::vector<Gap>& gaps, int trim) {
    const vec3 d3 = e - a;
    const float L = std::hypot(d3.x, d3.z);
    if (L < 1e-3f) return;
    const vec3 d(d3.x / L, 0, d3.z / L);
    const float yaw = std::atan2(-d.z, d.x);
    auto seg = [&](float t0, float t1, float y0, float y1) {
        if (t1 - t0 < 1e-4f || y1 - y0 < 1e-3f) return;
        const vec3 c = a + d * (L * (t0 + t1) * 0.5f) + vec3(0, (y0 + y1) * 0.5f, 0);
        solid(c, {L * (t1 - t0) * 0.5f, (y1 - y0) * 0.5f, thick * 0.5f}, color, yaw);
        if (trim >= 0 && y0 < 0.01f) {   // baseboard
            deco(a + d * (L * (t0 + t1) * 0.5f) + vec3(0, 0.07f, 0), {L * (t1 - t0) * 0.5f, 0.07f, thick * 0.5f + 0.02f}, trim, yaw);
        }
    };
    std::vector<Gap> g = gaps;
    std::sort(g.begin(), g.end(), [](const Gap& p, const Gap& q) { return p.t0 < q.t0; });
    float t = 0;
    for (const Gap& gp : g) {
        seg(t, gp.t0, 0, h);
        seg(gp.t0, gp.t1, gp.h, h);   // above the doorway
        t = std::max(t, gp.t1);
    }
    seg(t, 1, 0, h);
}

void Geo::pillar(const vec3& base, float h, float half, int color, int trim) {
    solid(base + vec3(0, h * 0.5f, 0), {half, h * 0.5f, half}, color);
    deco(base + vec3(0, 0.12f, 0), {half + 0.05f, 0.12f, half + 0.05f}, trim);
    deco(base + vec3(0, h - 0.1f, 0), {half + 0.05f, 0.1f, half + 0.05f}, trim);
}

void Geo::fluorescent(const vec3& p, float len, float yaw, float radius, float intensity, int tag, float flicker) {
    deco(p + vec3(0, 0.04f, 0), {len * 0.5f + 0.03f, 0.03f, 0.1f}, DC_METAL_DK, yaw);
    deco(p, {len * 0.5f, 0.018f, 0.075f}, DC_WHITE, yaw, true);
    MapLight l;
    l.pos = p - vec3(0, 0.3f, 0);
    l.radius = radius;
    l.color = {0.85f, 0.95f, 1.0f};
    l.intensity = intensity;
    l.tag = tag;
    l.flicker = flicker;
    lights.push_back(l);
}

void Geo::lamp(const vec3& p, float radius, const vec3& color, float intensity, int tag, float flicker) {
    MapLight l;
    l.pos = p;
    l.radius = radius;
    l.color = color;
    l.intensity = intensity;
    l.tag = tag;
    l.flicker = flicker;
    lights.push_back(l);
}

void Geo::pipe(const vec3& a, const vec3& e, float r, int color) {
    b.taper(a, e, r, r, 8, color, false, true);
    const vec3 d = glm::normalize(e - a);
    const float L = glm::length(e - a);
    for (float t = 0.5f; t < L; t += 1.6f) b.taper(a + d * t - d * 0.03f, a + d * t + d * 0.03f, r * 1.25f, r * 1.25f, 8, DC_METAL, false, true);   // clamps
}

void Geo::crate(const vec3& base, float s, float yaw, int color, bool collide) {
    const vec3 c = base + vec3(0, s * 0.5f, 0);
    if (collide) solid(c, vec3(s * 0.5f), color, yaw);
    else deco(c, vec3(s * 0.5f), color, yaw);
    const int strap = color == DC_WOOD ? DC_WOOD_DARK : DC_METAL_DK;
    const glm::mat4 R = glm::rotate(glm::mat4(1.0f), yaw, vec3(0, 1, 0));
    for (int i = -1; i <= 1; i += 2) {
        deco(c + vec3(R * glm::vec4(s * 0.34f * i, 0, 0, 0)), {s * 0.05f, s * 0.505f, s * 0.505f}, strap, yaw);
        deco(c + vec3(R * glm::vec4(0, 0, s * 0.34f * i, 0)), {s * 0.505f, s * 0.505f, s * 0.05f}, strap, yaw);
    }
}

void Geo::barrel(const vec3& base, float r, float h, int color) {
    const glm::mat4 M = glm::translate(glm::mat4(1.0f), base + vec3(0, h * 0.5f, 0));
    b.cylinder(M, r, h * 0.5f, 12, color);
    for (float y : {-0.35f, 0.35f}) b.cylinder(glm::translate(M, vec3(0, h * y, 0)), r * 1.04f, h * 0.035f, 12, DC_METAL_DK);
    b.cylinder(glm::translate(M, vec3(0, h * 0.5f, 0)), r * 0.85f, h * 0.012f, 12, DC_BLACK);
    collider(base + vec3(0, h * 0.5f, 0), {r, h * 0.5f, r});
}

void Geo::locker(const vec3& base, float yaw, int color, bool open) {
    const vec3 c = base + vec3(0, 1.0f, 0);
    solid(c, {0.3f, 1.0f, 0.28f}, color, yaw);
    const glm::mat4 R = glm::rotate(glm::mat4(1.0f), yaw, vec3(0, 1, 0));
    auto at = [&](const vec3& o) { return c + vec3(R * glm::vec4(o, 0.0f)); };
    if (open) {   // the door ajar, darkness inside
        deco(at({0, 0.0f, 0.275f}), {0.25f, 0.9f, 0.01f}, DC_BLACK, yaw);
        deco(at({0.34f, 0, 0.45f}), {0.012f, 0.9f, 0.26f}, color, yaw + 0.5f);
    } else {
        deco(at({0, 0.5f, 0.285f}), {0.2f, 0.012f, 0.01f}, DC_BLACK, yaw);   // vents
        deco(at({0, 0.58f, 0.285f}), {0.2f, 0.012f, 0.01f}, DC_BLACK, yaw);
        deco(at({0, 0.66f, 0.285f}), {0.2f, 0.012f, 0.01f}, DC_BLACK, yaw);
        deco(at({0.2f, -0.05f, 0.29f}), {0.02f, 0.06f, 0.012f}, DC_METAL, yaw);   // handle
    }
}

void Geo::desk(const vec3& base, float yaw, float w, float d) {
    const glm::mat4 R = glm::rotate(glm::mat4(1.0f), yaw, vec3(0, 1, 0));
    auto at = [&](const vec3& o) { return base + vec3(R * glm::vec4(o, 0.0f)); };
    solid(at({0, 0.74f, 0}), {w * 0.5f, 0.03f, d * 0.5f}, DC_WOOD, yaw);
    for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2) deco(at({(w * 0.5f - 0.05f) * i, 0.36f, (d * 0.5f - 0.05f) * j}), {0.03f, 0.36f, 0.03f}, DC_METAL_DK, yaw);
    collider(at({0, 0.37f, 0}), {w * 0.5f, 0.37f, d * 0.5f}, yaw);
    deco(at({w * 0.3f, 0.45f, 0}), {0.22f, 0.25f, d * 0.45f}, DC_WOOD_DARK, yaw);   // drawers
}

void Geo::shelf(const vec3& base, float yaw, float w, float h, int color, bool loaded) {
    const glm::mat4 R = glm::rotate(glm::mat4(1.0f), yaw, vec3(0, 1, 0));
    auto at = [&](const vec3& o) { return base + vec3(R * glm::vec4(o, 0.0f)); };
    collider(at({0, h * 0.5f, 0}), {w * 0.5f, h * 0.5f, 0.3f}, yaw);
    for (int i = -1; i <= 1; i += 2) deco(at({(w * 0.5f - 0.03f) * i, h * 0.5f, 0}), {0.03f, h * 0.5f, 0.3f}, color, yaw);
    const int shelves = std::max(2, (int)(h / 0.5f));
    Rng r((uint32_t)(base.x * 31 + base.z * 17 + 5));
    for (int s = 0; s < shelves; ++s) {
        const float y = 0.1f + s * (h - 0.15f) / (shelves - 1);
        deco(at({0, y, 0}), {w * 0.5f, 0.02f, 0.3f}, color, yaw);
        if (!loaded) continue;
        float x = -w * 0.5f + 0.1f;
        while (x < w * 0.5f - 0.2f) {
            const float bw = r.range(0.1f, 0.3f), bh = r.range(0.12f, 0.36f);
            const int col[5] = {DC_WOOD, DC_RUST, DC_CONCRETE, DC_METAL, DC_TILE_DK};
            deco(at({x + bw * 0.5f, y + 0.02f + bh * 0.5f, r.range(-0.1f, 0.1f)}), {bw * 0.5f, bh * 0.5f, 0.16f}, col[r.i(5)], yaw);
            x += bw + r.range(0.02f, 0.16f);
        }
    }
}

void Geo::monitor(const vec3& p, float yaw, float w, float h, int screen) {
    deco(p, {w * 0.5f + 0.02f, h * 0.5f + 0.02f, 0.03f}, DC_METAL_DK, yaw);
    const glm::mat4 R = glm::rotate(glm::mat4(1.0f), yaw, vec3(0, 1, 0));
    deco(p + vec3(R * glm::vec4(0, 0, 0.034f, 0)), {w * 0.5f, h * 0.5f, 0.004f}, screen, yaw, true);
}

void Geo::sign(const vec3& c, const vec3& right, const std::string& text, float pixel, int bg, int fg, bool glow) {
    const float w = DecorBuilder::textWidth(text, pixel) + pixel * 4, h = DecorBuilder::textHeight(pixel) + pixel * 4;
    const vec3 n = glm::normalize(glm::cross(right, vec3(0, 1, 0)));
    const float yaw = std::atan2(-right.z, right.x);
    deco(c, {w * 0.5f, h * 0.5f, 0.015f}, bg, yaw);
    b.textCentered(text, c + n * 0.02f, right, vec3(0, 1, 0), pixel, fg, glow);
    (void)n;
}

void Geo::hazardStripe(const vec3& a, const vec3& e, float width) {
    const vec3 d3 = e - a;
    const float L = std::hypot(d3.x, d3.z);
    const vec3 d(d3.x / L, 0, d3.z / L), side(-d.z, 0, d.x);
    const int n = std::max(1, (int)(L / (width * 1.6f)));
    for (int i = 0; i < n; ++i) {
        const float t0 = L * i / n, t1 = L * (i + 0.5f) / n, t2 = L * (i + 1) / n;
        const vec3 p0 = a + d * t0 + vec3(0, 0.012f, 0), p1 = a + d * t1 + vec3(0, 0.012f, 0), p2 = a + d * t2 + vec3(0, 0.012f, 0);
        const vec3 sk = d * (width * 0.5f);
        b.quad(p0 - side * width * 0.5f, p1 - side * width * 0.5f + sk, p1 + side * width * 0.5f + sk, p0 + side * width * 0.5f, DC_HAZARD);
        b.quad(p1 - side * width * 0.5f + sk, p2 - side * width * 0.5f, p2 + side * width * 0.5f, p1 + side * width * 0.5f + sk, DC_BLACK);
    }
}

void Geo::vent(const vec3& c, float yaw, float w, float h) {
    deco(c, {w * 0.5f + 0.03f, h * 0.5f + 0.03f, 0.02f}, DC_METAL_DK, yaw);
    const glm::mat4 R = glm::rotate(glm::mat4(1.0f), yaw, vec3(0, 1, 0));
    const int bars = std::max(3, (int)(h / 0.07f));
    deco(c + vec3(R * glm::vec4(0, 0, 0.012f, 0)), {w * 0.5f, h * 0.5f, 0.004f}, DC_BLACK, yaw);
    for (int i = 0; i < bars; ++i) deco(c + vec3(R * glm::vec4(0, -h * 0.5f + h * (i + 0.5f) / bars, 0.03f, 0)), {w * 0.5f, 0.012f, 0.012f}, DC_METAL, yaw);
}

void Geo::stairs(const vec3& base, float yaw, float width, float rise, float run, int steps, int color) {
    const glm::mat4 R = glm::rotate(glm::mat4(1.0f), yaw, vec3(0, 1, 0));
    for (int i = 0; i < steps; ++i) {
        const vec3 c = base + vec3(R * glm::vec4(0, rise * (i + 1) * 0.5f, run * (i + 0.5f), 0));   // each block runs from the floor up to its tread
        solid(c, {width * 0.5f, rise * (i + 1) * 0.5f, run * 0.5f}, color, yaw);
    }
}

void Geo::rubble(const vec3& c, float radius, int n, uint32_t seed, int color) {
    Rng r(seed);
    for (int i = 0; i < n; ++i) {
        const float a = r.range(0, 6.28f), d = r.range(0, radius), s = r.range(0.05f, 0.2f);
        b.sphereM(glm::translate(glm::mat4(1.0f), c + vec3(std::cos(a) * d, s * 0.5f, std::sin(a) * d)) * glm::rotate(glm::mat4(1.0f), r.range(0, 3.0f), vec3(0, 1, 0)) *
                      glm::scale(glm::mat4(1.0f), vec3(s * r.range(0.8f, 1.5f), s * 0.6f, s)),
                  i % 4 == 0 ? DC_RUST : color, false, 3, 6);
    }
}

void Geo::doorFrame(const vec3& base, float yaw, float w, float h, int color) {
    const glm::mat4 R = glm::rotate(glm::mat4(1.0f), yaw, vec3(0, 1, 0));
    auto at = [&](const vec3& o) { return base + vec3(R * glm::vec4(o, 0.0f)); };
    for (int i = -1; i <= 1; i += 2) deco(at({(w * 0.5f + 0.05f) * i, h * 0.5f, 0}), {0.06f, h * 0.5f, 0.2f}, color, yaw);
    deco(at({0, h + 0.05f, 0}), {w * 0.5f + 0.11f, 0.07f, 0.2f}, color, yaw);
}
