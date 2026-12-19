#include "map_build.h"

#include <algorithm>
#include <cmath>
#include <array>
#include <functional>
#include <map>
#include <set>

namespace {
constexpr float kPi = 3.14159265f;
constexpr float kCutX = 40.3f;          // everything east of this in the cave arm is removed
constexpr float kTunnelX0 = 39.8f, kTunnelZ0 = -12.7f, kFloor0 = 0.65f, kFloor1 = 1.55f;
constexpr float kTunnelLen = 46.0f, kTunnelWidth = 3.2f, kTunnelHeight = 4.4f;
constexpr float kCourtR = 15.0f, kTunnel2Len = 9.0f, kRoom2R = 9.5f;

float smooth(float a, float b, float x) {
    float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

MapLayout makeLayout() {
    MapLayout l;
    l.spawn = {-1.0f, 0.0f, 3.0f};  // at the edge of the light, as if you had just fallen in
    l.shaftCenter = {4.0f, -0.2f, 3.0f};
    l.tunnelStart = {kTunnelX0, kFloor0, kTunnelZ0};
    l.tunnelEnd = {kTunnelX0 + kTunnelLen, kFloor1, kTunnelZ0};
    l.courtCenter = {l.tunnelEnd.x + 14.2f, kFloor1, kTunnelZ0};
    l.snappySpot = {l.tunnelEnd.x + 9.0f, kFloor1, kTunnelZ0};
    l.tunnel2Start = {l.courtCenter.x + kCourtR - 0.6f, kFloor1, kTunnelZ0};
    l.tunnel2End = {l.tunnel2Start.x + kTunnel2Len, kFloor1, kTunnelZ0};
    l.room2Center = {l.tunnel2End.x + kRoom2R - 0.2f, kFloor1, kTunnelZ0};
    l.room2Radius = kRoom2R;
    l.snappy2Spot = {l.room2Center.x + 3.0f, kFloor1, kTunnelZ0};
    l.tunnel3Start = {l.room2Center.x + kRoom2R - 0.6f, kFloor1, kTunnelZ0};
    l.tunnel3End = {l.tunnel3Start.x + 6.0f, kFloor1, kTunnelZ0};
    // rooms 3..9 (indices 0..6) along the tunnel's z, each joined to the next by a 6-long corridor
    {
        const float W[MapLayout::kRuinRooms] = {18, 18, 14, 22, 28, 24, 16, 26, 24};
        const float HZ[MapLayout::kRuinRooms] = {7, 7, 6, 8, 10, 9, 6, 10, 9};
        const float T[MapLayout::kRuinRooms] = {6.5f, 6.5f, 6.5f, 8.0f, 9.0f, 11.0f, 7.0f, 8.0f, 12.0f};
        float x = l.tunnel3End.x;
        for (int i = 0; i < MapLayout::kRuinRooms; ++i) {
            l.ruinMin[i] = {x, kFloor1, kTunnelZ0 - HZ[i]};
            l.ruinMax[i] = {x + W[i], kFloor1 + T[i], kTunnelZ0 + HZ[i]};
            x += W[i] + 6.0f;
        }
    }
    l.arenaCenter = {200.0f, 0.0f, 60.0f};  // far from the ruins
    l.arenaHalf = {12.0f, 4.5f, 9.0f};
    l.bossCenter = {200.0f, 0.0f, 140.0f};
    l.bossHalf = {22.0f, 7.5f, 16.0f};
    return l;
}

// Tileable value-noise texture: mean colour with brightness variation.
GltfImage noiseImage(int size, glm::vec3 mean, float variation, uint32_t seed) {
    auto hash = [&](int x, int y, int cell) {
        uint32_t h = (uint32_t)(((x % cell) + cell) % cell) * 374761393u + (uint32_t)(((y % cell) + cell) % cell) * 668265263u + seed * 2246822519u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return ((h ^ (h >> 16)) & 0xffff) / 65535.0f;
    };
    GltfImage img;
    img.width = img.height = size;
    img.rgba.resize((size_t)size * size * 4);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            float v = 0, amp = 0.5f, total = 0;
            for (int cell = 4; cell <= size / 2; cell *= 2, amp *= 0.55f) {
                float fx = (float)x / size * cell, fy = (float)y / size * cell;
                int ix = (int)fx, iy = (int)fy;
                float tx = fx - ix, ty = fy - iy;
                tx = tx * tx * (3 - 2 * tx);
                ty = ty * ty * (3 - 2 * ty);
                float a = hash(ix, iy, cell), b = hash(ix + 1, iy, cell), c = hash(ix, iy + 1, cell), d = hash(ix + 1, iy + 1, cell);
                v += amp * (a + (b - a) * tx + (c - a) * ty + (a - b - c + d) * tx * ty);
                total += amp;
            }
            v = v / total - 0.5f;
            glm::vec3 col = glm::clamp(mean * (1.0f + variation * 2.0f * v), 0.0f, 1.0f);
            uint8_t* p = &img.rgba[((size_t)y * size + x) * 4];
            p[0] = (uint8_t)(col.r * 255.0f + 0.5f);
            p[1] = (uint8_t)(col.g * 255.0f + 0.5f);
            p[2] = (uint8_t)(col.b * 255.0f + 0.5f);
            p[3] = 255;
        }
    return img;
}

// Tileable fractal value noise in 0..1 (x, y in 0..size).
float fbm(int x, int y, int size, int firstCell, uint32_t seed, float gain = 0.55f) {
    auto hash = [&](int ix, int iy, int cell) {
        uint32_t h = (uint32_t)(((ix % cell) + cell) % cell) * 374761393u + (uint32_t)(((iy % cell) + cell) % cell) * 668265263u + seed * 2246822519u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return ((h ^ (h >> 16)) & 0xffff) / 65535.0f;
    };
    float v = 0, amp = 0.5f, total = 0;
    for (int cell = firstCell; cell <= size / 2; cell *= 2, amp *= gain) {
        float fx = (float)x / size * cell, fy = (float)y / size * cell;
        int ix = (int)fx, iy = (int)fy;
        float tx = fx - ix, ty = fy - iy;
        tx = tx * tx * (3 - 2 * tx);
        ty = ty * ty * (3 - 2 * ty);
        float a = hash(ix, iy, cell), b = hash(ix + 1, iy, cell), c = hash(ix, iy + 1, cell), d = hash(ix + 1, iy + 1, cell);
        v += amp * (a + (b - a) * tx + (c - a) * ty + (a - b - c + d) * tx * ty);
        total += amp;
    }
    return v / total;
}

// Dark cave rock: blotchy grey-brown with a net of darker cracks. Tiles seamlessly.
GltfImage rockImage(int size) {
    GltfImage img;
    img.width = img.height = size;
    img.rgba.resize((size_t)size * size * 4);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            float v = fbm(x, y, size, 4, 31);
            float grain = fbm(x, y, size, 32, 47, 0.8f);
            float ridge = 1.0f - std::fabs(2.0f * fbm(x, y, size, 4, 59, 0.5f) - 1.0f);
            float crack = smooth(0.90f, 0.985f, ridge);
            float shade = (0.45f + 1.1f * v) * (0.85f + 0.3f * grain) * (1.0f - 0.65f * crack);
            glm::vec3 col = glm::clamp(glm::vec3(0.30f, 0.275f, 0.25f) * shade, 0.0f, 1.0f);
            uint8_t* p = &img.rgba[((size_t)y * size + x) * 4];
            p[0] = (uint8_t)(col.r * 255.0f + 0.5f);
            p[1] = (uint8_t)(col.g * 255.0f + 0.5f);
            p[2] = (uint8_t)(col.b * 255.0f + 0.5f);
            p[3] = 255;
        }
    return img;
}

