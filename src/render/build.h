#pragma once
#include <string>
#include <vector>

#include "materials.h"
#include "mesh.h"

struct Mat {
    uint8_t layer = M_PLAIN;
    glm::vec3 tint{1};       // as you would pick it on a screen
    float metal = 0, glow = 0;
    float scale = 1.0f;      // metres per texture repeat; 0 = stretch once over each face
    Mat() = default;
    Mat(uint8_t l, glm::vec3 t = glm::vec3(1), float m = 0, float s = 1, float g = 0) : layer(l), tint(t), metal(m), glow(g), scale(s) {}
    Mat fit() const { Mat r = *this; r.scale = 0; return r; }
    Mat dim(float k) const { Mat r = *this; r.tint *= k; return r; }
};
inline Mat Glow(glm::vec3 c, float g = 3.0f) { return Mat(M_PLAIN, c, 0, 1, g); }

struct OrientedBox { glm::vec3 c, h; glm::mat3 rot; };

// Builds textured geometry, and collision next to it. Used for the maps (once) and for everything that moves (every frame).
class Builder {
public:
    explicit Builder(MeshData* out) : m_(out) {}
    glm::mat4 xf{1.0f};
    bool worldUv = false;      // texture coordinates come from world positions (walls, floors)
    int roomA = -1, roomB = -1;
    bool tag = false;          // remember which room every triangle belongs to
    bool fine = false;         // small things: only drawn from close by
    bool mains = false;        // glowing parts of lamps: they go out with the power
    uint32_t tagNow() const { return (uint32_t)(uint16_t)(roomA | (fine && roomA >= 0 ? 0x4000 : 0)) | ((uint32_t)(uint16_t)roomB << 16); }
    std::vector<uint32_t> solidTag, blendTag;
    // collision
    std::vector<glm::vec3> cpos;
    std::vector<uint32_t> cidx;
    std::vector<OrientedBox> cboxes;

    struct Scope { Builder& b; glm::mat4 old; ~Scope() { b.xf = old; } };
    Scope at(const glm::vec3& p, float yaw = 0, float pitch = 0, float roll = 0);
    Scope with(const glm::mat4& m) { Scope s{*this, xf}; xf = xf * m; return s; }

    void tri(const glm::vec3 p[3], const glm::vec3 n[3], const glm::vec2 uv[3], const Mat& m);
    void quad(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d, const Mat& m);   // counter-clockwise from the front
    void box(const glm::vec3& c, const glm::vec3& half, const Mat& m, float bevel = 0.012f, bool collide = false);
    void solid(const glm::vec3& c, const glm::vec3& half, const Mat& m, float bevel = 0.012f) { box(c, half, m, bevel, true); }
    void cyl(const glm::vec3& a, const glm::vec3& b, float ra, float rb, int segs, const Mat& m, bool caps = true);
    void lathe(const glm::vec3& base, const std::vector<glm::vec2>& profile, int segs, const Mat& m);   // (radius, height), bottom to top
    void sphere(const glm::vec3& c, const glm::vec3& r, const Mat& m, int lat = 8, int lon = 12);
    void tube(const std::vector<glm::vec3>& path, float r, int segs, const Mat& m, bool smooth = true);
    void torus(const glm::vec3& c, const glm::vec3& axis, float R, float r, int segs, int sides, const Mat& m, float arc = 6.2831853f);
    void gem(const glm::vec3& c, float r, float h, int sides, const Mat& m);
    void rock(const glm::vec3& c, const glm::vec3& r, uint32_t seed, const Mat& m, int detail = 1);
    // blended layers. flags: 1 additive, 2 unlit, 4 shiny. glow brightens unlit ones.
    void decal(const glm::vec3& c, const glm::vec3& n, const glm::vec3& up, float w, float h, int layer, const glm::vec3& col = glm::vec3(1), float alpha = 1, int flags = 0, float glow = 0);
    void decalQuad(const glm::vec3 p[4], int layer, const glm::vec3& col, float alpha, int flags, float glow = 0, glm::vec4 uv = glm::vec4(0, 0, 1, 1));   // p: bottom left, bottom right, top right, top left
    void billboard(const glm::vec3& c, const glm::vec3& eye, float size, int layer, const glm::vec3& col, float alpha, int flags);
    static float textWidth(const std::string& s, float height);
    // centred on c when align is 0, starting there when 1; `height` = capital letter height
    void text(const std::string& s, const glm::vec3& c, const glm::vec3& right, const glm::vec3& up, float height, const glm::vec3& col, float glow = 0, int align = 0, bool lit = false);

    void cbox(const glm::vec3& c, const glm::vec3& half);
    void cquad(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d);
    MeshData& mesh() { return *m_; }

private:
    uint32_t vert(const glm::vec3& p, const glm::vec3& n, const glm::vec2& uv, const Mat& m);
    void idx(uint32_t a, uint32_t b, uint32_t c);
    glm::vec2 project(const glm::vec3& local, const glm::vec3& n, const Mat& m) const;
    MeshData* m_;
};
