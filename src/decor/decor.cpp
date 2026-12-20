#include "decor.h"

#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

namespace {
struct Rgb { float r, g, b; };
// sRGB swatches, in DecorColor order.
const Rgb kPalette[DC_COUNT] = {
    {0.30f, 0.17f, 0.08f},  // wood dark
    {0.52f, 0.33f, 0.17f},  // wood
    {0.17f, 0.17f, 0.20f},  // iron
    {0.07f, 0.08f, 0.11f},  // board
    {0.95f, 0.95f, 0.88f},  // white
    {1.00f, 0.68f, 0.18f},  // amber
    {0.10f, 0.80f, 1.00f},  // cyan
    {1.00f, 0.25f, 0.72f},  // magenta
    {0.25f, 1.00f, 0.42f},  // green
    {1.00f, 0.22f, 0.16f},  // red
    {0.58f, 0.34f, 1.00f},  // violet
    {1.00f, 0.92f, 0.25f},  // yellow
    {0.04f, 0.08f, 0.11f},  // glass
    {0.70f, 0.60f, 0.40f},  // tan
    {0.38f, 0.38f, 0.41f},  // stone
    {0.02f, 0.02f, 0.03f},  // black
    {1.00f, 0.55f, 0.75f},  // pink
    {1.00f, 0.50f, 0.10f},  // orange
    {0.40f, 0.25f, 0.14f},  // brown
    {0.12f, 0.65f, 0.62f},  // teal
    {0.74f, 0.66f, 1.00f},  // lavender
    {0.62f, 0.95f, 0.80f},  // mint
    {0.98f, 0.92f, 0.78f},  // cream
    {0.20f, 0.10f, 0.32f},  // deep purple
    {1.00f, 0.80f, 0.20f},  // gold
    {0.22f, 0.45f, 0.18f},  // moss
    {0.88f, 0.84f, 0.74f},  // bone
    {0.55f, 0.08f, 0.14f},  // ruby
    {0.06f, 0.10f, 0.28f},  // navy
    {0.50f, 0.34f, 0.52f},  // brick
    {0.55f, 0.80f, 1.00f},  // sky
    {1.00f, 0.38f, 0.10f},  // ember
    {0.38f, 0.02f, 0.03f},  // blood (dark)
    {0.80f, 0.03f, 0.05f},  // blood (fresh)
    {0.78f, 0.42f, 0.38f},  // flesh
    {0.60f, 0.20f, 0.30f},  // guts
    {0.30f, 0.18f, 0.10f},  // fur brown
    {0.42f, 0.42f, 0.44f},  // fur grey
    {0.08f, 0.08f, 0.09f},  // fur black
    {0.86f, 0.85f, 0.80f},  // fur white
    {0.74f, 0.52f, 0.16f},  // fur gold
    {0.58f, 0.18f, 0.08f},  // fur red
    {0.16f, 0.26f, 0.52f},  // fur blue
    {0.20f, 0.40f, 0.18f},  // fur green
    {0.46f, 0.46f, 0.45f},  // concrete
    {0.24f, 0.24f, 0.25f},  // concrete dark
    {0.50f, 0.24f, 0.10f},  // rust
    {0.56f, 0.59f, 0.63f},  // metal
    {0.18f, 0.20f, 0.23f},  // metal dark
    {0.70f, 0.74f, 0.72f},  // tile
    {0.28f, 0.34f, 0.32f},  // tile dark
    {0.95f, 0.74f, 0.04f},  // hazard yellow
    {0.74f, 0.66f, 0.30f},  // backrooms wall
    {0.56f, 0.48f, 0.20f},  // carpet
    {0.05f, 0.28f, 0.38f},  // water
    {0.02f, 0.11f, 0.17f},  // water deep
    {1.00f, 0.08f, 0.08f},  // neon red
    {0.20f, 0.50f, 1.00f},  // neon blue
    {0.55f, 0.72f, 0.10f},  // slime
    {0.28f, 0.20f, 0.13f},  // dirt
    {0.66f, 0.58f, 0.40f},  // sand
    {0.35f, 0.70f, 0.65f},  // glass (teal)
    {0.13f, 0.13f, 0.14f},  // ash
    {0.60f, 0.95f, 1.00f},  // diamond
};
static_assert(sizeof(kPalette) / sizeof(kPalette[0]) == DC_COUNT, "palette entry per colour");
constexpr int kSwatch = 32, kGridX = 8, kGridY = 8;

glm::vec2 swatchUv(int color) {
    color = color < 0 ? 0 : (color >= DC_COUNT ? DC_COUNT - 1 : color);
    return {((color % kGridX) + 0.5f) / kGridX, ((color / kGridX) + 0.5f) / kGridY};
}
}  // namespace