// Grey stone bricks with mortar lines (the training room). One tile = 4 bricks wide, 8 rows tall.
GltfImage brickImage(int size) {
    GltfImage img;
    img.width = img.height = size;
    img.rgba.resize((size_t)size * size * 4);
    const int rowH = size / 8, brickW = size / 4, mortar = std::max(2, size / 64);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            int row = y / rowH;
            int xo = (x + (row % 2) * brickW / 2) % size;
            int brickCol = xo / brickW;
            bool inMortar = (y % rowH) < mortar || (xo % brickW) < mortar;
            uint32_t h = (uint32_t)(row * 7 + brickCol * 13 + 5) * 2654435761u;
            float tone = 0.78f + 0.4f * ((h >> 8) & 0xff) / 255.0f;
            float grain = fbm(x, y, size, 8, 71, 0.7f);
            float v = inMortar ? 0.16f + 0.08f * grain : 0.30f * tone * (0.8f + 0.4f * grain);
            glm::vec3 col = glm::clamp(glm::vec3(v * 1.0f, v * 0.98f, v * 0.96f), 0.0f, 1.0f);
            uint8_t* p = &img.rgba[((size_t)y * size + x) * 4];
            p[0] = (uint8_t)(col.r * 255.0f + 0.5f);
            p[1] = (uint8_t)(col.g * 255.0f + 0.5f);
            p[2] = (uint8_t)(col.b * 255.0f + 0.5f);
            p[3] = 255;
        }
    return img;
}

void addNoiseMaterial(GltfStaticModel& m, const char* name, glm::vec3 mean, float variation, uint32_t seed) {
    m.images.push_back(noiseImage(128, mean, variation, seed));
    GltfMaterial mat;
    mat.name = name;
    mat.baseColorImage = (int)m.images.size() - 1;
    mat.doubleSided = true;
    m.materials.push_back(mat);
}

int materialImage(const GltfStaticModel& m, const char* name);
int materialIndex(const GltfStaticModel& m, const char* name) {
    for (size_t i = 0; i < m.materials.size(); ++i)
        if (m.materials[i].name == name) return (int)i;
    return 0;
}

int materialImage(const GltfStaticModel& m, const char* name) { return m.materials[materialIndex(m, name)].baseColorImage; }

struct MeshOut {
    std::vector<StaticVertex> v;
    std::vector<uint32_t> idx;
};

void addPrimitive(GltfStaticModel& m, MeshOut& mo, const char* material, bool collide) {
    if (mo.idx.empty()) return;
    uint32_t base = (uint32_t)m.vertices.size();
    GltfPrimitive p;
    p.materialName = material;
    p.material = materialIndex(m, material);
    p.firstIndex = (uint32_t)m.indices.size();
    p.indexCount = (uint32_t)mo.idx.size();
    p.collide = collide;
    m.vertices.insert(m.vertices.end(), mo.v.begin(), mo.v.end());
    for (uint32_t i : mo.idx) m.indices.push_back(base + i);
    m.primitives.push_back(p);
}

// Fills in smooth normals (pointing toward `inside` for the surfaces we see from within) for a grid mesh.
void gridNormals(MeshOut& mo, int cols, int rows, const std::vector<glm::vec3>& inside) {
    // vertex (r, c) = r * cols + c ; r along the tunnel, c around
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c) {
            auto P = [&](int rr, int cc) { return mo.v[std::clamp(rr, 0, rows - 1) * cols + (cc + cols) % cols].pos; };
            glm::vec3 dc = P(r, c + 1) - P(r, c - 1), dr = P(r + 1, c) - P(r - 1, c);
            glm::vec3 n = glm::cross(dc, dr);
            float l = glm::length(n);
            n = l > 1e-8f ? n / l : glm::vec3(0, 1, 0);
            if (glm::dot(n, inside[r] - mo.v[r * cols + c].pos) < 0) n = -n;
            mo.v[r * cols + c].normal = n;
        }
}
void gridIndices(MeshOut& mo, int cols, int rows) {
    for (int r = 0; r + 1 < rows; ++r)
        for (int c = 0; c + 1 < cols; ++c) {
            uint32_t a = r * cols + c, b = a + 1, d = a + cols, e = d + 1;
            mo.idx.insert(mo.idx.end(), {a, b, d, b, e, d});
        }
}

// Where a tunnel enters a dome wall: an ellipse in the wall (z across, y up) that the dome must leave open.
struct Mouth {
    float angle, z, floorY, halfWidth, height;
};
// A tunnel along `centre(s)`, s0..s1. If `seal` (the ragged boundary of a cut in the cave rock) is given, the first ring is
// exactly that loop and the shape eases into the round tunnel, so no gap is left between rock and tunnel.
struct TubeRings {
    std::vector<glm::vec3> first, last;
};
TubeRings addTube(GltfStaticModel& model, const std::function<glm::vec3(float)>& centre, float s0, float s1, int rows, float startFlare, float endFlare,
             float flareLen, const std::vector<glm::vec3>* seal, const char* material) {
    const int N = seal ? (int)seal->size() : 28;
    std::vector<float> theta(N);
    if (seal) {
        glm::vec3 lo(1e9f), hi(-1e9f);
        for (const glm::vec3& p : *seal) { lo = glm::min(lo, p); hi = glm::max(hi, p); }
        // the ring's parameter runs with the arc length of the outline, so it is monotone however ragged the outline is
        float total = 0;
        for (int j = 0; j < N; ++j) total += glm::distance((*seal)[j], (*seal)[(j + 1) % N]);
        float acc = 0;
        for (int j = 0; j < N; ++j) {
            theta[j] = 2 * kPi * acc / std::max(total, 1e-4f);
            acc += glm::distance((*seal)[j], (*seal)[(j + 1) % N]);
        }
    } else {
        for (int j = 0; j < N; ++j) theta[j] = 2 * kPi * j / N;
    }
    MeshOut mo;
    std::vector<glm::vec3> centers;
    for (int r = 0; r < rows; ++r) {
        const float s = s0 + (s1 - s0) * r / (rows - 1);
        const glm::vec3 c = centre(s), t = glm::normalize(centre(s + 0.3f) - centre(std::max(s - 0.3f, s0)));
        const glm::vec3 side = glm::normalize(glm::vec3(t.z, 0, -t.x));
        const float flare = 1.0f + startFlare * (1.0f - smooth(s0, s0 + flareLen, s)) + endFlare * smooth(s1 - flareLen, s1, s);
        const float morph = seal ? smooth(s0, s0 + 7.0f, s) : 1.0f;
        centers.push_back(c + glm::vec3(0, kTunnelHeight * 0.4f, 0));
        for (int j = 0; j <= N; ++j) {
            const float th = theta[j % N];
            const float u = std::cos(th), v = std::max(std::sin(th), -0.82f);
            const float noise = 0.07f * (0.5f * std::sin(0.9f * s + 2 * th) + 0.5f * std::sin(0.37f * s - 3 * th + 1.3f));
            const float k = flare * (1.0f + noise);
            glm::vec3 p = c + side * (kTunnelWidth * u * k) +
                          glm::vec3(0, (v + 0.82f) / 1.82f * kTunnelHeight * (flare > 1.0f ? 1.0f + (flare - 1.0f) * 0.5f : 1.0f) * (1.0f + noise), 0);
            if (seal) p = glm::mix((*seal)[j % N], p, morph);
            StaticVertex sv;
            sv.pos = p;
            sv.normal = {0, 1, 0};
            sv.uv = {s / 6.0f, 3.0f * j / N};
            mo.v.push_back(sv);
        }
    }
    gridNormals(mo, N + 1, rows, centers);
    gridIndices(mo, N + 1, rows);
    TubeRings rings;
    for (int j = 0; j < N; ++j) {
        rings.first.push_back(mo.v[j].pos);
        rings.last.push_back(mo.v[(rows - 1) * (N + 1) + j].pos);
    }
    addPrimitive(model, mo, material, true);
    return rings;
}

