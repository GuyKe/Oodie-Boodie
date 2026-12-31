// Offline lighting: direct light from every lamp with soft shadows plus three bounces, on a grid of half a metre (or what the map asks for). Run with --bake-light.
#include <atomic>
#include <cstdio>
#include <cstring>
#include <thread>

#include "common/log.h"
#include "game/map.h"

using glm::vec3;

uint32_t Map::checksum() const {
    uint32_t h = 2166136261u;
    auto f = [&](float v) { const int32_t q = (int32_t)std::lround(v * 100); for (int i = 0; i < 4; ++i) h = (h ^ ((uint32_t)q >> (i * 8) & 255)) * 16777619u; };
    for (const Room& r : rooms) { f(r.r.x0); f(r.r.z0); f(r.r.x1); f(r.r.z1); f(r.h); }
    for (const Lamp& l : lamps) { f(l.pos.x); f(l.pos.y); f(l.pos.z); f(l.power); f(l.col.x); f(l.col.y); f(l.col.z); }
    f((float)b.cboxes.size());
    return h;
}

namespace {
struct Head { char magic[4]; uint32_t sum; int32_t nx, ny, nz; float ox, oy, oz; };
template <class F> void parallel(int n, F&& f) {
    std::atomic<int> next{0};
    std::vector<std::thread> t;
    for (unsigned k = 0; k < std::max(1u, std::thread::hardware_concurrency()); ++k) t.emplace_back([&] { for (int i; (i = next++) < n;) f(i); });
    for (auto& x : t) x.join();
}
void volumeShape(const Map& m, glm::ivec3& n, vec3& o) {
    float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f, h = 0;
    for (const Room& r : m.rooms) { x0 = std::min(x0, r.r.x0); z0 = std::min(z0, r.r.z0); x1 = std::max(x1, r.r.x1); z1 = std::max(z1, r.r.z1); h = std::max(h, r.h); }
    o = {x0, 0.25f, z0};
    n = {(int)((x1 - x0) / m.lightStep) + 1, (int)(h / m.lightStep), (int)((z1 - z0) / m.lightStep) + 1};
}
}  // namespace