GltfImage decorPaletteImage() {
    GltfImage img;
    img.width = kSwatch * kGridX;
    img.height = kSwatch * kGridY;
    img.rgba.resize((size_t)img.width * img.height * 4);
    for (int y = 0; y < img.height; ++y)
        for (int x = 0; x < img.width; ++x) {
            const Rgb& c = kPalette[(y / kSwatch) * kGridX + (x / kSwatch)];
            uint8_t* p = &img.rgba[((size_t)y * img.width + x) * 4];
            p[0] = (uint8_t)(c.r * 255.0f + 0.5f);
            p[1] = (uint8_t)(c.g * 255.0f + 0.5f);
            p[2] = (uint8_t)(c.b * 255.0f + 0.5f);
            p[3] = 255;
        }
    return img;
}

void DecorBuilder::addQuad(const glm::vec3 p[4], const glm::vec3& n, int color, bool glow) {
    const uint32_t base = (uint32_t)out_->vertices.size();
    const glm::vec2 uv = swatchUv(color);
    const glm::vec3 nw = glm::mat3(xf_) * n;
    for (int i = 0; i < 4; ++i) out_->vertices.push_back({glm::vec3(xf_ * glm::vec4(p[i], 1.0f)), nw, uv});
    auto& idx = glow ? out_->glow : out_->solid;
    const uint32_t t[6] = {0, 1, 2, 0, 2, 3};
    for (uint32_t i : t) idx.push_back(base + i);
}

void DecorBuilder::quad(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d, int color, bool glow) {
    const glm::vec3 p[4] = {a, b, c, d};
    glm::vec3 n = glm::cross(b - a, d - a);
    const float l = glm::length(n);
    addQuad(p, l > 1e-12f ? n / l : glm::vec3(0, 1, 0), color, glow);
}

void DecorBuilder::pyramid(const glm::mat4& m, const glm::vec2& hb, float height, int color, bool glow) {
    const glm::vec3 c[4] = {{-hb.x, 0, -hb.y}, {hb.x, 0, -hb.y}, {hb.x, 0, hb.y}, {-hb.x, 0, hb.y}};
    const glm::vec3 apex(0, height, 0);
    auto W = [&](const glm::vec3& p) { return glm::vec3(m * glm::vec4(p, 1.0f)); };
    for (int i = 0; i < 4; ++i) quad(W(c[(i + 1) % 4]), W(c[i]), W(apex), W(apex), color, glow);
    quad(W(c[0]), W(c[1]), W(c[2]), W(c[3]), color, glow);
}

void DecorBuilder::gem(const glm::mat4& m, float r, int color, bool glow) {
    auto W = [&](const glm::vec3& p) { return glm::vec3(m * glm::vec4(p * r, 1.0f)); };
    const glm::vec3 e[4] = {{1, 0, 0}, {0, 0, 1}, {-1, 0, 0}, {0, 0, -1}};
    for (int i = 0; i < 4; ++i) {
        quad(W(e[(i + 1) % 4]), W(e[i]), W({0, 1, 0}), W({0, 1, 0}), color, glow);
        quad(W(e[i]), W(e[(i + 1) % 4]), W({0, -1, 0}), W({0, -1, 0}), color, glow);
    }
}