void addDisc(GltfStaticModel& model, const glm::vec3& C, float R, const char* material) {
    MeshOut fl;
    const int rings = 6, segs = 48;
    fl.v.push_back({C, {0, 1, 0}, {C.x / 4, C.z / 4}});
    for (int r = 1; r <= rings; ++r)
        for (int j = 0; j < segs; ++j) {
            float a = 2 * kPi * j / segs, rr = R * r / rings;
            glm::vec3 p = C + glm::vec3(std::cos(a) * rr, 0, std::sin(a) * rr);
            fl.v.push_back({p, {0, 1, 0}, {p.x / 4, p.z / 4}});
        }
    for (int j = 0; j < segs; ++j) fl.idx.insert(fl.idx.end(), {0, 1 + (uint32_t)((j + 1) % segs), 1 + (uint32_t)j});
    for (int r = 1; r < rings; ++r)
        for (int j = 0; j < segs; ++j) {
            uint32_t a = 1 + (r - 1) * segs + j, b = 1 + (r - 1) * segs + (j + 1) % segs, c = a + segs, d = b + segs;
            fl.idx.insert(fl.idx.end(), {a, b, c, b, d, c});
        }
    addPrimitive(model, fl, material, true);
}

// The outline of an opening in a dome wall, as the ring of vertices that were pulled onto the mouth's ellipse.
using MouthLoop = std::vector<glm::vec3>;
float mouthRho(const Mouth& m, const glm::vec3& p) {
    const float w = (p.z - m.z) / m.halfWidth, h = (p.y - m.floorY - 0.4505f * m.height) / (0.5495f * m.height);
    return std::sqrt(w * w + h * h);
}
// An enclosed cavern: a lumpy dome over a round floor, open only where tunnels come in. A quad is dropped only when all four
// corners lie inside a mouth; the corners of the quads that remain are pulled onto the mouth's ellipse, so the opening is a
// clean loop (returned per mouth) that a tunnel can be joined to without leaving slivers.
std::vector<MouthLoop> addDome(GltfStaticModel& model, const glm::vec3& C, float R, float H, const std::vector<Mouth>& mouths, const char* material) {
    MeshOut rim;
    const int segs = 144, levels = 36;
    std::vector<glm::vec3> inside;
    for (int r = 0; r <= levels; ++r) {
        float phi = 0.5f * kPi * r / levels;
        for (int j = 0; j <= segs; ++j) {
            float a = 2 * kPi * (j % segs) / segs;
            float n = 0.5f * std::sin(a * 7 + 1.0f + phi * 3) + 0.5f * std::sin(a * 13 + 2.0f - phi * 5);
            float rad = (R + 0.3f) * std::pow(std::max(std::cos(phi), 0.0f), 0.85f) * (1.0f + 0.07f * n * std::sin(phi * 2.0f));
            glm::vec3 p = C + glm::vec3(std::cos(a) * rad, -0.6f + (H + 0.6f) * std::sin(phi) + 0.5f * n * std::sin(phi * 2.0f), std::sin(a) * rad);
            rim.v.push_back({p, {0, 1, 0}, {a * R / 6.0f, phi * 3.0f}});
        }
        inside.push_back(C + glm::vec3(0, 3, 0));
    }
    const int cols = segs + 1;
    auto vertexInMouth = [&](const Mouth& m, uint32_t vi) {
        const glm::vec3& p = rim.v[vi].pos;
        return std::fabs(std::remainder(std::atan2(p.z - C.z, p.x - C.x) - m.angle, 2 * kPi)) <= kPi * 0.5f && mouthRho(m, p) < 1.0f;
    };
    // which quads go; which vertices touch a dropped quad
    std::vector<bool> dropped(levels * segs, false);
    std::vector<std::vector<bool>> edge(mouths.size(), std::vector<bool>((levels + 1) * cols, false));
    for (int r = 0; r < levels; ++r)
        for (int j = 0; j < segs; ++j) {
            const uint32_t q[4] = {(uint32_t)(r * cols + j), (uint32_t)(r * cols + j + 1), (uint32_t)((r + 1) * cols + j), (uint32_t)((r + 1) * cols + j + 1)};
            for (size_t mi = 0; mi < mouths.size(); ++mi) {
                if (vertexInMouth(mouths[mi], q[0]) && vertexInMouth(mouths[mi], q[1]) && vertexInMouth(mouths[mi], q[2]) && vertexInMouth(mouths[mi], q[3])) {
                    dropped[r * segs + j] = true;
                    for (uint32_t v : q) edge[mi][v] = true;
                }
            }
        }
    // pull the remaining corners that lie inside a mouth onto its ellipse
    std::vector<MouthLoop> loops(mouths.size());
    std::vector<std::vector<uint32_t>> loopIdx(mouths.size());
    std::vector<bool> moved((levels + 1) * cols, false);
    for (int r = 0; r < levels; ++r)
        for (int j = 0; j < segs; ++j) {
            if (dropped[r * segs + j]) continue;
            const uint32_t q[4] = {(uint32_t)(r * cols + j), (uint32_t)(r * cols + j + 1), (uint32_t)((r + 1) * cols + j), (uint32_t)((r + 1) * cols + j + 1)};
            for (uint32_t v : q)
                for (size_t mi = 0; mi < mouths.size(); ++mi)
                    if (!moved[v] && vertexInMouth(mouths[mi], v)) {
                        const Mouth& m = mouths[mi];
                        glm::vec3& p = rim.v[v].pos;
                        const float cy = m.floorY + 0.4505f * m.height, rho = std::max(mouthRho(m, p), 1e-3f);
                        p.z = m.z + (p.z - m.z) / rho;
                        p.y = cy + (p.y - cy) / rho;
                        moved[v] = true;
                        if (edge[mi][v]) loopIdx[mi].push_back(v);
                    }
        }
    for (size_t mi = 0; mi < mouths.size(); ++mi) {
        // vertices shared by the seam column (j = 0 and j = segs) are the same point: keep each position once
        for (uint32_t v : loopIdx[mi]) {
            bool dup = false;
            for (const glm::vec3& q : loops[mi]) dup |= glm::distance(q, rim.v[v].pos) < 1e-4f;
            if (!dup) loops[mi].push_back(rim.v[v].pos);
        }
    }
    gridNormals(rim, cols, levels + 1, inside);
    for (int r = 0; r < levels; ++r)
        for (int j = 0; j < segs; ++j) {
            if (dropped[r * segs + j]) continue;
            uint32_t q0 = r * cols + j, q1 = q0 + 1, q2 = q0 + cols, q3 = q2 + 1;
            rim.idx.insert(rim.idx.end(), {q0, q1, q2, q1, q3, q2});
        }
    addPrimitive(model, rim, material, true);
    return loops;
}

