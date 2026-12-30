// The dormitory of the Monk Games: teal over white tile, 720 bunks stacked like the stands of a stadium, and a gate with a light in it.
#include <cmath>

#include "game/dress.h"
#include "game/monk.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

namespace monk {
namespace {
constexpr float kLow = 5.6f;                            // where the tiles end and the paint begins
constexpr float kPitch = 1.15f, kFirst = 0.35f;         // height between two beds, height of the lowest
constexpr float kBedW = 1.10f, kBedL = 2.2f, kLane = 1.6f;
constexpr int kRow = 5;                                 // beds side by side between two stairs
const Mat kIron(M_METAL, vec3(0.055f, 0.060f, 0.070f), 0.55f, 1);
const Mat kInk(M_PLAIN, vec3(0.018f, 0.022f, 0.028f), 0.2f);
const vec3 kTeal(0.04f, 0.60f, 0.62f), kLamp(0.62f, 0.98f, 1.0f);

struct Beds { int count = 0; };

void sleeper(Builder& b, Rng& g) {   // somebody under the blanket, back to you
    const float fur = g.range(0.7f, 1.3f);
    const Mat hair(M_FABRIC, vec3(0.26f, 0.17f, 0.11f) * fur, 0, 0.4f), skin(M_PLAIN, vec3(0.62f, 0.45f, 0.34f));
    b.sphere({0.02f, 0.16f, 0.18f}, {0.30f, 0.19f, 0.62f}, Mat(M_FABRIC, vec3(0.36f, 0.42f, 0.46f), 0, 0.8f), 6, 9);
    b.sphere({0, 0.27f, -0.66f}, {0.15f, 0.14f, 0.16f}, hair, 6, 9);
    b.sphere({0, 0.25f, -0.545f}, {0.09f, 0.075f, 0.06f}, skin, 4, 7);
    for (int e = -1; e <= 1; e += 2) b.sphere({e * 0.15f, 0.29f, -0.66f}, {0.045f, 0.055f, 0.03f}, skin, 4, 6);
}
void bed(Builder& b, Rng& g, bool top, int number) {   // head towards -z, on its frame
    b.box({0, 0, 0}, {0.52f, 0.035f, kBedL / 2 - 0.03f}, kIron, 0);
    const vec3 sheet = top ? vec3(0.70f, 0.88f, 0.74f) : vec3(0.70f, 0.60f, 0.44f);
    b.box({0, 0.095f, 0.0f}, {0.46f, 0.065f, 1.0f}, Mat(M_FABRIC, sheet * g.range(0.92f, 1.04f), 0, 0.9f), 0.03f);
    const float messy = g.chance(0.2f) ? g.range(-0.12f, 0.12f) : 0.0f;
    b.box({0, 0.100f, -0.60f}, {0.475f, 0.066f, 0.36f}, Mat(M_FABRIC, vec3(0.34f, 0.38f, 0.44f), 0, 0.8f), 0.02f);
    {
        auto q = b.at({messy, 0.20f, -0.68f}, messy * 3);
        b.box({0, 0, 0}, {0.27f, 0.055f, 0.17f}, Mat(M_FABRIC, top ? vec3(0.84f, 0.94f, 0.80f) : vec3(0.84f, 0.76f, 0.58f), 0, 0.7f), 0.045f);
    }
    for (int e = -1; e <= 1; e += 2) b.box({e * 0.49f, 0.24f, -1.05f}, {0.022f, 0.24f, 0.022f}, kIron, 0);
    for (const float y : {0.26f, 0.38f, 0.47f}) b.box({0, y, -1.05f}, {0.47f, 0.016f, 0.012f}, kIron, 0);
    b.fine = true;
    b.text(digits(number), {0, 0.0f, kBedL / 2 - 0.025f}, X, Y, 0.045f, vec3(0.85f, 0.95f, 0.95f), 0.5f);
    b.fine = false;
}
// A stand of bunks against a wall: local +z points into the hall, x runs along the wall. The columns get lower towards the front, and
// between the groups a stair climbs from the floor to the highest row.
void stand(Map& m, const vec3& at, float yaw, int groups, int cols, int most, Beds& beds) {
    Builder& b = m.b;
    Rng& g = m.rng;
    auto frame = b.at(at, yaw);
    const float back = 0.10f;
    for (int k = 0; k < groups; ++k) {
        const float x0 = kLane + k * (kRow * kBedW + kLane);
        for (int c = 0; c < cols; ++c) {
            const int levels = most - c;
            const float z = back + kBedL * (c + 0.5f), top = kFirst + (levels - 1) * kPitch;
            for (int i = 0; i < kRow; ++i) {
                const float x = x0 + (i + 0.5f) * kBedW;
                for (int l = 0; l < levels; ++l) {
                    auto q = b.at({x, kFirst + l * kPitch, z});
                    const bool open = l == levels - 1;
                    bed(b, g, open, ++beds.count);
                    if (open ? g.chance(0.14f) : g.chance(0.10f)) sleeper(b, g);
                }
                for (int e = -1; e <= 1; e += 2)
                    for (int s = -1; s <= 1; s += 2) b.box({x + e * 0.50f, top / 2, z + s * (kBedL / 2 - 0.06f)}, {0.024f, top / 2, 0.024f}, kIron, 0);
                if (g.chance(0.35f)) {   // a brace across the back of the lowest bunk
                    auto q = b.at({x, kFirst + kPitch / 2, z + kBedL / 2 - 0.09f}, 0, 0, i % 2 ? 0.80f : -0.80f);
                    b.box({0, 0, 0}, {0.70f, 0.010f, 0.010f}, kIron, 0);
                }
            }
            for (int l = 0; l < levels; ++l) b.cbox({x0 + kRow * kBedW / 2, kFirst + l * kPitch + 0.055f, z}, {kRow * kBedW / 2 - 0.02f, 0.105f, kBedL / 2 - 0.02f});
            // somewhere to sit on the edge, and somewhere to hide a banana
            const vec3 edge = vec3(b.xf * glm::vec4(x0 + kBedW * (0.5f + g.i(kRow)), top + 0.16f, z + 0.35f, 1));
            const vec3 deep = vec3(b.xf * glm::vec4(x0 + kBedW * (0.5f + g.i(kRow)), kFirst + g.i(levels) * kPitch + 0.42f, z + 0.2f, 1));
            m.mark("sit", edge, yaw);
            m.mark("gold", deep, yaw);
        }
    }
    // the stairs
    const float rise = kFirst + (most - 1) * kPitch - 0.1f, run = back + kBedL * cols + 1.9f - 1.0f;
    const int n = (int)std::ceil(rise / 0.24f);
    for (int k = 0; k <= groups; ++k) {
        const float x = kLane / 2 + k * (kRow * kBedW + kLane), hw = kLane / 2 - 0.12f, foot = 1.0f + run;
        for (int i = 0; i < n; ++i) {
            const vec3 c(x, rise * (i + 1) / n - 0.03f, foot - run * (i + 0.5f) / n);
            b.box(c, {hw, 0.022f, run / n / 2 + 0.02f}, kIron, 0);
            b.cbox(c - Y * 0.09f, {hw, 0.11f, run / n / 2 + 0.005f});
        }
        b.box({x, rise - 0.03f, 0.5f}, {hw, 0.03f, 0.5f}, kIron, 0);
        b.cbox({x, rise - 0.12f, 0.5f}, {hw, 0.11f, 0.5f});
        const float len = std::sqrt(run * run + rise * rise), a = std::atan2(rise, run);
        for (int e = -1; e <= 1; e += 2) {
            auto q = b.at({x + e * (hw + 0.03f), rise / 2 - 0.05f, 1.0f + run / 2}, 0, a);
            b.box({0, 0, 0}, {0.022f, 0.10f, len / 2}, kIron, 0);
        }
        for (int e = -1; e <= 1; e += 2) {   // a rail where the stair stands free of the beds
            const float z1 = foot - 0.15f, z0 = back + kBedL * cols + 0.1f;
            auto h = [&](float z) { return rise * (foot - z) / run; };
            b.tube({{x + e * (hw + 0.03f), h(z1) + 0.75f, z1}, {x + e * (hw + 0.03f), h(z0) + 0.75f, z0}}, 0.020f, 6, kIron);
            for (const float z : {z1, (z0 + z1) / 2, z0}) b.box({x + e * (hw + 0.03f), h(z) + 0.36f, z}, {0.014f, 0.40f, 0.014f}, kIron, 0);
        }
    }
}
// what every wall wears: local z = out of the wall, x along it, `half` = half its length
void wall(Builder& b, const vec3& at, float yaw, float half, const std::vector<float>& piers, float gap) {
    auto f = b.at(at, yaw);
    const Mat tile(M_WALLTILE, vec3(0.90f, 0.95f, 0.95f), 0, 2.2f), paint(M_PLAIN, kTeal);
    auto line = [&](float y, float h, float out) {
        if (gap <= 0) { b.box({0, y, out / 2}, {half, h, out / 2}, kInk, 0); return; }
        for (int e = -1; e <= 1; e += 2) b.box({e * (half + gap) / 2, y, out / 2}, {(half - gap) / 2, h, out / 2}, kInk, 0);
    };
    b.box({0, kLow, 0.05f}, {half, 0.085f, 0.05f}, kInk, 0);
    line(3.95f, 0.030f, 0.024f);
    line(2.30f, 0.030f, 0.024f);
    line(0.10f, 0.100f, 0.040f);
    b.box({0, kH - 0.12f, 0.06f}, {half, 0.12f, 0.06f}, kInk, 0);
    for (const float x : piers) {
        b.box({x, kLow / 2, 0.14f}, {0.42f, kLow / 2, 0.14f}, tile, 0.01f);
        b.box({x, (kLow + kH) / 2, 0.14f}, {0.42f, (kH - kLow) / 2, 0.14f}, paint, 0.01f);
        b.cbox({x, kH / 2, 0.14f}, {0.42f, kH / 2, 0.14f});
        for (int e = -1; e <= 1; e += 2) b.box({x + e * 0.43f, kLow / 2, 0.15f}, {0.030f, kLow / 2, 0.15f}, kInk, 0);
        b.box({x, kLow, 0.155f}, {0.47f, 0.085f, 0.155f}, kInk, 0);
        b.box({x, 0.10f, 0.15f}, {0.45f, 0.10f, 0.15f}, kInk, 0);
    }
}
}  // namespace

std::string digits(int n) { std::string s = std::to_string(n); while (s.size() < 3) s = "0" + s; return s; }

void emblem(Builder& b, int which, const vec3& c, const vec3& r, const vec3& u, float s, float thick, const Mat& m) {
    auto line = [&](const std::vector<glm::vec2>& p) {
        std::vector<vec3> q;
        for (const glm::vec2& v : p) q.push_back(c + (r * v.x + u * v.y) * s);
        b.tube(q, thick, 4, m, false);
    };
    auto ring = [&](float x, float y, float rx, float ry, int n) { std::vector<glm::vec2> p; for (int i = 0; i <= n; ++i) { const float a = 6.2831853f * i / n; p.push_back({x + rx * std::cos(a), y + ry * std::sin(a)}); } line(p); };
    if (which == 0) {   // two arcs that meet: a banana
        std::vector<glm::vec2> p;
        for (int i = 0; i <= 12; ++i) { const float a = 3.45f + 2.75f * i / 12; p.push_back({0.52f * std::cos(a) - 0.02f, 0.30f + 0.72f * std::sin(a)}); }
        for (int i = 12; i >= 0; --i) { const float a = 3.45f + 2.75f * i / 12; p.push_back({0.50f * std::cos(a) - 0.02f, 0.28f + 0.36f * std::sin(a)}); }
        p.push_back(p.front());
        line(p);
        line({{0.47f, 0.24f}, {0.55f, 0.40f}});
    } else if (which == 1) {   // a leaf and its vein
        std::vector<glm::vec2> p;
        for (int e = -1; e <= 1; e += 2) for (int i = 0; i <= 10; ++i) { const float k = e < 0 ? i / 10.0f : 1 - i / 10.0f; p.push_back({e * 0.36f * std::sin(3.14159f * std::pow(k, 0.8f)), -0.40f + 0.90f * k}); }
        line(p);
        line({{0, -0.55f}, {0, 0.22f}});
    } else {   // a paw
        ring(0, -0.20f, 0.30f, 0.24f, 16);
        ring(-0.38f, 0.10f, 0.095f, 0.13f, 10);
        ring(-0.14f, 0.30f, 0.100f, 0.14f, 10);
        ring(0.14f, 0.30f, 0.100f, 0.14f, 10);
        ring(0.38f, 0.10f, 0.095f, 0.13f, 10);
    }
}

void build(Map& m) {
    m.name = "Monk Games";
    m.lightFile = "monk.olv";
    m.rng = Rng(456123);
    m.fog = {0.010f, 0.045f, 0.050f, 0.0045f};
    m.exposure = 1.15f;
    Style s = safeStyle();
    s.floor = Mat(M_CONCRETE, vec3(0.27f, 0.285f, 0.295f), 0, 4);
    s.wallLow = Mat(M_WALLTILE, vec3(0.86f, 0.93f, 0.94f), 0, 2.2f);
    s.wallUp = Mat(M_CONCRETE, kTeal, 0, 5);
    s.ceil = Mat(M_PANEL, vec3(0.022f, 0.027f, 0.032f), 0.2f, 3.5f);
    s.trim = kInk;
    s.lowH = kLow;
    s.lamp = LAMP_NONE;
    s.stripe = vec3(0.03f, 0.34f, 0.36f);
    s.ribs = 0;
    s.dirt = 0.12f;
    m.room("THE DORMITORY", 0, kZ0, kW, kZ1, kH, s, true);
    Style q = s;
    q.floor = Mat(M_CONCRETE, vec3(0.13f, 0.14f, 0.15f), 0, 3);
    q.wallUp = s.wallLow;
    m.room("THE GATE", kMid - 4, 0, kMid + 4, kZ0, 6.4f, q, true);
    m.door(kMid, kZ0, true, 7.0f, 4.9f);
    m.shell();
    Builder& b = m.b;
    const float in = kWall + 0.005f, N = kZ0 + in, S = kZ1 - in, cz = (kZ0 + kZ1) / 2;
    m.inRoom(0);

    // ---- the walls
    wall(b, {kMid, 0, N}, 0, kMid - in, {-20.5f, -15.2f, -10.6f, -5.75f, 5.75f, 10.6f, 15.2f, 20.5f}, 5.3f);
    wall(b, {kMid, 0, S}, 3.14159265f, kMid - in, {-20.5f, -9.6f, 9.6f, 20.5f}, 0);
    wall(b, {in, 0, cz}, 1.5707963f, (kZ1 - kZ0) / 2 - in, {-20.6f, 20.6f}, 0);
    wall(b, {kW - in, 0, cz}, -1.5707963f, (kZ1 - kZ0) / 2 - in, {-20.6f, 20.6f}, 0);

    // ---- the ceiling: a grid of dark beams and long cold tubes
    for (const float x : {8.8f, 17.6f, 26.4f, 35.2f}) {
        b.box({x, kH - 0.32f, cz}, {0.05f, 0.30f, (kZ1 - kZ0) / 2 - in}, kIron, 0);
        b.box({x, kH - 0.62f, cz}, {0.20f, 0.03f, (kZ1 - kZ0) / 2 - in}, kIron, 0);
    }
    for (float z = kZ0 + 5.5f; z < kZ1 - 1; z += 5.5f) {
        b.box({kMid, kH - 0.24f, z}, {kMid - in, 0.22f, 0.05f}, kIron, 0);
        b.box({kMid, kH - 0.46f, z}, {kMid - in, 0.03f, 0.16f}, kIron, 0);
    }
    for (int i = 0; i < 5; ++i)
        for (int k = 0; k < 8; ++k) {
            const vec3 p(4.4f + 8.8f * i, kH - 0.75f, kZ0 + 2.75f + 5.5f * k);
            b.box(p + Y * 0.09f, {1.95f, 0.05f, 0.20f}, kIron, 0);
            for (int e = -1; e <= 1; e += 2) b.box(p + vec3(e * 1.5f, 0.40f, 0), {0.012f, 0.30f, 0.012f}, kIron, 0);
            b.mains = true;
            b.box(p, {1.90f, 0.045f, 0.13f}, Glow(kLamp, 5.5f), 0);
            b.mains = false;
            if ((i + k) % 2 == 0) m.lampAt(p - Y * 0.35f, kLamp, 9.5f, 24, 0.5f);
            b.decal(p - Y * 0.06f, -Y, Z, 6.0f, 2.6f, D_SOFT, kLamp, 0.20f, 1);
        }

    // ---- the gate: an arch in an arch, and a door full of light at the end of the ramp
    {
        const Mat tile(M_WALLTILE, vec3(0.90f, 0.95f, 0.95f), 0, 2.2f), soffit(M_PLAIN, vec3(0.30f, 0.27f, 0.30f));
        const float R = 3.4f, yc = 1.35f, out = N + 0.13f, side = 5.3f, top = kLow;
        const int n = 28;
        auto arc = [&](float r, int i, float y0) { const float a = 3.14159265f * i / n; return vec3(kMid + r * std::cos(a), y0 + r * std::sin(a), 0); };
        for (int i = 0; i < n; ++i) {
            const vec3 p = arc(R, i, yc), o = arc(R, i + 1, yc);   // from right to left over the top
            b.worldUv = true;
            b.quad({o.x, o.y, out}, {p.x, p.y, out}, {p.x, top, out}, {o.x, top, out}, tile);
            b.worldUv = false;
            b.cquad({o.x, o.y, out}, {p.x, p.y, out}, {p.x, top, out}, {o.x, top, out});
            b.quad({p.x, p.y, out}, {o.x, o.y, out}, {o.x, o.y, kZ0 - 0.6f}, {p.x, p.y, kZ0 - 0.6f}, soffit);
            b.cquad({p.x, p.y, out}, {o.x, o.y, out}, {o.x, o.y, kZ0 - 0.6f}, {p.x, p.y, kZ0 - 0.6f});
            b.quad({p.x, p.y, kZ0 - 0.6f}, {o.x, o.y, kZ0 - 0.6f}, {o.x, 6.3f, kZ0 - 0.6f}, {p.x, 6.3f, kZ0 - 0.6f}, tile);
        }
        for (int e = -1; e <= 1; e += 2) {
            const float a = kMid + e * R, c = kMid + e * side, x0 = std::min(a, c), x1 = std::max(a, c);
            b.box({(x0 + x1) / 2, top / 2, N + 0.065f}, {(x1 - x0) / 2, top / 2, 0.065f}, tile, 0);
            b.cbox({(x0 + x1) / 2, top / 2, N + 0.065f}, {(x1 - x0) / 2, top / 2, 0.065f});
            b.box({a + e * 0.06f, yc / 2, kZ0 - 0.2f}, {0.06f, yc / 2, 0.40f}, soffit, 0);
        }
        auto hoop = [&](float r, float y0, float z, float thick) {
            std::vector<vec3> p{{kMid + r, 0.0f, z}};
            for (int i = 0; i <= n; ++i) p.push_back(arc(r, i, y0) + Z * z);
            p.push_back({kMid - r, 0.0f, z});
            b.tube(p, thick, 6, kInk, false);
        };
        hoop(R, yc, out, 0.13f);
        hoop(5.0f, 0.50f, out, 0.10f);
        // the sign over it
        b.box({kMid, 5.08f, out + 0.05f}, {1.0f, 0.27f, 0.07f}, kInk, 0.02f);
        b.text("GAME ROOM", {kMid, 5.08f, out + 0.125f}, X, Y, 0.20f, vec3(0.70f, 1.0f, 1.0f), 1.8f);

        m.inRoom(1);
        const float gi = kMid - 4 + in;
        for (const float z : {4.0f, 2.2f}) { hoop(z > 3 ? 3.25f : 3.05f, 1.3f, z, 0.07f); }
        for (int e = -1; e <= 1; e += 2) for (const float y : {1.6f, 3.2f}) b.box({e < 0 ? gi + 0.012f : 2 * kMid - gi - 0.012f, y, 3.0f}, {0.012f, 0.03f, 2.7f}, kInk, 0);
        const Mat step(M_CONCRETE, vec3(0.055f, 0.062f, 0.070f), 0.1f, 2);
        for (int i = 0; i < 6; ++i) { const float h = 0.15f * (6 - i); b.solid({kMid, h / 2, 1.85f + i * 0.40f}, {2.55f, h / 2, 0.20f}, step, 0.01f); b.box({kMid, h + 0.004f, 1.85f + i * 0.40f + 0.18f}, {2.5f, 0.005f, 0.012f}, Glow(kLamp, 1.3f), 0); }
        b.solid({kMid, 0.45f, in + 0.72f}, {2.55f, 0.45f, 0.73f}, step, 0.01f);
        const float dz = in + 0.05f, dw = 1.15f, dh = 2.55f, y0 = 0.90f;
        b.box({kMid, y0 + dh / 2, dz}, {dw + 0.20f, dh / 2 + 0.10f, 0.04f}, kInk, 0);
        for (int e = -1; e <= 1; e += 2) {
            b.box({kMid + e * (dw + 0.05f), y0 + dh / 2, dz + 0.05f}, {0.05f, dh / 2, 0.03f}, Glow(vec3(0.85f, 1, 1), 5), 0);
            b.box({kMid + e * dw / 2, y0 + dh * 0.70f, dz + 0.05f}, {dw / 2 - 0.05f, dh * 0.24f, 0.02f}, Glow(vec3(0.60f, 0.92f, 0.95f), 1.7f), 0);
            b.box({kMid + e * dw / 2, y0 + dh * 0.23f, dz + 0.05f}, {dw / 2 - 0.05f, dh * 0.18f, 0.02f}, Glow(vec3(0.40f, 0.70f, 0.75f), 1.6f), 0);
            b.box({kMid + e * 0.16f, y0 + 1.15f, dz + 0.10f}, {0.02f, 0.22f, 0.02f}, kIron, 0);
        }
        b.box({kMid, y0 + dh + 0.04f, dz + 0.05f}, {dw + 0.10f, 0.05f, 0.03f}, Glow(vec3(0.85f, 1, 1), 5), 0);
        b.decal({kMid, y0 + dh / 2, dz + 0.16f}, Z, Y, 6.5f, 5.2f, D_SOFT, vec3(0.6f, 0.95f, 1.0f), 0.55f, 1);
        m.lampAt({kMid, 2.3f, 1.3f}, vec3(0.75f, 0.98f, 1.0f), 7.0f, 14, 0.5f);
        // a rope across the ramp: not yet
        for (int e = -1; e <= 1; e += 2) { b.cyl({kMid + e * 1.7f, 0, 4.65f}, {kMid + e * 1.7f, 0.80f, 4.65f}, 0.035f, 0.03f, 8, Mat(M_GOLD, vec3(1), 0.8f, 1)); b.sphere({kMid + e * 1.7f, 0.84f, 4.65f}, vec3(0.06f), Mat(M_GOLD, vec3(1), 0.8f, 1), 6, 8); b.cyl({kMid + e * 1.7f, 0, 4.65f}, {kMid + e * 1.7f, 0.05f, 4.65f}, 0.17f, 0.15f, 12, kIron); }
        std::vector<vec3> rope;
        for (int i = 0; i <= 12; ++i) { const float k = i / 6.0f - 1; rope.push_back({kMid + 1.7f * k, 0.50f + 0.28f * k * k, 4.65f}); }
        b.tube(rope, 0.032f, 6, Mat(M_FABRIC, vec3(0.62f, 0.08f, 0.10f), 0, 0.3f));
        m.mark("gate", {kMid, 0, 4.2f}, 0);
        m.inRoom(0);
    }
    // ---- the great screen (what it shows is drawn by Hall::draw)
    b.box({kMid, 9.15f, N + 0.10f}, {4.5f, 1.95f, 0.10f}, kIron, 0.04f);
    b.box({kMid, 9.15f, N + 0.205f}, {4.32f, 1.77f, 0.01f}, Mat(M_PLAIN, vec3(0.012f, 0.028f, 0.034f), 0.3f), 0);
    m.mark("screen", {kMid, 9.15f, N + 0.23f}, 0);
    // ---- the little teal door: the way out
    {
        auto f = b.at({kMid + 8.2f, 0, N});
        b.box({0, 1.05f, 0.05f}, {0.62f, 1.10f, 0.05f}, kInk, 0.01f);
        b.box({0, 1.02f, 0.10f}, {0.50f, 1.00f, 0.03f}, Mat(M_METAL, vec3(0.05f, 0.42f, 0.44f), 0.2f, 1.2f), 0.01f);
        b.box({0, 1.55f, 0.135f}, {0.24f, 0.22f, 0.008f}, Glow(vec3(0.55f, 0.95f, 0.95f), 1.7f), 0);
        b.box({0, 2.42f, 0.08f}, {0.62f, 0.17f, 0.06f}, Glow(vec3(0.05f, 0.42f, 0.30f), 1.6f), 0.01f);
        b.text("WAY OUT", {0, 2.42f, 0.146f}, X, Y, 0.17f, vec3(0.9f, 1.0f, 0.95f), 2.2f);
        b.cyl({0.32f, 0.72f, 0.20f}, {0.32f, 1.02f, 0.20f}, 0.022f, 0.022f, 8, Mat(M_GOLD, vec3(1), 0.8f, 1));
        for (const float y : {0.74f, 1.0f}) b.cyl({0.32f, y, 0.10f}, {0.32f, y, 0.20f}, 0.016f, 0.016f, 6, Mat(M_GOLD, vec3(1), 0.8f, 1));
        m.mark("exit", {kMid + 8.2f + 0.32f, 0.87f, N + 0.20f}, 0);
        m.lampAt({kMid + 8.2f, 2.3f, N + 0.9f}, vec3(0.3f, 1.0f, 0.8f), 0.9f, 5);
    }
    // ---- the switch for all the lamps (its lever moves: Hall::draw)
    {
        auto f = b.at({kMid - 8.2f, 0, N});
        b.solid({0, 1.05f, 0.08f}, {0.34f, 0.50f, 0.08f}, Mat(M_METAL, vec3(0.80f, 0.62f, 0.12f), 0.3f, 1), 0.02f);
        b.box({0, 1.05f, 0.165f}, {0.05f, 0.34f, 0.008f}, kInk, 0);
        b.text("LIGHTS OUT", {0, 1.68f, 0.03f}, X, Y, 0.13f, vec3(0.10f, 0.14f, 0.15f), 0.0f, 0, true);
        m.mark("lever", {kMid - 8.2f, 1.05f, N + 0.17f}, 0);
    }
    // ---- where you get your number
    {
        const vec3 p(kMid - 5.4f, 0, 13.2f);
        auto f = b.at(p, 0.35f);
        b.solid({0, 0.30f, 0}, {1.05f, 0.30f, 0.36f}, Mat(M_METAL, vec3(0.05f, 0.42f, 0.44f), 0.2f, 1.2f), 0.02f);
        b.box({0, 0.61f, 0.02f}, {1.12f, 0.03f, 0.42f}, kIron, 0.01f);
        b.text("GET YOUR NUMBER", {0, 0.33f, 0.372f}, X, Y, 0.13f, vec3(0.92f, 1, 1), 1.4f);
        b.box({0, 0.655f, 0.12f}, {0.19f, 0.018f, 0.19f}, Mat(M_PLAIN, vec3(0.03f), 0.4f), 0.01f);
        const Mat bib(M_FABRIC, vec3(1.0f, 0.74f, 0.10f), 0, 0.5f);
        for (int i = 0; i < 5; ++i) b.box({0.70f, 0.665f + i * 0.045f, 0.0f}, {0.21f + 0.01f * (i % 2), 0.020f, 0.16f}, bib.dim(0.85f + 0.05f * (i % 3)), 0.012f);
        b.box({-0.68f, 0.66f, 0.0f}, {0.24f, 0.012f, 0.18f}, Mat(M_PLAIN, vec3(0.92f, 0.90f, 0.82f)), 0);
        const vec3 hand = vec3(b.xf * glm::vec4(0, 0.68f, 0.12f, 1)), clerk = vec3(b.xf * glm::vec4(0, 0, -0.95f, 1));
        m.mark("desk", hand, 0.35f);
        m.mark("clerk", clerk, 0.35f);
    }
    // ---- the bunks
    Beds beds;
    const float d0 = 10.4f;
    stand(m, {in, 0, d0 + 3 * (kRow * kBedW + kLane) + kLane}, 1.5707963f, 3, 4, 6, beds);
    stand(m, {kW - in, 0, d0}, -1.5707963f, 3, 4, 6, beds);
    const float low = 2 * (kRow * kBedW + kLane) + kLane;
    stand(m, {kMid - 4.4f, 0, S}, 3.14159265f, 2, 3, 4, beds);
    stand(m, {kMid + 4.4f + low, 0, S}, 3.14159265f, 2, 3, 4, beds);
    m.mark("beds", {(float)beds.count, 0, 0});

    // light from the front, low down: otherwise the bunks are only black iron
    for (const float x : {13.2f, kW - 13.2f}) for (int i = 0; i < 4; ++i) m.lampAt({x, 4.2f, 11.5f + i * 6.6f}, vec3(0.86f, 0.96f, 0.90f), 6.0f, 14, 0.6f);
    for (const float x : {9.7f, kW - 9.7f}) m.lampAt({x, 3.6f, 38.6f}, vec3(0.86f, 0.96f, 0.90f), 5.0f, 12, 0.6f);

    // ---- the floor: the three signs in a ring under the great ball, and a yellow way to the gate
    {
        const Mat chalk(M_PLAIN, vec3(0.42f, 0.62f, 0.64f)), gold(M_PLAIN, vec3(0.80f, 0.56f, 0.10f));
        const vec3 c(kBall.x, 0.006f, kBall.z);
        auto flatRing = [&](float r0, float r1, const Mat& k) { for (int i = 0; i < 64; ++i) { const float a = 6.2831853f * i / 64, d = 6.2831853f * (i + 1) / 64; const vec3 u(std::cos(a), 0, std::sin(a)), v(std::cos(d), 0, std::sin(d)); b.quad(c + v * r0, c + v * r1, c + u * r1, c + u * r0, k); } };
        flatRing(4.35f, 4.50f, chalk);
        flatRing(4.62f, 4.66f, chalk);
        for (int i = 0; i < 3; ++i) { const float a = 1.5707963f + i * 2.0943951f; emblem(b, i, c + vec3(std::cos(a), -0.012f, std::sin(a)) * 2.5f, X, -Z, 2.0f, 0.045f, chalk); }
        for (int e = -1; e <= 1; e += 2) b.box({kMid + e * 2.3f, 0.004f, 12.9f}, {0.06f, 0.004f, 6.4f}, gold, 0);
        for (int i = 0; i < 6; ++i) { const float z = 18.4f - i * 2.1f; for (int e = -1; e <= 1; e += 2) { auto q = b.at({kMid + e * 0.42f, 0.004f, z}, e * -0.72f); b.box({0, 0, 0}, {0.60f, 0.004f, 0.07f}, gold, 0); } }
    }
    // ---- over the beds at the back, in tubes of light
    b.text("MONK GAMES", {kMid, 8.9f, S - 0.05f}, -X, Y, 1.5f, vec3(0.75f, 1.0f, 1.0f), 2.4f);
    for (int i = 0; i < 3; ++i) emblem(b, i, {kMid - (i - 1) * 2.6f, 6.9f, S - 0.06f}, -X, Y, 1.5f, 0.045f, Glow(vec3(1.0f, 0.80f, 0.25f), 2.6f));
    for (int e = -1; e <= 1; e += 2) {   // and along the sides
        const vec3 at(e < 0 ? in + 0.03f : kW - in - 0.03f, 10.2f, cz);
        const vec3 right = e < 0 ? -Z : Z;
        const char* words[2] = {"SHARE YOUR BANANAS", "NO BITING"};
        b.text(words[e > 0], at, right, Y, 0.95f, vec3(0.55f, 0.95f, 0.95f), 0.0f, 0, true);
    }
    // ---- the chains of the great ball
    for (int i = 0; i < 3; ++i) { const float a = i * 2.0943951f; b.cyl(kBall + vec3(std::cos(a) * 0.55f, kBallR * 0.95f, std::sin(a) * 0.55f), {kBall.x + std::cos(a) * 1.1f, kH - 0.6f, kBall.z + std::sin(a) * 1.1f}, 0.035f, 0.035f, 6, kIron, false); }
    m.lampAt(kBall - Y * (kBallR + 0.6f), vec3(1.0f, 0.78f, 0.35f), 2.2f, 11, 0.6f);

    m.mark("spawn", {kMid, 0, 37.0f}, 3.14159265f);
    m.finish();
}
}  // namespace monk
