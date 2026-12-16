#include "map_build.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace {
constexpr float kPi = 3.14159265f;
constexpr float kCutX = 40.3f;          // everything east of this in the cave arm is removed
constexpr float kTunnelX0 = 39.8f, kTunnelZ0 = -12.7f, kFloor0 = 0.65f, kFloor1 = 1.55f;
constexpr float kTunnelLen = 46.0f, kTunnelWidth = 3.2f, kTunnelHeight = 4.4f;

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
    l.arenaCenter = {200.0f, 0.0f, 0.0f};
    l.arenaHalf = {12.0f, 4.5f, 9.0f};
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

int materialIndex(const GltfStaticModel& m, const char* name) {
    for (size_t i = 0; i < m.materials.size(); ++i)
        if (m.materials[i].name == name) return (int)i;
    return 0;
}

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
}  // namespace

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
        a.arenaCenter *= k;
        a.arenaHalf *= k;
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

    // --- the tunnel
    {
        const int N = 28, rows = 140;
        MeshOut mo;
        std::vector<glm::vec3> centers;
        for (int r = 0; r < rows; ++r) {
            float s = kTunnelLen * r / (rows - 1);
            auto centre = tunnelCentre;
            glm::vec3 c = centre(s), t = glm::normalize(centre(s + 0.3f) - centre(std::max(s - 0.3f, 0.0f)));
            glm::vec3 side = glm::normalize(glm::vec3(t.z, 0, -t.x));
            float flare = 1.0f + 0.4f * (1.0f - smooth(0, 7, s)) + 0.25f * smooth(kTunnelLen - 8, kTunnelLen, s);
            centers.push_back(c + glm::vec3(0, kTunnelHeight * 0.4f, 0));
            for (int j = 0; j <= N; ++j) {
                float th = 2 * kPi * (j % N) / N;
                float u = std::cos(th), v = std::max(std::sin(th), -0.82f);
                float noise = 0.07f * (0.5f * std::sin(0.9f * s + 2 * th) + 0.5f * std::sin(0.37f * s - 3 * th + 1.3f));
                float k = flare * (1.0f + noise);
                StaticVertex sv;
                glm::vec3 p = c + side * (kTunnelWidth * u * k) + glm::vec3(0, (v + 0.82f) / 1.82f * kTunnelHeight * (flare > 1.0f ? 1.0f + (flare - 1.0f) * 0.5f : 1.0f) * (1.0f + noise), 0);
                sv.pos = p;
                sv.normal = {0, 1, 0};
                sv.uv = {s / 6.0f, 3.0f * j / N};
                mo.v.push_back(sv);
            }
        }
        gridNormals(mo, N + 1, rows, centers);
        gridIndices(mo, N + 1, rows);
        addPrimitive(model, mo, "DarkRock", true);
    }

    // --- the court: grass floor and a rock rim with a gap where the tunnel comes in
    {
        const glm::vec3 C = L.courtCenter;
        const float R = L.courtRadius;
        {
            MeshOut fl;
            const int rings = 6, segs = 48;
            fl.v.push_back({C, {0, 1, 0}, {C.x / 4, C.z / 4}});
            for (int r = 1; r <= rings; ++r)
                for (int j = 0; j < segs; ++j) {
                    float a = 2 * kPi * j / segs, rr = (R + 0.6f) * r / rings;
                    glm::vec3 p = C + glm::vec3(std::cos(a) * rr, 0, std::sin(a) * rr);
                    fl.v.push_back({p, {0, 1, 0}, {p.x / 4, p.z / 4}});
                }
            for (int j = 0; j < segs; ++j) {
                uint32_t a = 1 + j, b = 1 + (j + 1) % segs;
                fl.idx.insert(fl.idx.end(), {0, b, a});
            }
            for (int r = 1; r < rings; ++r)
                for (int j = 0; j < segs; ++j) {
                    uint32_t a = 1 + (r - 1) * segs + j, b = 1 + (r - 1) * segs + (j + 1) % segs, c = a + segs, d = b + segs;
                    fl.idx.insert(fl.idx.end(), {a, b, c, b, d, c});
                }
            addPrimitive(model, fl, "CourtGrass", true);
        }
        {   // an enclosed cavern: a lumpy dome over the court, open only where the tunnel comes in
            MeshOut rim;
            const int segs = 96, levels = 18;
            const float H = 18.0f;  // roof height above the court floor
            const float gap = std::asin((kTunnelWidth * 1.45f + 0.4f) / R);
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
            gridNormals(rim, cols, levels + 1, inside);
            for (int r = 0; r < levels; ++r)
                for (int j = 0; j < segs; ++j) {
                    float a = 2 * kPi * (j + 0.5f) / segs;
                    if (r < 4 && std::fabs(a - kPi) < gap) continue;  // the tunnel mouth
                    uint32_t q0 = r * cols + j, q1 = q0 + 1, q2 = q0 + cols, q3 = q2 + 1;
                    rim.idx.insert(rim.idx.end(), {q0, q1, q2, q1, q3, q2});
                }
            addPrimitive(model, rim, "DarkRock", true);
        }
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

    // --- the training room: a closed stone box far away from the cave
    {
        MeshOut mo;
        const glm::vec3 c = L.arenaCenter, h = L.arenaHalf;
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