// A sleeve that joins a tunnel's end ring to the opening in a dome wall. `west` is the ring (or loop) with the smaller x;
// both are resampled by angle around the mouth's centre, so their different shapes and sizes don't matter.
void addCollar(GltfStaticModel& model, const std::vector<glm::vec3>& west, const std::vector<glm::vec3>& east, const Mouth& m, const char* material) {
    if (west.size() < 3 || east.size() < 3) return;
    const float cy = m.floorY + 0.4505f * m.height, hh = 0.5495f * m.height;
    auto theta = [&](const glm::vec3& p) { return std::atan2((p.y - cy) / hh, -(p.z - m.z) / m.halfWidth); };
    // sample both outlines at every vertex angle of either one, so no corner of the dome's opening gets cut
    std::vector<float> ts;
    for (const glm::vec3& p : west) ts.push_back(theta(p));
    for (const glm::vec3& p : east) ts.push_back(theta(p));
    std::sort(ts.begin(), ts.end());
    ts.erase(std::unique(ts.begin(), ts.end(), [](float a, float b) { return b - a < 1e-5f; }), ts.end());
    const int M = (int)ts.size();
    auto resample = [&](std::vector<glm::vec3> pts) {
        std::sort(pts.begin(), pts.end(), [&](const glm::vec3& a, const glm::vec3& b) { return theta(a) < theta(b); });
        std::vector<glm::vec3> out(M);
        const int n = (int)pts.size();
        for (int i = 0; i < M; ++i) {
            const float t = ts[i];
            int hi = 0;
            while (hi < n && theta(pts[hi]) < t) ++hi;
            const glm::vec3 &b = pts[hi % n], &a = pts[(hi + n - 1) % n];
            float ta = theta(a), tb = theta(b);
            if (hi == 0) ta -= 2 * kPi;
            if (hi >= n) tb += 2 * kPi;
            const float f = tb - ta > 1e-6f ? std::clamp((t - ta) / (tb - ta), 0.0f, 1.0f) : 0.0f;
            out[i] = glm::mix(a, b, f);
        }
        return out;
    };
    const std::vector<glm::vec3> A = resample(west), B = resample(east);
    MeshOut mo;
    std::vector<glm::vec3> centres;
    for (int r = 0; r < 2; ++r) {
        const std::vector<glm::vec3>& ring = r == 0 ? A : B;
        for (int j = 0; j <= M; ++j) {
            StaticVertex sv;
            sv.pos = ring[j % M];
            sv.normal = {0, 1, 0};
            sv.uv = {r * 0.5f, 3.0f * j / M};
            mo.v.push_back(sv);
        }
        glm::vec3 c(0.0f);
        for (const glm::vec3& q : ring) c += q;
        centres.push_back(glm::vec3(c.x / M, cy, m.z));
    }
    gridNormals(mo, M + 1, 2, centres);
    gridIndices(mo, M + 1, 2);
    addPrimitive(model, mo, material, true);
}