void DecorBuilder::cylinder(const glm::mat4& m, float r, float hh, int segs, int color, bool glow) {
    auto W = [&](const glm::vec3& p) { return glm::vec3(m * glm::vec4(p, 1.0f)); };
    for (int i = 0; i < segs; ++i) {
        const float a0 = 6.2831853f * i / segs, a1 = 6.2831853f * (i + 1) / segs;
        const glm::vec3 p0(std::cos(a0) * r, 0, std::sin(a0) * r), p1(std::cos(a1) * r, 0, std::sin(a1) * r);
        quad(W(p1 + glm::vec3(0, -hh, 0)), W(p0 + glm::vec3(0, -hh, 0)), W(p0 + glm::vec3(0, hh, 0)), W(p1 + glm::vec3(0, hh, 0)), color, glow);
        quad(W({0, hh, 0}), W(p1 + glm::vec3(0, hh, 0)), W(p0 + glm::vec3(0, hh, 0)), W(p0 + glm::vec3(0, hh, 0)), color, glow);
        quad(W({0, -hh, 0}), W(p0 + glm::vec3(0, -hh, 0)), W(p1 + glm::vec3(0, -hh, 0)), W(p1 + glm::vec3(0, -hh, 0)), color, glow);
    }
}

void DecorBuilder::boxM(const glm::mat4& m, const glm::vec3& h, int color, bool glow, bool collide) {
    // corners indexed by bit: x = bit0, y = bit1, z = bit2
    glm::vec3 c[8];
    for (int i = 0; i < 8; ++i) c[i] = glm::vec3(m * glm::vec4((i & 1) ? h.x : -h.x, (i & 2) ? h.y : -h.y, (i & 4) ? h.z : -h.z, 1.0f));
    // faces: four corner indices going round, plus the outward axis in box space
    struct Face { int i[4]; glm::vec3 n; };
    const Face faces[6] = {
        {{1, 5, 7, 3}, {1, 0, 0}},  {{0, 2, 6, 4}, {-1, 0, 0}},
        {{2, 3, 7, 6}, {0, 1, 0}},  {{0, 4, 5, 1}, {0, -1, 0}},
        {{4, 6, 7, 5}, {0, 0, 1}},  {{0, 1, 3, 2}, {0, 0, -1}},
    };
    const glm::mat3 R(m);
    for (const Face& f : faces) {
        const glm::vec3 p[4] = {c[f.i[0]], c[f.i[1]], c[f.i[2]], c[f.i[3]]};
        addQuad(p, glm::normalize(R * f.n), color, glow);
    }
    if (collide) {
        const uint32_t base = (uint32_t)colPos_.size();
        for (int i = 0; i < 8; ++i) colPos_.push_back(glm::vec3(xf_ * glm::vec4(c[i], 1.0f)));
        for (const Face& f : faces) {
            const uint32_t t[6] = {0, 1, 2, 0, 2, 3};
            // face corner ids are corner indices already; reuse them
            for (uint32_t k : t) colIdx_.push_back(base + (uint32_t)f.i[k]);
        }
    }
}

void DecorBuilder::box(const glm::vec3& center, const glm::vec3& half, float yaw, int color, bool glow, bool collide) {
    boxM(glm::translate(glm::mat4(1.0f), center) * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0)), half, color, glow, collide);
}

void DecorBuilder::colliderBox(const glm::vec3& center, const glm::vec3& h, float yaw) {
    const glm::mat4 m = glm::translate(glm::mat4(1.0f), center) * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0));
    const uint32_t base = (uint32_t)colPos_.size();
    for (int i = 0; i < 8; ++i) colPos_.push_back(glm::vec3(xf_ * m * glm::vec4((i & 1) ? h.x : -h.x, (i & 2) ? h.y : -h.y, (i & 4) ? h.z : -h.z, 1.0f)));
    static const int faces[6][4] = {{1, 5, 7, 3}, {0, 2, 6, 4}, {2, 3, 7, 6}, {0, 4, 5, 1}, {4, 6, 7, 5}, {0, 1, 3, 2}};
    for (const auto& f : faces) {
        const int t[6] = {0, 1, 2, 0, 2, 3};
        for (int k : t) colIdx_.push_back(base + (uint32_t)f[k]);
    }
}

