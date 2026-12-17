#include <algorithm>
#include <cmath>
#include <functional>

#include "audio.h"

// The game's sound effects, synthesised so there is nothing to ship: short chip-style blips, zaps and chimes.
namespace {
constexpr double kPi = 3.14159265358979;
constexpr int kRate = 44100;

struct Synth {
    SoundData d;
    uint32_t rng = 987654321;
    explicit Synth(float seconds) {
        d.rate = kRate;
        d.pcm.assign((size_t)(seconds * kRate), 0);
    }
    float noise() {
        rng = rng * 1664525u + 1013904223u;
        return (rng >> 8) / 8388608.0f - 1.0f;
    }
    // add a tone starting at `start` seconds; freq(t) gives the pitch over the tone's own time
    void tone(float start, float dur, const std::function<float(float)>& freq, float vol, int wave, float decay, float attack = 0.004f) {
        double ph = 0;
        const int i0 = (int)(start * kRate), n = (int)(dur * kRate);
        for (int i = 0; i < n && i0 + i < (int)d.pcm.size(); ++i) {
            const float t = (float)i / kRate;
            ph += 2 * kPi * freq(t) / kRate;
            float w;
            const float c = std::fmod((float)ph / (2 * (float)kPi), 1.0f);
            switch (wave) {
            case 0: w = std::sin((float)ph); break;
            case 1: w = c < 0.5f ? 1.0f : -1.0f; break;
            case 2: w = c < 0.25f ? 1.0f : -1.0f; break;
            case 3: w = 2 * std::fabs(2 * c - 1) - 1; break;
            default: w = 2 * c - 1; break;
            }
            const float env = std::min(1.0f, t / attack) * std::exp(-t * decay) * std::min(1.0f, (dur - t) / 0.01f);
            d.pcm[i0 + i] = (int16_t)std::clamp((int)d.pcm[i0 + i] + (int)(w * env * vol * 30000.0f), -32000, 32000);
        }
    }
    void noiseBurst(float start, float dur, float vol, float decay, float lowpass) {
        float lp = 0;
        const int i0 = (int)(start * kRate), n = (int)(dur * kRate);
        for (int i = 0; i < n && i0 + i < (int)d.pcm.size(); ++i) {
            const float t = (float)i / kRate;
            lp += lowpass * (noise() - lp);
            d.pcm[i0 + i] = (int16_t)std::clamp((int)d.pcm[i0 + i] + (int)(lp * std::exp(-t * decay) * vol * 30000.0f), -32000, 32000);
        }
    }
};
float note(int semitonesFromA4) { return 440.0f * std::pow(2.0f, semitonesFromA4 / 12.0f); }
}  // namespace