// One wall of a brick room: kind 0 = open (no wall), 1 = solid, 2 = with a square doorway of half width hw, height h
struct Door {
    int kind;       // 0 open (no wall), 1 solid, 2 doorway
    float c, hw, h; // doorway: centre along the wall, half width, height
};
struct WallSide {
    int kind;
    float hw, h;
};
void rquad(MeshOut& mo, glm::vec3 o, glm::vec3 du, glm::vec3 dv, glm::vec3 n) {  // UVs in 4-unit tiles
    if (glm::length(du) < 1e-4f || glm::length(dv) < 1e-4f) return;
    uint32_t b = (uint32_t)mo.v.size();
    float lu = glm::length(du) / 4.0f, lv = glm::length(dv) / 4.0f;
    mo.v.push_back({o, n, {0, 0}});
    mo.v.push_back({o + du, n, {lu, 0}});
    mo.v.push_back({o + dv, n, {0, lv}});
    mo.v.push_back({o + du + dv, n, {lu, lv}});
    mo.idx.insert(mo.idx.end(), {b, b + 1, b + 2, b + 1, b + 3, b + 2});
}
// An axis-aligned brick room (or corridor), faces inward. The doorway edges of neighbouring boxes coincide exactly, so
// nothing shows between them.
void addRuinBox(GltfStaticModel& model, glm::vec3 lo, glm::vec3 hi, WallSide west, WallSide east, float zc, const char* material) {
    MeshOut mo;
    const float W = hi.x - lo.x, D = hi.z - lo.z, T = hi.y - lo.y;
    rquad(mo, lo, {W, 0, 0}, {0, 0, D}, {0, 1, 0});                                   // floor
    rquad(mo, lo + glm::vec3(0, T, 0), {W, 0, 0}, {0, 0, D}, {0, -1, 0});             // ceiling
    rquad(mo, lo, {W, 0, 0}, {0, T, 0}, {0, 0, 1});                                   // wall at -z
    rquad(mo, lo + glm::vec3(0, 0, D), {W, 0, 0}, {0, T, 0}, {0, 0, -1});             // wall at +z
    for (int side = 0; side < 2; ++side) {
        const WallSide& w = side == 0 ? west : east;
        const float x = side == 0 ? lo.x : hi.x;
        const glm::vec3 n = side == 0 ? glm::vec3(1, 0, 0) : glm::vec3(-1, 0, 0);
        if (w.kind == 1) {
            rquad(mo, {x, lo.y, lo.z}, {0, 0, D}, {0, T, 0}, n);
        } else if (w.kind == 2) {
            const float z0 = zc - w.hw, z1 = zc + w.hw;
            rquad(mo, {x, lo.y, lo.z}, {0, 0, z0 - lo.z}, {0, T, 0}, n);          // left of the door
            rquad(mo, {x, lo.y, z1}, {0, 0, hi.z - z1}, {0, T, 0}, n);            // right of the door
            rquad(mo, {x, lo.y + w.h, z0}, {0, 0, z1 - z0}, {0, T - w.h, 0}, n);  // over the door
        }
    }
    addPrimitive(model, mo, material, true);
}
// A box room with a wall (or doorway, or nothing) on each of its four sides: -x, +x, -z, +z. Faces point inward.
void addBoxD(GltfStaticModel& model, glm::vec3 lo, glm::vec3 hi, const Door d[4], const char* material, bool floorAndCeiling = true) {
    MeshOut mo;
    const float W = hi.x - lo.x, D = hi.z - lo.z, T = hi.y - lo.y;
    if (floorAndCeiling) {
        rquad(mo, lo, {W, 0, 0}, {0, 0, D}, {0, 1, 0});
        rquad(mo, lo + glm::vec3(0, T, 0), {W, 0, 0}, {0, 0, D}, {0, -1, 0});
    }
    for (int w = 0; w < 4; ++w) {
        const Door& dr = d[w];
        if (dr.kind == 0) continue;
        const bool xWall = w < 2;                     // a wall at constant x, running along z
        const float fixed = xWall ? (w == 0 ? lo.x : hi.x) : (w == 2 ? lo.z : hi.z);
        const float a0 = xWall ? lo.z : lo.x, a1 = xWall ? hi.z : hi.x;   // extent along the wall
        const glm::vec3 n = xWall ? glm::vec3(w == 0 ? 1.0f : -1.0f, 0, 0) : glm::vec3(0, 0, w == 2 ? 1.0f : -1.0f);
        auto seg = [&](float s0, float s1, float y0, float h) {   // a quad along the wall from s0..s1 at height y0..y0+h
            if (s1 - s0 < 1e-4f || h < 1e-4f) return;
            const glm::vec3 o = xWall ? glm::vec3(fixed, y0, s0) : glm::vec3(s0, y0, fixed);
            const glm::vec3 du = xWall ? glm::vec3(0, 0, s1 - s0) : glm::vec3(s1 - s0, 0, 0);
            // winding: rquad's normal is du x dv; flip the quad when needed so it faces n
            if (glm::dot(glm::cross(du, glm::vec3(0, h, 0)), n) >= 0) rquad(mo, o, du, {0, h, 0}, n);
            else rquad(mo, o + du, -du, {0, h, 0}, n);
        };
        if (dr.kind == 1) seg(a0, a1, lo.y, T);
        else {
            seg(a0, dr.c - dr.hw, lo.y, T);
            seg(dr.c + dr.hw, a1, lo.y, T);
            seg(dr.c - dr.hw, dr.c + dr.hw, lo.y + dr.h, T - dr.h);
        }
    }
    addPrimitive(model, mo, material, true);
}
}  // namespace

const LobbyLayout& lobbyLayout() {
    static const LobbyLayout l = [] {
        LobbyLayout r;
        r.min[0] = {290, 0, -10}; r.max[0] = {310, 9, 10};
        r.min[1] = {273, 0, -6};  r.max[1] = {286, 6, 6};
        r.min[2] = {314, 0, -9};  r.max[2] = {334, 8, 9};
        r.min[3] = {291, 0, -28}; r.max[3] = {309, 7, -14};
        r.spawn = {300, 0, 0};
        return r;
    }();
    return l;
}

glm::vec3 tunnelCentre(float ss) {
    float ramp = smooth(0, 10, ss) * (1.0f - smooth(kTunnelLen - 14, kTunnelLen - 4, ss));
    return glm::vec3(kTunnelX0 + ss, kFloor0 + (kFloor1 - kFloor0) * smooth(0, kTunnelLen, ss), kTunnelZ0 + 5.5f * std::sin(ss * 0.11f) * ramp);
}
glm::vec3 tunnelPoint(float s) { return tunnelCentre(s * kTunnelLen) * kMapScale; }

const MapLayout& authoringLayout() {
    static const MapLayout l = makeLayout();
    return l;
}

const MapLayout& mapLayout() {
    static const MapLayout l = [] {
        MapLayout a = makeLayout();
        const float k = kMapScale;
        a.spawn *= k;
        a.shaftCenter *= k;
        a.shaftTop *= k;
        a.shaftRadius *= k;
        a.poolRadius *= k;
        a.tunnelStart *= k;
        a.tunnelEnd *= k;
        a.courtCenter *= k;
        a.courtRadius *= k;
        a.snappySpot *= k;
        a.tunnel2Start *= k;
        a.tunnel2End *= k;
        a.room2Center *= k;
        a.room2Radius *= k;
        a.snappy2Spot *= k;
        a.arenaCenter *= k;
        a.tunnel3Start *= k;
        a.tunnel3End *= k;
        for (int i = 0; i < MapLayout::kRuinRooms; ++i) {
            a.ruinMin[i] *= k;
            a.ruinMax[i] *= k;
        }
        a.doorHalfW *= k;
        a.doorH *= k;
        a.arenaHalf *= k;
        a.bossCenter *= k;
        a.bossHalf *= k;
        return a;
    }();
    return l;
}