float DecorBuilder::textWidth(const std::string& s, float pixel) { return s.empty() ? 0.0f : (6.0f * s.size() - 1.0f) * pixel; }

float DecorBuilder::text(const std::string& s, const glm::vec3& origin, const glm::vec3& right, const glm::vec3& up, float pixel, int color, bool glow) {
    float penX = 0.0f;
    for (char ch : s) {
        const char* const* g = fontGlyph(ch);
        if (g) {
            for (int row = 0; row < 7; ++row) {
                const char* r = g[row];
                for (int x = 0; x < 5;) {  // merge each horizontal run of lit pixels into one quad
                    if (r[x] != '#') { ++x; continue; }
                    int e = x;
                    while (e < 5 && r[e] == '#') ++e;
                    const glm::vec3 lo = origin + right * (penX + x * pixel) + up * ((6 - row) * pixel);
                    const glm::vec3 hi = lo + right * ((e - x) * pixel) + up * pixel;
                    quad(lo, lo + right * ((e - x) * pixel), hi, lo + up * pixel, color, glow);
                    x = e;
                }
            }
        }
        penX += 6.0f * pixel;
    }
    return textWidth(s, pixel);
}

float DecorBuilder::textCentered(const std::string& s, const glm::vec3& center, const glm::vec3& right, const glm::vec3& up, float pixel, int color, bool glow) {
    const float w = textWidth(s, pixel), h = textHeight(pixel);
    return text(s, center - right * (w * 0.5f) - up * (h * 0.5f), right, up, pixel, color, glow);
}

void appendDecor(DecorMesh& dst, const DecorMesh& src) {
    const uint32_t base = (uint32_t)dst.vertices.size();
    dst.vertices.insert(dst.vertices.end(), src.vertices.begin(), src.vertices.end());
    for (uint32_t i : src.solid) dst.solid.push_back(base + i);
    for (uint32_t i : src.glow) dst.glow.push_back(base + i);
}

// ---------------------------------------------------------------------------------------------
// Smooth shapes
// ---------------------------------------------------------------------------------------------
void DecorBuilder::tri(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& na, const glm::vec3& nb, const glm::vec3& nc, int color, bool glow) {
    const uint32_t base = (uint32_t)out_->vertices.size();
    const glm::vec2 uv = swatchUv(color);
    const glm::mat3 R(xf_);
    out_->vertices.push_back({glm::vec3(xf_ * glm::vec4(a, 1.0f)), R * na, uv});
    out_->vertices.push_back({glm::vec3(xf_ * glm::vec4(b, 1.0f)), R * nb, uv});
    out_->vertices.push_back({glm::vec3(xf_ * glm::vec4(c, 1.0f)), R * nc, uv});
    auto& idx = glow ? out_->glow : out_->solid;
    idx.push_back(base);
    idx.push_back(base + 1);
    idx.push_back(base + 2);
}