bool Map::bake(const std::string& file) {
    glm::ivec3 n;
    vec3 o;
    volumeShape(*this, n, o);
    const int N = n.x * n.y * n.z;
    auto pos = [&](int i) { return o + vec3(i % n.x, (i / n.x) % n.y, i / (n.x * n.y)) * lightStep; };
    std::vector<uint8_t> ok(N, 0), out(N, 0);
    parallel(n.z, [&](int z) { for (int i = z * n.x * n.y; i < (z + 1) * n.x * n.y; ++i) { const vec3 p = pos(i); ok[i] = roomAt(p) >= 0 && !solidAt(p); const int r = roomAt(p - vec3(1e-3f, 0, 1e-3f)), q = roomAt(p + vec3(1e-3f, 0, 1e-3f)); out[i] = (r < 0 && q < 0); } });
    struct Cell { vec3 c{0}, d{0}; };
    std::vector<Cell> direct(N), total(N), next(N);
    std::vector<std::vector<int>> near(rooms.size());
    auto lum = [](const vec3& c) { return c.x * 0.3f + c.y * 0.55f + c.z * 0.15f; };
    std::atomic<int> valid{0};
    parallel(n.z, [&](int z) {
        for (int i = z * n.x * n.y; i < (z + 1) * n.x * n.y; ++i) {
            if (!ok[i]) continue;
            ++valid;
            const vec3 p = pos(i);
            Rng r((uint32_t)i * 7919u + 13u);
            for (const Lamp& l : lamps) {
                const float d = glm::length(l.pos - p);
                if (d > l.radius) continue;
                float vis = 0;
                for (int s = 0; s < 4; ++s) {
                    const vec3 t = l.pos + (s ? r.unit() * l.size * 0.8f : vec3(0)), v = t - p;
                    const float q = glm::length(v);
                    CastHit h;
                    if (q < 0.05f || !bakeWorld.raycast(p, v / q, q - 0.12f, h)) vis += 0.25f;
                }
                if (vis <= 0) continue;
                const vec3 L = (l.pos - p) / std::max(d, 1e-3f);
                float a = l.power / (d * d + 0.6f);
                const float w = std::clamp(1 - std::pow(d / l.radius, 4.0f), 0.0f, 1.0f);
                a *= w * w * vis;
                if (l.cosHalf > -1) a *= glm::smoothstep(l.cosHalf, glm::mix(l.cosHalf, 1.0f, 0.4f), glm::dot(-L, l.dir));
                direct[i].c += l.col * a;
                direct[i].d += L * lum(l.col * a);
            }
        }
    });
    total = direct;
    // every node looks around once; what it sees is reused for each bounce
    constexpr int R = 32;
    std::vector<int> seen((size_t)N * R, -1);
    auto rayDir = [](int i, int k) {
        const float off = (float)((uint32_t)i * 2654435761u >> 8) / 16777216.0f * 6.2832f;
        const float y = 1 - 2 * (k + 0.5f) / R, a = off + k * 2.399963f, q = std::sqrt(1 - y * y);
        return vec3(q * std::cos(a), y, q * std::sin(a));
    };
    parallel(n.z, [&](int z) {
        for (int i = z * n.x * n.y; i < (z + 1) * n.x * n.y; ++i) {
            if (!ok[i]) continue;
            const vec3 p = pos(i);
            for (int k = 0; k < R; ++k) {
                const vec3 d = rayDir(i, k);
                CastHit h;
                if (!bakeWorld.raycast(p, d, 14, h)) continue;
                const vec3 nn = glm::dot(h.normal, d) > 0 ? -h.normal : h.normal;
                const glm::ivec3 q = glm::ivec3(glm::round((h.point + nn * (0.6f * lightStep) - o) / lightStep));
                if (q.x < 0 || q.y < 0 || q.z < 0 || q.x >= n.x || q.y >= n.y || q.z >= n.z) continue;
                const int j = (q.z * n.y + q.y) * n.x + q.x;
                if (ok[j]) seen[(size_t)i * R + k] = j;
            }
        }
    });
    for (int bounce = 0; bounce < 3; ++bounce) {
        parallel(n.z, [&](int z) {
            for (int i = z * n.x * n.y; i < (z + 1) * n.x * n.y; ++i) {
                if (!ok[i]) continue;
                Cell c = direct[i];
                for (int k = 0; k < R; ++k) {
                    const int j = seen[(size_t)i * R + k];
                    if (j < 0) continue;
                    const vec3 e = total[j].c * (0.6f / R) * vec3(1.0f, 0.97f, 0.92f);
                    c.c += e;
                    c.d += rayDir(i, k) * lum(e);
                }
                next[i] = c;
            }
        });
        std::swap(total, next);
    }
    // spread into walls and furniture so filtering never picks up black
    for (int pass = 0; pass < 3; ++pass) {
        std::vector<uint8_t> k2 = ok;
        for (int i = 0; i < N; ++i) {
            if (ok[i]) continue;
            const int x = i % n.x, y = (i / n.x) % n.y, z = i / (n.x * n.y);
            Cell c;
            int cnt = 0;
            for (int k = 0; k < 6; ++k) {
                const int a = x + (k == 0) - (k == 1), b2 = y + (k == 2) - (k == 3), d = z + (k == 4) - (k == 5);
                if (a < 0 || b2 < 0 || d < 0 || a >= n.x || b2 >= n.y || d >= n.z) continue;
                const int j = (d * n.y + b2) * n.x + a;
                if (ok[j]) { c.c += total[j].c; c.d += total[j].d; ++cnt; }
            }
            if (cnt) { total[i] = {c.c / (float)cnt, c.d / (float)cnt}; k2[i] = 1; }
        }
        ok = k2;
    }
    FILE* fp = std::fopen(file.c_str(), "wb");
    if (!fp) return false;
    Head h{{'O', 'L', 'V', '1'}, checksum(), n.x, n.y, n.z, o.x, o.y, o.z};
    std::fwrite(&h, sizeof h, 1, fp);
    auto u8 = [](float v) { return (uint8_t)std::clamp(v * 255.0f + 0.5f, 0.0f, 255.0f); };
    for (int i = 0; i < N;) {   // runs of empty cells, then runs of data
        uint32_t skip = 0, run = 0;
        while (i + (int)skip < N && !ok[i + skip]) ++skip;
        while (i + (int)skip + (int)run < N && ok[i + skip + run]) ++run;
        std::fwrite(&skip, 4, 1, fp);
        std::fwrite(&run, 4, 1, fp);
        for (uint32_t k = 0; k < run; ++k) {
            const Cell& c = total[i + skip + k];
            const float l = lum(c.c), dl = glm::length(c.d), f = l > 1e-5f ? std::min(1.0f, dl / l) : 0;
            const vec3 d = dl > 1e-6f ? c.d / dl : vec3(0, 1, 0);
            const uint8_t px[7] = {u8(std::sqrt(c.c.x / 4)), u8(std::sqrt(c.c.y / 4)), u8(std::sqrt(c.c.z / 4)), u8(f), u8(d.x * 0.5f + 0.5f), u8(d.y * 0.5f + 0.5f), u8(d.z * 0.5f + 0.5f)};
            std::fwrite(px, 7, 1, fp);
        }
        i += (int)(skip + run);
    }
    std::fclose(fp);
    LOGI("Baked %s: %d x %d x %d nodes, %d lit, %zu lamps", name.c_str(), n.x, n.y, n.z, valid.load(), lamps.size());
    return true;
}

bool Map::loadLight(const Asset& a) {
    Head h;
    if (a.size < sizeof h) return false;
    std::memcpy(&h, a.data, sizeof h);
    glm::ivec3 n;
    vec3 o;
    volumeShape(*this, n, o);
    if (std::memcmp(h.magic, "OLV1", 4) || h.nx != n.x || h.ny != n.y || h.nz != n.z) return false;
    const size_t N = (size_t)n.x * n.y * n.z;
    light.n = n;
    light.origin = o;
    light.step = lightStep;
    light.col.assign(N * 4, 0);
    light.dir.assign(N * 4, 128);
    const uint8_t *p = a.data + sizeof h, *e = a.data + a.size;
    for (size_t i = 0; i < N;) {
        uint32_t r[2];
        if (p + 8 > e) return false;
        std::memcpy(r, p, 8);
        p += 8;
        if (i + r[0] + (size_t)r[1] > N || p + (size_t)r[1] * 7 > e || (!r[0] && !r[1])) return false;
        i += r[0];
        for (uint32_t k = 0; k < r[1]; ++k, ++i, p += 7) { std::memcpy(&light.col[i * 4], p, 4); std::memcpy(&light.dir[i * 4], p + 4, 3); }
    }
    return h.sum == checksum();
}

vec3 Map::lightAt(const vec3& p) const {
    if (light.col.empty()) return vec3(0.6f);
    const glm::ivec3 g = glm::clamp(glm::ivec3(glm::round((p - light.origin) / light.step)), glm::ivec3(0), light.n - 1);
    const uint8_t* c = &light.col[(size_t)((g.z * light.n.y + g.y) * light.n.x + g.x) * 4];
    const vec3 q = vec3(c[0], c[1], c[2]) / 255.0f;
    return q * q * 4.0f;
}
