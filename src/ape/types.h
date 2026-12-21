#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <vector>

// Small types shared by everything in the game logic (which never touches rendering, audio or XR directly).

// What the logic asks the app to do: play a sound, start music, move the player, buzz a controller...
struct GameEvent {
    enum Type { Sfx, Music, Teleport, Haptic, Launch, Carry } type = Sfx;
    int id = 0;               // Sfx: SoundId; Music: MusicId (-1 = silence); Haptic: hand (0, 1) or -1 for both
    glm::vec3 pos{0};         // Sfx: where it sounds (if positional); Teleport: the floor point; Launch: the velocity to add; Carry: how far to shift the body (a moving vehicle)
    float amount = 0;         // Sfx: pitch (0 = 1); Haptic: strength; Teleport: > 0 stand upright, < 0 keep the height
    float gain = 1.0f;        // Sfx: volume
    bool positional = false;  // Sfx: pan and fade with distance from the head
};

struct HandIn {
    glm::vec3 pos{0};
    glm::vec3 vel{0};          // world velocity of the hand (the game derives it every frame)
    glm::quat rot{1, 0, 0, 0};
    bool active = false;
    float trigger = 0;         // index finger
    float squeeze = 0;         // grip
    bool gripping() const { return active && squeeze > 0.6f; }
    bool shooting() const { return active && trigger > 0.6f; }
    glm::vec3 forward() const { return rot * glm::vec3(0, 0, -1); }
    glm::vec3 up() const { return rot * glm::vec3(0, 1, 0); }
};

// Tiny deterministic generator (tests replay runs exactly).
struct Rng {
    uint32_t s = 12345u;
    explicit Rng(uint32_t seed = 12345u) : s(seed ? seed : 1u) {}
    uint32_t next() { s = s * 1664525u + 1013904223u; return s >> 8; }
    float f() { return (float)next() / 16777216.0f; }                        // 0..1
    float range(float a, float b) { return a + (b - a) * f(); }
    int i(int n) { return n <= 1 ? 0 : (int)(next() % (uint32_t)n); }
    bool chance(float p) { return f() < p; }
    glm::vec3 unit() {                                                     // a random direction
        const float z = range(-1, 1), a = range(0, 6.2831853f), r = std::sqrt(std::max(0.0f, 1 - z * z));
        return {r * std::cos(a), z, r * std::sin(a)};
    }
};

inline float xzDist(const glm::vec3& a, const glm::vec3& b) { return std::hypot(a.x - b.x, a.z - b.z); }
inline glm::vec3 flat(glm::vec3 v) { v.y = 0; return v; }
inline glm::vec3 flatDir(const glm::vec3& from, const glm::vec3& to) {
    glm::vec3 d = to - from;
    d.y = 0;
    const float l = glm::length(d);
    return l > 1e-5f ? d / l : glm::vec3(0, 0, -1);
}
inline float yawOf(const glm::vec3& dir) { return std::atan2(dir.x, dir.z); }   // 0 = facing +Z
inline float approach(float v, float target, float step) { return v < target ? std::min(v + step, target) : std::max(v - step, target); }
inline float smooth01(float t) { t = std::clamp(t, 0.0f, 1.0f); return t * t * (3 - 2 * t); }
