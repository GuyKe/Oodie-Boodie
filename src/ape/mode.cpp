#include "ape/mode.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

using glm::vec3;

const char* doorName(int d) {
    static const char* const n[D_COUNT] = {"THE BASE", "BE THE MONSTER", "HUNT", "DON'T SPLASH", "APE GAMES", "ACTION RIVALRY", "THE BACKROOMS", "ROAD TO AREA 51"};
    return n[std::clamp(d, 0, (int)D_COUNT - 1)];
}
const char* doorTagline(int d) {
    static const char* const n[D_COUNT] = {"LOOT, MINE AND SURVIVE THE DEEP", "HUNT THEM DOWN. TEAR THEM APART.", "CRANK THE GENERATORS. DON'T GET CAUGHT.", "SEVEN ROUNDS. SOMETHING IS IN THE WATER.",
                                           "FIVE ROUNDS. ONE APE LEFT.", "NO HIDING. JUST GUNS.", "ENDLESS YELLOW. SOMETHING HUMS.", "FUEL UP. DRIVE. DON'T STOP FOR THE DEAD."};
    return n[std::clamp(d, 0, (int)D_COUNT - 1)];
}

void Mode::startRun(ModeCtx& c) {
    (void)c;
    phase_ = P_PLAY;
    won_ = false;
    t_ = dyingT_ = endT_ = shake_ = hurt_ = 0;
    cause_.clear();
    report_ = RunReport{};
    ev_.clear();
}

void Mode::tickBase(ModeCtx& c) {
    shake_ = std::max(0.0f, shake_ - c.dt * 1.5f);
    hurt_ = std::max(0.0f, hurt_ - c.dt * 1.2f);
    if (phase_ == P_PLAY) {
        t_ += c.dt;
    } else if (phase_ == P_DYING) {
        dyingT_ += c.dt;
        if (!won_) onDeathCam(c);
        if (dyingT_ >= (won_ ? 2.4f : 3.0f)) phase_ = P_ENDED;
    }
}

void Mode::die(ModeCtx& c, const std::string& cause, const vec3& killerAt) {
    if (phase_ != P_PLAY) return;
    phase_ = P_DYING;
    won_ = false;
    dyingT_ = 0;
    cause_ = cause;
    killer_ = killerAt;
    shake_ = 1.0f;
    hurt_ = 1.0f;
    c.haptic(-1, 1.0f);
    if (c.items) c.items->dropEverything(c.head);
}

void Mode::finish(ModeCtx& c, bool won) {
    if (phase_ != P_PLAY) return;
    phase_ = P_DYING;
    won_ = won;
    dyingT_ = 0;
    c.sfxUi(won ? SND_LEVELUP : SND_BUZZ, 0.8f);
}

float Mode::blackout() const {
    if (phase_ == P_ENDED) return 1.0f;
    if (phase_ != P_DYING) return 0.0f;
    const float a = won_ ? 1.5f : 2.0f, b = won_ ? 2.2f : 2.8f;
    return smooth01((dyingT_ - a) / (b - a));
}

void Mode::lighting(const vec3& eye, float time, SceneFrame& s) const {
    s.dark = 0.8f;
    s.clear = glm::vec4(0.01f, 0.012f, 0.016f, 1.0f);
    applyMapLights(map_.lights, eye, time, s);
}

void applyMapLights(const std::vector<MapLight>& lights, const vec3& eye, float time, SceneFrame& s, int first) {
    struct Cand { float score; const MapLight* l; float k; };
    std::vector<Cand> c;
    c.reserve(32);
    for (const MapLight& l : lights) {
        if (!l.on) continue;
        const float d = glm::length(l.pos - eye);
        if (d > l.radius * 2.2f + 6.0f) continue;
        float k = 1.0f;
        if (l.flicker > 0) {
            const float n = std::sin(time * 37.0f + l.pos.x * 3.1f) * std::sin(time * 23.0f + l.pos.z * 1.7f) + std::sin(time * 71.0f + l.pos.y);
            k = n > 1.1f - l.flicker * 1.6f ? 0.15f : 1.0f;
            if (std::fmod(time * 0.37f + l.pos.x, 7.0f) < l.flicker * 1.3f) k *= 0.4f;
        }
        c.push_back({d - l.radius * 0.5f, &l, k});
    }
    std::sort(c.begin(), c.end(), [](const Cand& a, const Cand& b) { return a.score < b.score; });
    int slot = first;
    for (const Cand& cd : c) {
        if (slot >= kMaxLights) break;
        LightSetup ls;
        ls.posRadius = glm::vec4(cd.l->pos, cd.l->radius);
        ls.colorIntensity = glm::vec4(cd.l->color, cd.l->intensity * cd.k);
        s.lights[slot++] = ls;
    }
    for (; slot < kMaxLights; ++slot) s.lights[slot] = LightSetup{};
}

void drawWristHud(DecorBuilder& b, const vec3& hand, const glm::quat& rot, const vec3& eye, const std::vector<std::string>& lines) {
    if (lines.empty()) return;
    const vec3 palm = rot * vec3(0, 1, 0);   // the back of a forearm held up to read it
    const vec3 toEye = glm::normalize(eye - hand);
    if (glm::dot(palm, toEye) < 0.35f && glm::dot(-palm, toEye) < 0.35f) return;
    const float px = 0.0036f;
    size_t maxc = 6;
    for (const std::string& l : lines) maxc = std::max(maxc, l.size());
    const float w = DecorBuilder::textWidth(std::string(maxc, 'M'), px) + 0.03f, lineH = DecorBuilder::textHeight(px) * 1.7f, h = lineH * lines.size() + 0.025f;
    vec3 c = hand + vec3(0, 0.0f, 0) + glm::normalize(palm * (glm::dot(palm, toEye) > 0 ? 1.0f : -1.0f)) * 0.11f;
    vec3 fwd = glm::normalize(eye - c);
    vec3 right = glm::normalize(glm::cross(vec3(0, 1, 0), fwd));
    const vec3 up = glm::cross(fwd, right);
    const float yaw = std::atan2(-right.z, right.x);
    (void)yaw;
    b.quad(c - right * (w * 0.5f) - up * (h * 0.5f), c + right * (w * 0.5f) - up * (h * 0.5f), c + right * (w * 0.5f) + up * (h * 0.5f), c - right * (w * 0.5f) + up * (h * 0.5f), DC_BOARD);
    for (size_t i = 0; i < lines.size(); ++i)
        b.text(lines[i], c - right * (w * 0.5f - 0.015f) + up * (h * 0.5f - 0.012f - lineH * (i + 0.8f)) + fwd * 0.003f, right, up, px, i == 0 ? DC_YELLOW : DC_WHITE, true);
}

void drawBanner(DecorBuilder& b, const vec3& eye, const vec3& fwd0, const std::string& line, const std::string& sub, int color, float a) {
    if (a <= 0.0f || line.empty()) return;
    vec3 f = flat(fwd0);
    f = glm::length(f) > 1e-3f ? glm::normalize(f) : vec3(0, 0, -1);
    const vec3 right = glm::normalize(glm::cross(f, vec3(0, 1, 0)));
    const vec3 c = eye + f * 2.2f + vec3(0, 0.35f, 0);
    b.textCentered(line, c, right, vec3(0, 1, 0), 0.022f, color, true);
    if (!sub.empty()) b.textCentered(sub, c - vec3(0, 0.22f, 0), right, vec3(0, 1, 0), 0.0105f, DC_WHITE, true);
}