SoundData makeSfx(int id) {
    switch (id) {
    case SND_SELECT: {  // moving over a menu item
        Synth s(0.08f);
        s.tone(0, 0.07f, [](float) { return 880.0f; }, 0.35f, 2, 25.0f);
        return s.d;
    }
    case SND_CONFIRM: {
        Synth s(0.22f);
        s.tone(0, 0.08f, [](float) { return note(3); }, 0.4f, 1, 12.0f);
        s.tone(0.07f, 0.14f, [](float) { return note(10); }, 0.4f, 1, 10.0f);
        return s.d;
    }
    case SND_BACK: {
        Synth s(0.2f);
        s.tone(0, 0.08f, [](float) { return note(7); }, 0.35f, 1, 12.0f);
        s.tone(0.07f, 0.12f, [](float) { return note(0); }, 0.35f, 1, 12.0f);
        return s.d;
    }
    case SND_HURT: {  // you were hit: a rough falling buzz and a thud
        Synth s(0.35f);
        s.tone(0, 0.3f, [](float t) { return 260.0f * std::exp(-t * 4.0f) + 70.0f; }, 0.5f, 4, 6.0f);
        s.noiseBurst(0, 0.1f, 0.35f, 30.0f, 0.4f);
        return s.d;
    }
    case SND_HEAL: {
        Synth s(0.6f);
        for (int i = 0; i < 5; ++i) s.tone(0.07f * i, 0.3f, [i](float) { return note(-9 + i * 4 + (i > 2 ? -1 : 0)); }, 0.3f, 0, 6.0f);
        return s.d;
    }
    case SND_SAVE: {  // the star: a bright rising shimmer
        Synth s(1.5f);
        const int ns[] = {3, 7, 10, 15, 19, 22};
        for (int i = 0; i < 6; ++i) {
            s.tone(0.09f * i, 1.2f, [i, &ns](float) { return note(ns[i]); }, 0.22f, 0, 3.2f);
            s.tone(0.09f * i, 1.0f, [i, &ns](float) { return note(ns[i] + 12) * 1.003f; }, 0.08f, 0, 4.0f);
        }
        return s.d;
    }
    case SND_ENCOUNTER: {  // something wants to fight: three rising pings and a sweep
        Synth s(0.9f);
        for (int i = 0; i < 3; ++i) s.tone(0.13f * i, 0.1f, [](float) { return 740.0f; }, 0.4f, 1, 10.0f);
        s.tone(0.45f, 0.4f, [](float t) { return 200.0f + 1400.0f * t; }, 0.28f, 4, 3.0f);
        return s.d;
    }
    case SND_SHOOT: {
        Synth s(0.18f);
        s.tone(0, 0.15f, [](float t) { return 900.0f * std::exp(-t * 14.0f) + 180.0f; }, 0.3f, 2, 14.0f);
        return s.d;
    }
    case SND_SLASH: {  // FIGHT lands
        Synth s(0.35f);
        s.noiseBurst(0, 0.25f, 0.55f, 14.0f, 0.55f);
        s.tone(0, 0.2f, [](float t) { return 1500.0f * std::exp(-t * 12.0f) + 160.0f; }, 0.35f, 4, 12.0f);
        return s.d;
    }
    case SND_STONE: {  // a heavy door grinding
        Synth s(1.4f);
        s.noiseBurst(0, 1.35f, 0.5f, 1.2f, 0.06f);
        s.tone(0, 1.3f, [](float t) { return 48.0f + 6.0f * std::sin(t * 20.0f); }, 0.4f, 3, 1.5f, 0.05f);
        return s.d;
    }
    case SND_CHIME: {  // a pure bell (pitched by the caller)
        Synth s(1.0f);
        s.tone(0, 0.9f, [](float) { return note(3); }, 0.38f, 0, 5.0f);
        s.tone(0, 0.5f, [](float) { return note(3) * 2.76f; }, 0.12f, 0, 9.0f);
        return s.d;
    }
    case SND_BUZZ: {
        Synth s(0.4f);
        s.tone(0, 0.18f, [](float) { return 110.0f; }, 0.4f, 4, 5.0f);
        s.tone(0.17f, 0.2f, [](float) { return 92.0f; }, 0.4f, 4, 6.0f);
        return s.d;
    }
    case SND_SPARE: {  // mercy: a soft sparkle upward
        Synth s(0.9f);
        for (int i = 0; i < 7; ++i) s.tone(0.06f * i, 0.5f, [i](float) { return note(3 + i * 3) ; }, 0.2f, 0, 6.0f);
        return s.d;
    }
    case SND_DEATH: {
        Synth s(1.6f);
        s.tone(0, 1.5f, [](float t) { return 440.0f * std::exp(-t * 1.4f); }, 0.4f, 3, 1.6f, 0.02f);
        s.tone(0, 1.5f, [](float t) { return 220.0f * std::exp(-t * 1.4f); }, 0.3f, 1, 1.4f, 0.02f);
        return s.d;
    }
    case SND_OPEN: {  // a gate opens: grinding plus a warm chord
        Synth s(1.6f);
        s.noiseBurst(0, 1.0f, 0.35f, 1.5f, 0.05f);
        for (int i : {0, 4, 7}) s.tone(0.5f, 1.0f, [i](float) { return note(-9 + i); }, 0.2f, 3, 2.5f, 0.1f);
        return s.d;
    }
    case SND_DRIP: {
        Synth s(0.25f);
        s.tone(0, 0.2f, [](float t) { return 1200.0f * std::exp(-t * 9.0f) + 400.0f; }, 0.35f, 0, 18.0f);
        return s.d;
    }
    case SND_BELL: {
        Synth s(2.0f);
        for (float m : {1.0f, 2.0f, 2.76f, 5.4f}) s.tone(0, 1.9f, [m](float) { return 330.0f * m; }, 0.28f / m, 0, 2.6f * m);
        return s.d;
    }
    default: {
        Synth s(0.05f);
        return s.d;
    }
    }
}