void finishMap(GltfStaticModel& model) {
    const MapLayout& L = authoringLayout();
    // --- scenery that is only drawn
    for (GltfPrimitive& p : model.primitives)
        if (p.materialName == "Flowers" || p.materialName == "Grass") p.collide = false;

    // --- cut the dead end of the east arm (cave rock only)
    const size_t originalPrims = model.primitives.size();
    std::vector<uint32_t> newIdx;
    newIdx.reserve(model.indices.size());
    for (size_t pi = 0; pi < originalPrims; ++pi) {
        GltfPrimitive& p = model.primitives[pi];
        uint32_t first = (uint32_t)newIdx.size();
        for (uint32_t i = p.firstIndex; i < p.firstIndex + p.indexCount; i += 3) {
            glm::vec3 c = (model.vertices[model.indices[i]].pos + model.vertices[model.indices[i + 1]].pos + model.vertices[model.indices[i + 2]].pos) / 3.0f;
            if (p.collide && c.x > kCutX) continue;
            if (p.collide && c.y > 45.2f && glm::distance(glm::vec2(c.x, c.z), glm::vec2(L.shaftCenter.x, L.shaftCenter.z)) < 3.8f) continue;  // the hole in the chimney's cap
            newIdx.insert(newIdx.end(), {model.indices[i], model.indices[i + 1], model.indices[i + 2]});
        }
        p.firstIndex = first;
        p.indexCount = (uint32_t)newIdx.size() - first;
    }
    model.indices = newIdx;

    {   // the cave's own texture is a nearly black baked atlas: replace it with tiling dark rock (the shader maps it
        // from world space, so the atlas UVs do not matter) and use the same rock for the tunnel and the court
        for (GltfMaterial& gm : model.materials)
            if (gm.name == "FlowerRoom") {
                gm.name = "DarkRock";
                gm.baseColor = glm::vec4(1.0f);
                if (gm.baseColorImage < 0) {
                    model.images.push_back(GltfImage());
                    gm.baseColorImage = (int)model.images.size() - 1;
                }
                model.images[gm.baseColorImage] = rockImage(512);
            }
        for (GltfPrimitive& p : model.primitives)
            if (p.materialName == "FlowerRoom") p.materialName = "DarkRock";
        model.images.push_back(brickImage(256));
        GltfMaterial brick;
        brick.name = "StoneBrick";
        brick.baseColorImage = (int)model.images.size() - 1;
        brick.doubleSided = true;
        model.materials.push_back(brick);
    }
    addNoiseMaterial(model, "CourtGrass", {0.20f, 0.42f, 0.12f}, 0.5f, 11);

    // --- the first tunnel, sealed onto the ragged cut in the cave rock
    const Mouth westMouth{kPi, kTunnelZ0, kFloor1, 3.6f, 4.55f}, eastMouth{0.0f, kTunnelZ0, kFloor1, 3.6f, 4.55f};
    auto minX = [](const MouthLoop& l) { float x = 1e9f; for (const glm::vec3& p : l) x = std::min(x, p.x); return x; };
    auto maxX = [](const MouthLoop& l) { float x = -1e9f; for (const glm::vec3& p : l) x = std::max(x, p.x); return x; };
    const float kJoin = 0.05f;  // a tunnel ends this far outside the wall; a sleeve spans the rest
    const std::vector<MouthLoop> courtLoops = addDome(model, L.courtCenter, L.courtRadius, 18.0f, {westMouth, eastMouth}, "DarkRock");
    const std::vector<MouthLoop> room2Loops = addDome(model, L.room2Center, L.room2Radius, 13.0f, {westMouth, eastMouth}, "DarkRock");
    {
        // boundary loop of the cut: edges used by exactly one kept triangle, near the cut
        using Key = std::array<int, 3>;
        auto key = [](const glm::vec3& p) { return Key{(int)std::lround(p.x * 1000), (int)std::lround(p.y * 1000), (int)std::lround(p.z * 1000)}; };
        std::map<std::pair<Key, Key>, int> edges;
        std::map<Key, glm::vec3> where;
        for (size_t pi = 0; pi < originalPrims; ++pi) {
            const GltfPrimitive& p = model.primitives[pi];
            if (!p.collide) continue;
            for (uint32_t i = p.firstIndex; i < p.firstIndex + p.indexCount; i += 3)
                for (int e = 0; e < 3; ++e) {
                    const glm::vec3& A = model.vertices[model.indices[i + e]].pos;
                    const glm::vec3& B = model.vertices[model.indices[i + (e + 1) % 3]].pos;
                    Key ka = key(A), kb = key(B);
                    where[ka] = A;
                    where[kb] = B;
                    ++edges[ka < kb ? std::make_pair(ka, kb) : std::make_pair(kb, ka)];
                }
        }
        std::map<Key, glm::vec3> loop;
        for (const auto& e : edges)
            if (e.second == 1 && where[e.first.first].x > 36.0f && where[e.first.second].x > 36.0f) {
                loop[e.first.first] = where[e.first.first];
                loop[e.first.second] = where[e.first.second];
            }
        std::vector<glm::vec3> seal;
        {   // walk the boundary edges of the cut one after another (a ragged outline is not star-shaped, so sorting by angle
            // would cut chords across it and leave slivers)
            std::map<Key, std::vector<Key>> adj;
            for (const auto& e : edges)
                if (e.second == 1 && where[e.first.first].x > 36.0f && where[e.first.second].x > 36.0f) {
                    adj[e.first.first].push_back(e.first.second);
                    adj[e.first.second].push_back(e.first.first);
                }
            bool simple = !adj.empty();
            for (const auto& kv : adj) simple &= kv.second.size() == 2;
            std::vector<glm::vec3> chain;
            if (simple) {
                std::set<Key> seen;
                Key cur = adj.begin()->first, prev = cur;
                for (size_t guard = 0; guard <= adj.size(); ++guard) {
                    chain.push_back(where[cur]);
                    seen.insert(cur);
                    const std::vector<Key>& nb = adj[cur];
                    Key next = (nb[0] != prev && !seen.count(nb[0])) ? nb[0] : nb[1];
                    if (seen.count(next)) break;
                    prev = cur;
                    cur = next;
                }
                simple = chain.size() == adj.size();
            }
            if (simple && chain.size() >= 8) {
                glm::vec3 lo(1e9f), hi(-1e9f);
                for (const glm::vec3& q : chain) { lo = glm::min(lo, q); hi = glm::max(hi, q); }
                const float zc = 0.5f * (lo.z + hi.z), yc = 0.5f * (lo.y + hi.y);
                // counter-clockwise in the tube's (u = -z, v = y) plane
                float area = 0;
                for (size_t i = 0; i < chain.size(); ++i) {
                    const glm::vec3 &a = chain[i], &b = chain[(i + 1) % chain.size()];
                    area += (-(a.z - zc)) * (b.y - yc) - (-(b.z - zc)) * (a.y - yc);
                }
                if (area < 0) std::reverse(chain.begin(), chain.end());
                // start at the point that is furthest along +u (angle 0)
                size_t start = 0;
                for (size_t i = 0; i < chain.size(); ++i) if (-(chain[i].z - zc) > -(chain[start].z - zc)) start = i;
                std::rotate(chain.begin(), chain.begin() + start, chain.end());
                seal = chain;
            } else {
                for (const auto& kv : loop) seal.push_back(kv.second);
                if (seal.size() >= 8) {
                    glm::vec3 lo(1e9f), hi(-1e9f);
                    for (const glm::vec3& q : seal) { lo = glm::min(lo, q); hi = glm::max(hi, q); }
                    const float zc = 0.5f * (lo.z + hi.z), yc = 0.5f * (lo.y + hi.y), a = 0.5f * (hi.z - lo.z), b = 0.5f * (hi.y - lo.y);
                    std::sort(seal.begin(), seal.end(), [&](const glm::vec3& p, const glm::vec3& q) {
                        return std::atan2((p.y - yc) / b, -(p.z - zc) / a) < std::atan2((q.y - yc) / b, -(q.z - zc) / a);
                    });
                }
            }
        }
        const float sStart = seal.size() >= 8 ? seal[0].x - kTunnelX0 : 0.0f;
        const float sEnd = minX(courtLoops[0]) - kJoin - kTunnelX0;
        const TubeRings t1 = addTube(model, tunnelCentre, seal.size() >= 8 ? std::max(sStart, 0.05f) : 0.0f, sEnd, 140, seal.size() >= 8 ? 0.0f : 0.4f, 0.25f, 8.0f,
                                     seal.size() >= 8 ? &seal : nullptr, "DarkRock");
        addCollar(model, t1.last, courtLoops[0], westMouth, "DarkRock");
    }

    // --- the court: grass floor and an enclosed cavern with a roof, open at both tunnel mouths
    addDisc(model, L.courtCenter + glm::vec3(0, 0.04f, 0), L.courtRadius + 0.6f, "CourtGrass");
    {
        const glm::vec3 C = L.courtCenter;
        const float R = L.courtRadius;
        // copy of the grass patch (draw only), centred on the court
        const glm::vec2 patch(4.0f, 2.9f);
        const glm::vec3 shift(C.x - patch.x, C.y + 0.2f, C.z - patch.y);
        for (size_t pi = 0; pi < originalPrims; ++pi) {
            const GltfPrimitive src = model.primitives[pi];
            if (src.materialName != "Flowers" && src.materialName != "Grass") continue;
            MeshOut mo;
            std::map<uint32_t, uint32_t> remap;
            for (uint32_t i = src.firstIndex; i < src.firstIndex + src.indexCount; i += 3) {
                glm::vec3 c = (model.vertices[model.indices[i]].pos + model.vertices[model.indices[i + 1]].pos + model.vertices[model.indices[i + 2]].pos) / 3.0f;
                if (glm::distance(glm::vec2(c.x, c.z), patch) > R - 2.0f) continue;
                for (int k = 0; k < 3; ++k) {
                    uint32_t vi = model.indices[i + k];
                    auto it = remap.find(vi);
                    if (it == remap.end()) {
                        StaticVertex sv = model.vertices[vi];
                        sv.pos += shift;
                        it = remap.emplace(vi, (uint32_t)mo.v.size()).first;
                        mo.v.push_back(sv);
                    }
                    mo.idx.push_back(it->second);
                }
            }
            addPrimitive(model, mo, src.materialName.c_str(), false);
        }
    }

    // --- a very short second tunnel from the court to a plain room (no flowers)
    {
        const glm::vec3 t0 = L.tunnel2Start;
        const float sa = maxX(courtLoops[1]) + kJoin - t0.x, sb = minX(room2Loops[0]) - kJoin - t0.x;
        const TubeRings t2 = addTube(model, [t0](float s) { return t0 + glm::vec3(s, 0, 0); }, sa, sb, 40, 0.25f, 0.25f, 3.0f, nullptr, "DarkRock");
        addCollar(model, courtLoops[1], t2.first, eastMouth, "DarkRock");
        addCollar(model, t2.last, room2Loops[0], westMouth, "DarkRock");
        addDisc(model, L.room2Center + glm::vec3(0, 0.04f, 0), L.room2Radius + 0.6f, "CourtGrass");
    }

    // --- the ruins: a round tunnel from the second room into brick rooms joined by square corridors
    {
        const glm::vec3 t0 = L.tunnel3Start;
        const float s3 = maxX(room2Loops[1]) + kJoin - t0.x;
        const float tubeEnd = 6.0f - 0.4f;  // the round tunnel stops short of room 3's wall; a sleeve closes the rest
        const TubeRings t3 = addTube(model, [t0](float s) { return t0 + glm::vec3(s, 0, 0); }, s3, tubeEnd, 30, 0.25f, 0.0f, 3.0f, nullptr, "DarkRock");
        addCollar(model, room2Loops[1], t3.first, eastMouth, "DarkRock");
        {   // from the round end of the tunnel to the square doorway in the brick wall
            std::vector<glm::vec3> rect;
            const float x = t0.x + 6.0f, hw = 2.8f, y0 = kFloor1, y1 = kFloor1 + 3.9f;
            const int n = 10;
            for (int i = 0; i < n; ++i) rect.push_back({x, y0, kTunnelZ0 - hw + 2 * hw * i / n});
            for (int i = 0; i < n; ++i) rect.push_back({x, y0 + (y1 - y0) * i / n, kTunnelZ0 + hw});
            for (int i = 0; i < n; ++i) rect.push_back({x, y1, kTunnelZ0 + hw - 2 * hw * i / n});
            for (int i = 0; i < n; ++i) rect.push_back({x, y1 - (y1 - y0) * i / n, kTunnelZ0 - hw});
            addCollar(model, t3.last, rect, Mouth{0.0f, kTunnelZ0, kFloor1, 3.0f, 4.4f}, "DarkRock");
        }
        const struct { const char* name; glm::vec4 tint; } kinds[9] = {
            {"RuinBrick", {0.95f, 0.72f, 1.05f, 1.0f}},    // purple ruins
            {"WardenBrick", {1.1f, 0.78f, 0.62f, 1.0f}},   // warm red brick: the Warden's hall
            {"GlowBrick", {0.55f, 1.0f, 0.95f, 1.0f}},     // teal, mossy: Glowmere
            {"LairBrick", {1.1f, 0.9f, 0.5f, 1.0f}},       // amber: the Lanternmother's home and the Overlook
            {"GardenBrick", {1.1f, 0.7f, 0.9f, 1.0f}},     // rose: the Whisper Garden
            {"EchoBrick", {0.6f, 0.75f, 1.15f, 1.0f}},     // cold blue-grey: the Throne of Echoes
            {"CoreMetal", {0.62f, 0.72f, 0.85f, 1.0f}},    // steel blue: the lobby's Core
            {"WardrobeBrick", {1.1f, 0.68f, 0.9f, 1.0f}},  // rose: the wardrobe
            {"ModeBrick", {1.15f, 0.75f, 0.55f, 1.0f}},    // warm copper: the mode hall
        };
        for (const auto& k : kinds) {
            GltfMaterial ruin;
            ruin.name = k.name;
            ruin.baseColorImage = materialImage(model, "StoneBrick");
            ruin.baseColor = k.tint;
            ruin.doubleSided = true;
            model.materials.push_back(ruin);
        }
        const float dw = L.doorHalfW, dh = L.doorH;
        const WallSide solid{1, 0, 0}, open{0, 0, 0}, door{2, dw, dh};
        const WallSide tubeDoor{2, 2.8f, 3.9f};  // smaller than the round tunnel's end, which stops at this wall
        const char* roomMat[MapLayout::kRuinRooms] = {"RuinBrick", "RuinBrick", "RuinBrick", "WardenBrick", "GlowBrick", "LairBrick", "LairBrick", "GardenBrick", "EchoBrick"};
        for (int i = 0; i < MapLayout::kRuinRooms; ++i) {
            const bool last = i == MapLayout::kRuinRooms - 1;
            addRuinBox(model, L.ruinMin[i], L.ruinMax[i], i == 0 ? tubeDoor : door, last ? solid : door, kTunnelZ0, roomMat[i]);
            if (!last) addRuinBox(model, {L.ruinMax[i].x, kFloor1, kTunnelZ0 - dw}, {L.ruinMin[i + 1].x, kFloor1 + dh, kTunnelZ0 + dw}, open, open, kTunnelZ0, roomMat[i]);
        }
    }

    // --- the lobby: the Core hub with the wardrobe, the mode hall and the gallery (authoring units = world / kMapScale)
    {
        const LobbyLayout& LL = lobbyLayout();
        const float dw = LL.doorHalfW / kMapScale, dh = LL.doorH / kMapScale;
        auto A = [](glm::vec3 v) { return v / kMapScale; };
        const Door solid{1, 0, 0, 0}, open{0, 0, 0, 0};
        const Door hubW{2, LL.spawn.z / kMapScale, dw, dh}, hubN{2, LL.spawn.x / kMapScale, dw, dh};
        { const Door d[4] = {hubW, hubW, hubN, solid}; addBoxD(model, A(LL.min[0]), A(LL.max[0]), d, "CoreMetal"); }
        { const Door d[4] = {solid, hubW, solid, solid}; addBoxD(model, A(LL.min[1]), A(LL.max[1]), d, "WardrobeBrick"); }
        { const Door d[4] = {hubW, solid, solid, solid}; addBoxD(model, A(LL.min[2]), A(LL.max[2]), d, "ModeBrick"); }
        { const Door d[4] = {solid, solid, solid, hubN}; addBoxD(model, A(LL.min[3]), A(LL.max[3]), d, "CoreMetal"); }
        // the three corridors, low-roofed and closed at their sides
        const glm::vec3 cw0 = {LL.max[1].x, 0, LL.spawn.z - LL.doorHalfW}, cw1 = {LL.min[0].x, LL.doorH, LL.spawn.z + LL.doorHalfW};
        const glm::vec3 ce0 = {LL.max[0].x, 0, LL.spawn.z - LL.doorHalfW}, ce1 = {LL.min[2].x, LL.doorH, LL.spawn.z + LL.doorHalfW};
        const glm::vec3 cn0 = {LL.spawn.x - LL.doorHalfW, 0, LL.max[3].z}, cn1 = {LL.spawn.x + LL.doorHalfW, LL.doorH, LL.min[0].z};
        { const Door d[4] = {open, open, solid, solid}; addBoxD(model, A(cw0), A(cw1), d, "CoreMetal"); addBoxD(model, A(ce0), A(ce1), d, "CoreMetal"); }
        { const Door d[4] = {solid, solid, open, open}; addBoxD(model, A(cn0), A(cn1), d, "CoreMetal"); }
    }

    // --- the training room and the boss arena: closed stone boxes far away from the cave
    for (int arena = 0; arena < 2; ++arena) {
        MeshOut mo;
        const glm::vec3 c = arena ? L.bossCenter : L.arenaCenter, h = arena ? L.bossHalf : L.arenaHalf;
        auto face = [&](glm::vec3 o, glm::vec3 du, glm::vec3 dv, glm::vec3 n) {  // quad o + du*[0,1] + dv*[0,1], UVs in 4-unit tiles
            uint32_t b = (uint32_t)mo.v.size();
            float lu = glm::length(du) / 4.0f, lv = glm::length(dv) / 4.0f;
            mo.v.push_back({o, n, {0, 0}});
            mo.v.push_back({o + du, n, {lu, 0}});
            mo.v.push_back({o + dv, n, {0, lv}});
            mo.v.push_back({o + du + dv, n, {lu, lv}});
            mo.idx.insert(mo.idx.end(), {b, b + 1, b + 2, b + 1, b + 3, b + 2});
        };
        const glm::vec3 lo(c.x - h.x, c.y, c.z - h.z);
        const float W = 2 * h.x, D = 2 * h.z, T = 2 * h.y;
        face(lo, {W, 0, 0}, {0, 0, D}, {0, 1, 0});                                            // floor
        face(lo + glm::vec3(0, T, 0), {W, 0, 0}, {0, 0, D}, {0, -1, 0});                      // ceiling
        face(lo, {W, 0, 0}, {0, T, 0}, {0, 0, 1});                                            // wall at -z
        face(lo + glm::vec3(0, 0, D), {W, 0, 0}, {0, T, 0}, {0, 0, -1});                      // wall at +z
        face(lo, {0, 0, D}, {0, T, 0}, {1, 0, 0});                                            // wall at -x
        face(lo + glm::vec3(W, 0, 0), {0, 0, D}, {0, T, 0}, {-1, 0, 0});                      // wall at +x
        addPrimitive(model, mo, "StoneBrick", true);
    }

    // --- finally shrink the whole map to the player's size
    for (StaticVertex& v : model.vertices) v.pos *= kMapScale;
}

