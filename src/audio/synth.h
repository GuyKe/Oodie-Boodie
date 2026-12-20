#pragma once
#include <algorithm>
#include <cmath>
#include <functional>

#include "audio.h"

// A little additive/subtractive sound builder. Everything the game plays is synthesised from these (nothing is shipped).
namespace synth {
constexpr double kPi = 3.14159265358979;

struct Synth {
    SoundData d;
    int rate;
    uint32_t rng = 987654321;
    Synth(float seconds, int sampleRate = 44100) : rate(sampleRate) {
        d.rate = rate;
        d.pcm.assign((size_t)(seconds * rate), 0);
    }
    size_t size() const { return d.pcm.size(); }
    float noise() {
        rng = rng * 1664525u + 1013904223u;
        return (rng >> 8) / 8388608.0f - 1.0f;
    }
    void add(size_t i, float v) {
        if (i < d.pcm.size()) d.pcm[i] = (int16_t)std::clamp((int)d.pcm[i] + (int)(v * 30000.0f), -32000, 32000);
    }
    static float wave(int kind, float c) {   // c = phase 0..1
        switch (kind) {
        case 0: return std::sin(c * 6.2831853f);
        case 1: return c < 0.5f ? 1.0f : -1.0f;
        case 2: return c < 0.25f ? 1.0f : -1.0f;
        case 3: return 2 * std::fabs(2 * c - 1) - 1;
        default: return 2 * c - 1;
        }
    }
    // a tone starting at `start` seconds; freq(t) is its pitch over its own time
    void tone(float start, float dur, const std::function<float(float)>& freq, float vol, int kind, float decay, float attack = 0.004f) {
        double ph = 0;
        const int i0 = (int)(start * rate), n = (int)(dur * rate);
        for (int i = 0; i < n && i0 + i < (int)d.pcm.size(); ++i) {
            const float t = (float)i / rate;
            ph += freq(t) / rate;
            ph -= std::floor(ph);
            const float env = std::min(1.0f, t / attack) * std::exp(-t * decay) * std::min(1.0f, (dur - t) / 0.01f);
            add(i0 + i, wave(kind, (float)ph) * env * vol);
        }
    }
    void tone(float start, float dur, float f, float vol, int kind, float decay, float attack = 0.004f) {
        tone(start, dur, [f](float) { return f; }, vol, kind, decay, attack);
    }
    // filtered noise: lowpass (0..1 coefficient, small = dark) and an optional highpass
    void noiseBurst(float start, float dur, float vol, float decay, float lowpass, float highpass = 0.0f, float attack = 0.002f) {
        float lp = 0, hp = 0;
        const int i0 = (int)(start * rate), n = (int)(dur * rate);
        for (int i = 0; i < n && i0 + i < (int)d.pcm.size(); ++i) {
            const float t = (float)i / rate;
            lp += lowpass * (noise() - lp);
            hp += highpass * (lp - hp);
            const float v = highpass > 0 ? lp - hp : lp;
            add(i0 + i, v * std::exp(-t * decay) * std::min(1.0f, t / attack) * std::min(1.0f, (dur - t) / 0.01f) * vol);
        }
    }
    // noise whose lowpass moves over time
    void noiseSweep(float start, float dur, float vol, const std::function<float(float)>& lowpass, const std::function<float(float)>& env) {
        float lp = 0;
        const int i0 = (int)(start * rate), n = (int)(dur * rate);
        for (int i = 0; i < n && i0 + i < (int)d.pcm.size(); ++i) {
            const float t = (float)i / rate;
            lp += lowpass(t) * (noise() - lp);
            add(i0 + i, lp * env(t) * vol);
        }
    }
    // FM bell/pluck: carrier f, modulator f*ratio with `index` that decays
    void fm(float start, float dur, float f, float ratio, float index, float vol, float decay) {
        const int i0 = (int)(start * rate), n = (int)(dur * rate);
        double pc = 0, pm = 0;
        for (int i = 0; i < n && i0 + i < (int)d.pcm.size(); ++i) {
            const float t = (float)i / rate;
            pm += f * ratio / rate;
            pc += f / rate;
            const float env = std::exp(-t * decay) * std::min(1.0f, t / 0.003f);
            const float m = std::sin((float)(2 * kPi * pm)) * index * std::exp(-t * decay * 1.5f);
            add(i0 + i, std::sin((float)(2 * kPi * pc) + m) * env * vol);
        }
    }
    // a voice: sawtooth source through two formant resonators (screams, growls, moans)
    void voice(float start, float dur, const std::function<float(float)>& f0, const std::function<float(float)>& f1, const std::function<float(float)>& f2, float vol,
               const std::function<float(float)>& env, float rough = 0.0f) {
        const int i0 = (int)(start * rate), n = (int)(dur * rate);
        double ph = 0;
        float y1a = 0, y2a = 0, y1b = 0, y2b = 0;
        for (int i = 0; i < n && i0 + i < (int)d.pcm.size(); ++i) {
            const float t = (float)i / rate;
            const float fo = f0(t) * (1.0f + rough * noise() * 0.15f);
            ph += fo / rate;
            ph -= std::floor(ph);
            const float src = (2.0f * (float)ph - 1.0f) + 0.3f * rough * noise();
            auto reso = [&](float f, float& y1, float& y2, float bw) {
                const float w = 2.0f * (float)kPi * f / rate, r = std::exp(-(float)kPi * bw / rate);
                const float a1 = -2.0f * r * std::cos(w), a2 = r * r;
                const float y = (1.0f - r) * src - a1 * y1 - a2 * y2;
                y2 = y1;
                y1 = y;
                return y;
            };
            const float v = reso(f1(t), y1a, y2a, 90.0f) * 1.2f + reso(f2(t), y1b, y2b, 140.0f) * 0.8f;
            add(i0 + i, v * env(t) * vol * 3.0f);
        }
    }
    void normalize(float peak = 0.9f) {
        int m = 1;
        for (int16_t s : d.pcm) m = std::max(m, std::abs((int)s));
        const float g = peak * 32000.0f / (float)m;
        for (int16_t& s : d.pcm) s = (int16_t)(s * g);
    }
    void fadeEnds(float seconds) {
        const int n = (int)(seconds * rate);
        for (int i = 0; i < n && i < (int)d.pcm.size(); ++i) {
            const float g = (float)i / n;
            d.pcm[i] = (int16_t)(d.pcm[i] * g);
            d.pcm[d.pcm.size() - 1 - i] = (int16_t)(d.pcm[d.pcm.size() - 1 - i] * g);
        }
    }
};
inline float note(float semitonesFromA4) { return 440.0f * std::pow(2.0f, semitonesFromA4 / 12.0f); }
}  // namespace synth
