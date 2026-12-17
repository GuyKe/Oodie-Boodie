#include "decor.h"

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
};
constexpr int kSwatch = 32, kGrid = 4;

glm::vec2 swatchUv(int color) {
    color = color < 0 ? 0 : (color >= DC_COUNT ? DC_COUNT - 1 : color);
    return {((color % kGrid) + 0.5f) / kGrid, ((color / kGrid) + 0.5f) / kGrid};
}
}  // namespace

GltfImage decorPaletteImage() {
    GltfImage img;
    img.width = img.height = kSwatch * kGrid;
    img.rgba.resize((size_t)img.width * img.height * 4);
    for (int y = 0; y < img.height; ++y)
        for (int x = 0; x < img.width; ++x) {
            const Rgb& c = kPalette[(y / kSwatch) * kGrid + (x / kSwatch)];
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