void DecorBuilder::sphereM(const glm::mat4& m, int color, bool glow, int lat, int lon) {
    lat = std::max(lat, 2);
    lon = std::max(lon, 3);
    const glm::mat3 nm = glm::transpose(glm::inverse(glm::mat3(m)));
    const uint32_t base = (uint32_t)out_->vertices.size();
    const glm::vec2 uv = swatchUv(color);
    for (int i = 0; i <= lat; ++i) {
        const float th = 3.14159265f * i / lat;
        for (int j = 0; j <= lon; ++j) {
            const float ph = 6.2831853f * j / lon;
            const glm::vec3 p(std::sin(th) * std::cos(ph), std::cos(th), std::sin(th) * std::sin(ph));
            glm::vec3 n = nm * p;
            const float l = glm::length(n);
            out_->vertices.push_back({glm::vec3(xf_ * m * glm::vec4(p, 1.0f)), glm::mat3(xf_) * (l > 1e-8f ? n / l : p), uv});
        }
    }
    auto& idx = glow ? out_->glow : out_->solid;
    for (int i = 0; i < lat; ++i)
        for (int j = 0; j < lon; ++j) {
            const uint32_t a = base + (uint32_t)(i * (lon + 1) + j), b = a + (uint32_t)(lon + 1);
            if (i != 0) { idx.push_back(a); idx.push_back(a + 1); idx.push_back(b); }
            if (i != lat - 1) { idx.push_back(a + 1); idx.push_back(b + 1); idx.push_back(b); }
        }
}

void DecorBuilder::ellipsoid(const glm::vec3& c, const glm::vec3& r, int color, float yaw, bool glow, int lat, int lon) {
    sphereM(glm::translate(glm::mat4(1.0f), c) * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0)) * glm::scale(glm::mat4(1.0f), r), color, glow, lat, lon);
}

void DecorBuilder::taper(const glm::vec3& a, const glm::vec3& b, float r0, float r1, int segs, int color, bool glow, bool caps) {
    glm::vec3 ax = b - a;
    const float len = glm::length(ax);
    if (len < 1e-6f) return;
    ax /= len;
    glm::vec3 u = std::fabs(ax.y) < 0.95f ? glm::normalize(glm::cross(ax, glm::vec3(0, 1, 0))) : glm::vec3(1, 0, 0);
    const glm::vec3 v = glm::cross(ax, u);
    segs = std::max(segs, 3);
    const float slope = (r0 - r1) / len;   // the sides lean by this much
    const uint32_t base = (uint32_t)out_->vertices.size();
    const glm::vec2 uv = swatchUv(color);
    const glm::mat3 R(xf_);
    for (int i = 0; i <= segs; ++i) {
        const float t = 6.2831853f * i / segs;
        const glm::vec3 d = u * std::cos(t) + v * std::sin(t);
        const glm::vec3 n = R * glm::normalize(d + ax * slope);
        out_->vertices.push_back({glm::vec3(xf_ * glm::vec4(a + d * r0, 1.0f)), n, uv});
        out_->vertices.push_back({glm::vec3(xf_ * glm::vec4(b + d * r1, 1.0f)), n, uv});
    }
    auto& idx = glow ? out_->glow : out_->solid;
    for (int i = 0; i < segs; ++i) {
        const uint32_t k = base + (uint32_t)(i * 2);
        idx.insert(idx.end(), {k, k + 2, k + 1, k + 1, k + 2, k + 3});
    }
    if (caps) {
        for (int end = 0; end < 2; ++end) {
            const glm::vec3 c = end ? b : a;
            const float r = end ? r1 : r0;
            if (r <= 1e-5f) continue;
            const glm::vec3 n = ax * (end ? 1.0f : -1.0f);
            for (int i = 0; i < segs; ++i) {
                const float t0 = 6.2831853f * i / segs, t1 = 6.2831853f * (i + 1) / segs;
                const glm::vec3 p0 = c + (u * std::cos(t0) + v * std::sin(t0)) * r, p1 = c + (u * std::cos(t1) + v * std::sin(t1)) * r;
                if (end) tri(c, p0, p1, n, n, n, color, glow);
                else tri(c, p1, p0, n, n, n, color, glow);
            }
        }
    }
}

void DecorBuilder::capsule(const glm::vec3& a, const glm::vec3& b, float r, int color, int segs, bool glow) {
    taper(a, b, r, r, segs, color, glow, false);
    for (const glm::vec3& c : {a, b}) sphereM(glm::translate(glm::mat4(1.0f), c) * glm::scale(glm::mat4(1.0f), glm::vec3(r)), color, glow, std::max(3, segs / 2), segs);
}