bool appendObject(GltfStaticModel& model, const uint8_t* data, size_t size) {
    GltfStaticModel src;
    std::string err;
    if (!loadStaticGlb(data, size, src, &err)) return false;
    const int imgBase = (int)model.images.size(), matBase = (int)model.materials.size();
    const uint32_t vBase = (uint32_t)model.vertices.size(), iBase = (uint32_t)model.indices.size();
    for (GltfImage& im : src.images) model.images.push_back(std::move(im));
    for (GltfMaterial gm : src.materials) {
        if (gm.baseColorImage >= 0) gm.baseColorImage += imgBase;
        model.materials.push_back(gm);
    }
    model.vertices.insert(model.vertices.end(), src.vertices.begin(), src.vertices.end());
    for (uint32_t i : src.indices) model.indices.push_back(i + vBase);
    for (GltfPrimitive p : src.primitives) {
        p.firstIndex += iBase;
        if (p.material >= 0) p.material += matBase;
        p.object = true;
        p.collide = false;
        model.primitives.push_back(p);
    }
    return true;
}

void buildShaftBeam(DecorMesh& out, float floorY) {
    const MapLayout& L = mapLayout();
    const int segs = 32;
    MeshOut mo;
    // two nested open cones (outer and inner) so the beam has some depth
    for (int layer = 0; layer < 2; ++layer) {
        float kr = layer == 0 ? 1.0f : 0.62f;
        uint32_t base = (uint32_t)mo.v.size();
        for (int r = 0; r < 2; ++r) {
            float y = r == 0 ? floorY : L.shaftTop - 1.0f;
            float rad = (r == 0 ? L.shaftRadius * 1.25f : L.shaftRadius * 0.9f) * kr;
            for (int j = 0; j <= segs; ++j) {
                float a = 2 * kPi * j / segs;
                glm::vec3 n(std::cos(a), 0, std::sin(a));
                StaticVertex sv;
                sv.pos = glm::vec3(L.shaftCenter.x, y, L.shaftCenter.z) + n * rad;
                sv.normal = n;
                sv.uv = {(float)j / segs, (float)r};
                mo.v.push_back(sv);
            }
        }
        for (int j = 0; j < segs; ++j) {
            uint32_t a = base + j, b = a + 1, c = a + segs + 1, d = c + 1;
            mo.idx.insert(mo.idx.end(), {a, b, c, b, d, c});
        }
    }
    out.clear();
    out.vertices = mo.v;
    out.solid = mo.idx;
}
