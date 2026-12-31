#include "synth.h"

using namespace synth;

// Looping music, synthesised: slow pads, pulses and bells. Every track is a few seconds of CPU on a background thread.
namespace {
constexpr int kRate = 22050;

struct Track : Synth {
    explicit Track(float seconds) : Synth(seconds, kRate) {}
    // a soft pad note: two detuned saws + a sine, slow attack and release
    void pad(float start, float dur, float f, float vol, float bright = 0.5f) {
        const int i0 = (int)(start * rate), n = (int)(dur * rate);
        double p1 = 0, p2 = 0, p3 = 0;
        float lp = 0;
        for (int i = 0; i < n; ++i) {
            const float t = (float)i / rate;
            p1 += f / rate; p2 += f * 1.004f / rate; p3 += f * 0.5f / rate;
            const float env = std::min(1.0f, t / (dur * 0.35f)) * std::min(1.0f, (dur - t) / (dur * 0.4f));
            const float saw = (float)(2 * (p1 - std::floor(p1)) - 1) * 0.5f + (float)(2 * (p2 - std::floor(p2)) - 1) * 0.5f;
            lp += (0.02f + 0.1f * bright) * (saw - lp);
            const size_t k = (size_t)(i0 + i) % d.pcm.size();   // wraps: the loop never clicks
            add(k, (lp * 0.8f + std::sin((float)(2 * kPi * p3)) * 0.4f) * env * vol);
        }
    }
    void kick(float start, float vol) { tone(start, 0.3f, [](float t) { return 110.0f * std::exp(-t * 28.0f) + 42.0f; }, vol, 0, 9.0f, 0.001f); }
    void hat(float start, float vol) { noiseBurst(start, 0.05f, vol, 70.0f, 0.9f, 0.5f); }
    void snare(float start, float vol) { noiseBurst(start, 0.18f, vol, 20.0f, 0.7f, 0.1f); tone(start, 0.12f, 190.0f, vol * 0.5f, 0, 25.0f); }
    void bell(float start, float f, float vol, float decay = 3.0f) { fm(start, 2.0f, f, 3.5f, 1.4f, vol, decay); }
    void saw(float start, float dur, float f, float vol, float decay) { tone(start, dur, f, vol, 4, decay, 0.01f); }
};

SoundData hubTrack() {   // a worn-out lab lobby: warm pad, slow pulse, sparse bells
    const float bpm = 84, beat = 60.0f / bpm;
    const float len = beat * 32;
    Track t(len);
    const float roots[4] = {-12, -16, -9, -14};   // Am F C G (A3 is 220)
    const int chords[4][3] = {{0, 3, 7}, {0, 4, 7}, {0, 4, 7}, {0, 4, 7}};
    for (int c = 0; c < 4; ++c)
        for (int k = 0; k < 3; ++k) t.pad(c * beat * 8, beat * 8.4f, note(roots[c] + chords[c][k]), 0.12f, 0.3f);
    for (int b = 0; b < 32; ++b) {
        if (b % 4 == 0) t.kick(b * beat, 0.5f);
        if (b % 2 == 1) t.hat(b * beat, 0.07f);
        if (b % 8 == 4) t.snare(b * beat, 0.15f);
    }
    const int arp[8] = {0, 7, 12, 7, 3, 7, 10, 7};
    for (int b = 0; b < 32; ++b)
        if (b % 2 == 0 || b % 8 == 7) t.bell(b * beat + 0.02f, note(roots[b / 8] + 12 + arp[b % 8]), 0.1f, 4.0f);
    t.normalize(0.7f);
    return t.d;
}

SoundData baseTrack() {   // an abandoned facility: low drone, metal, breathing
    const float len = 32.0f;
    Track t(len);
    t.pad(0, 16, note(-33), 0.3f, 0.1f);
    t.pad(14, 18, note(-31), 0.28f, 0.1f);
    t.pad(0, 16, note(-26), 0.14f, 0.2f);
    t.pad(16, 16.2f, note(-27), 0.14f, 0.2f);
    for (int i = 0; i < 9; ++i) {
        const float at = 1.2f + i * 3.4f;
        t.fm(at, 3.0f, note(-12 + (i * 5) % 9), 2.41f, 1.2f, 0.07f, 1.4f);
        t.noiseBurst(at, 0.03f, 0.07f, 100.0f, 0.5f);
    }
    t.noiseSweep(0, len, 0.1f, [](float tt) { return 0.01f + 0.015f * std::sin(tt * 0.4f) * std::sin(tt * 0.4f); }, [](float) { return 1.0f; });
    t.normalize(0.65f);
    return t.d;
}

SoundData huntTrack() {   // stalked: a heartbeat, a rising saw, short stabs
    const float bpm = 66, beat = 60.0f / bpm;
    Track t(beat * 32);
    for (int b = 0; b < 32; b += 2) {
        t.tone(b * beat, 0.22f, [](float x) { return 64.0f - 90.0f * x; }, 0.7f, 0, 13.0f, 0.001f);
        t.tone(b * beat + 0.26f, 0.22f, [](float x) { return 58.0f - 80.0f * x; }, 0.5f, 0, 13.0f, 0.001f);
    }
    t.pad(0, beat * 16, note(-24), 0.25f, 0.15f);
    t.pad(beat * 16, beat * 16.2f, note(-23), 0.25f, 0.15f);
    t.pad(0, beat * 32.1f, note(-12), 0.08f, 0.5f);
    for (int b = 0; b < 8; ++b) t.fm(b * beat * 4 + beat * 3, 1.5f, note(-5 + (b % 3) * 1), 1.01f, 2.0f, 0.06f, 2.5f);
    t.normalize(0.65f);
    return t.d;
}

SoundData chaseTrack() {   // run!
    const float bpm = 150, beat = 60.0f / bpm;
    Track t(beat * 32);
    for (int b = 0; b < 32; ++b) {
        if (b % 2 == 0) t.kick(b * beat, 0.7f);
        t.hat(b * beat + beat * 0.5f, 0.1f);
        if (b % 4 == 2) t.snare(b * beat, 0.22f);
        const float bass[4] = {-24, -24, -21, -22};
        t.saw(b * beat, beat * 0.45f, note(bass[(b / 4) % 4]), 0.16f, 6.0f);
    }
    for (int b = 0; b < 8; ++b) t.saw(b * beat * 4 + beat * 1.5f, beat * 0.6f, note(-5 + (b % 2) * 6), 0.1f, 7.0f);
    t.normalize(0.7f);
    return t.d;
}

SoundData backroomsTrack() {   // the hum of a thousand lights
    const float len = 28.0f;
    Track t(len);
    t.tone(0, len, 120.0f, 0.12f, 0, 0.0f, 0.01f);
    t.tone(0, len, 240.0f, 0.1f, 4, 0.0f, 0.01f);
    t.tone(0, len, 360.0f, 0.04f, 4, 0.0f, 0.01f);
    t.noiseSweep(0, len, 0.07f, [](float) { return 0.8f; }, [](float x) { return 0.3f + 0.3f * std::sin(x * 7.0f); });
    for (int i = 0; i < 6; ++i) t.fm(2 + i * 4.3f, 3.0f, note(7 + (i * 3) % 8) * 2, 1.003f, 0.3f, 0.07f, 1.2f);
    t.normalize(0.5f);
    t.fadeEnds(0.02f);
    return t.d;
}

SoundData gamesTrack() {   // a music-box waltz that is slightly wrong
    const float bpm = 150, beat = 60.0f / bpm;
    Track t(beat * 48);
    const int mel[24] = {7, 4, 0, 4, 7, 12, 11, 7, 4, 7, 11, 14, 12, 8, 5, 8, 12, 15, 14, 11, 7, 11, 14, 7};
    for (int i = 0; i < 24; ++i) t.bell(i * beat * 2 + (i % 3 == 2 ? 0.01f : 0.0f), note(mel[i] - 3) * (i % 7 == 6 ? 1.06f : 1.0f), 0.2f, 4.0f);
    for (int b = 0; b < 48; ++b) if (b % 3 == 0) t.tone(b * beat, 0.3f, note(-24 + ((b / 3) % 4) * 2), 0.25f, 0, 5.0f);
    t.pad(0, beat * 24.2f, note(-17), 0.08f, 0.2f);
    t.pad(beat * 24, beat * 24.2f, note(-20), 0.08f, 0.2f);
    t.normalize(0.55f);
    return t.d;
}

SoundData monsterTrack() {   // you are the nightmare: industrial pulse
    const float bpm = 100, beat = 60.0f / bpm;
    Track t(beat * 32);
    for (int b = 0; b < 32; ++b) {
        if (b % 4 == 0) t.kick(b * beat, 0.8f);
        if (b % 8 == 6) t.kick(b * beat, 0.5f);
        if (b % 4 == 2) t.snare(b * beat, 0.2f);
        t.hat(b * beat + beat * 0.25f, 0.05f);
    }
    t.pad(0, beat * 32.2f, note(-33), 0.35f, 0.2f);
    t.pad(0, beat * 16.1f, note(-21), 0.12f, 0.8f);
    t.pad(beat * 16, beat * 16.2f, note(-22), 0.12f, 0.8f);
    for (int b = 0; b < 8; ++b) t.fm(b * beat * 4, 1.0f, note(-30 + (b % 4) * 3), 1.5f, 2.5f, 0.12f, 3.0f);
    t.normalize(0.7f);
    return t.d;
}

SoundData arenaTrack() {   // action rivalry: fast and bright
    const float bpm = 128, beat = 60.0f / bpm;
    Track t(beat * 32);
    for (int b = 0; b < 32; ++b) {
        t.kick(b * beat, 0.7f);
        t.hat(b * beat + beat * 0.5f, 0.12f);
        if (b % 2 == 1) t.snare(b * beat, 0.2f);
        const float bass[8] = {-24, -24, -22, -22, -19, -19, -22, -22};
        t.saw(b * beat, beat * 0.4f, note(bass[(b / 2) % 8]), 0.15f, 8.0f);
        t.saw(b * beat + beat * 0.5f, beat * 0.3f, note(bass[(b / 2) % 8] + 12), 0.07f, 10.0f);
    }
    t.pad(0, beat * 16.1f, note(-12), 0.1f, 0.7f);
    t.pad(beat * 16, beat * 16.2f, note(-14), 0.1f, 0.7f);
    t.normalize(0.7f);
    return t.d;
}
SoundData monkTrack() {   // Monk Games: a waltz for a music box, a tiptoeing bass and a choir that knows something
    const float beat = 60.0f / 126, bar = beat * 3;
    Track t(bar * 32);
    const int root[8] = {-7, -7, -2, -7, -4, -9, 0, -7};   // semitones from A4, minor in d
    const bool minor[8] = {true, true, true, true, false, false, false, true};
    static const int tune[16][3] = {{5, 99, 8}, {12, 99, 99}, {10, 8, 7}, {8, 5, 99}, {5, 99, 8}, {12, 13, 12}, {10, 99, 7}, {5, 99, 99},
                                    {17, 99, 15}, {13, 99, 12}, {10, 12, 13}, {12, 8, 99}, {10, 99, 8}, {7, 8, 10}, {4, 7, 10}, {5, 99, 99}};
    for (int k = 0; k < 32; ++k) {
        const int r = root[k % 8], third = minor[k % 8] ? 3 : 4;
        const float at = k * bar;
        t.tone(at, beat * 0.9f, note((float)(r - 24 + (k % 2 ? 7 : 0))), 0.34f, 3, 4.0f, 0.004f);
        for (int b = 1; b < 3; ++b) for (const int c : {0, third, 7}) t.fm(at + b * beat, 0.22f, note((float)(r - 12 + c)), 1.0f, 0.5f, 0.07f, 14.0f);
        for (int b = 0; b < 3; ++b) {
            const int n = tune[k % 16][b];
            if (n < 99 && !(k >= 16 && k < 20)) t.bell(at + b * beat, note((float)(n - 5 + 5)), 0.13f, 3.2f);
            if (n < 99 && k >= 24) t.bell(at + (b + 0.5f) * beat, note((float)n + 12), 0.035f, 5.0f);
        }
        if (k % 2 == 0) for (const int c : {0, third, 7}) t.pad(at, bar * 2.2f, note((float)(r - 12 + c)), k < 8 ? 0.03f : 0.06f, 0.15f);
        t.noiseBurst(at + beat, 0.04f, 0.03f, 80.0f, 0.8f, 0.4f);
        t.noiseBurst(at + 2 * beat, 0.04f, 0.03f, 80.0f, 0.8f, 0.4f);
        if (k % 8 == 7) t.tone(at + 2 * beat, 0.4f, note(-31), 0.4f, 0, 7.0f, 0.004f);
    }
    t.normalize(0.62f);
    return t.d;
}
SoundData nexusTrack() {   // the space platform: slow brass over a pulse, and small lights far away
    const float beat = 60.0f / 88, bar = beat * 4;
    Track t(bar * 16);
    const int root[8] = {-9, -9, -13, -11, -9, -6, -1, -2};
    const bool minor[8] = {true, true, false, false, true, false, false, false};
    static const int tune[8][4] = {{3, 99, 7, 99}, {10, 99, 99, 8}, {7, 99, 3, 99}, {5, 99, 99, 99}, {3, 7, 10, 99}, {15, 99, 13, 99}, {11, 99, 8, 99}, {10, 99, 99, 99}};
    for (int k = 0; k < 16; ++k) {
        const int r = root[k % 8], third = minor[k % 8] ? 3 : 4;
        const float at = k * bar;
        for (const int c : {-24, -12, -12 + third, -5}) t.pad(at, bar * 1.12f, note((float)(r + c)), c == -24 ? 0.16f : 0.07f, 0.25f);
        for (int b = 0; b < 8; ++b) t.saw(at + b * beat / 2, beat * 0.4f, note((float)(r - 24 + (b % 4 == 3 ? 7 : 0))), 0.055f, 7.0f);
        for (int b = 0; b < 16; ++b) { const int arp[4] = {0, third, 7, 12}; t.bell(at + b * beat / 4, note((float)(r + 12 + arp[(b * 3) % 4])), b % 4 ? 0.012f : 0.022f, 5.0f); }
        for (int b = 0; b < 4; ++b) {
            const int n = tune[k % 8][b];
            if (n < 99) for (int o = 0; o < 2; ++o) t.saw(at + b * beat, beat * (b == 3 ? 1.0f : 1.8f), note((float)(n - 12 - 12 * o)), k >= 8 ? 0.07f : 0.045f, 1.3f);
        }
        t.kick(at, k >= 4 ? 0.55f : 0.3f);
        if (k >= 4) t.kick(at + beat * 2.5f, 0.35f);
        if (k >= 8) { t.snare(at + beat * 2, 0.10f); for (int b = 0; b < 8; ++b) t.hat(at + b * beat / 2, 0.03f); }
        if (k % 8 == 7) t.noiseBurst(at + 2 * beat, 2 * beat, 0.05f, -1.2f, 0.3f, 0.1f, 1.0f);
    }
    t.normalize(0.62f);
    return t.d;
}
SoundData riftTrack() {   // the war between two worlds: drums, low strings that saw, and horns that climb
    const float beat = 60.0f / 146, bar = beat * 4;
    Track t(bar * 24);
    const int root[8] = {-10, -10, -14, -14, -7, -7, -12, -11};
    const bool minor[8] = {true, true, false, false, true, true, false, false};
    static const int horn[8] = {2, 5, 7, 10, 14, 12, 10, 9};
    for (int k = 0; k < 24; ++k) {
        const int r = root[k % 8], third = minor[k % 8] ? 3 : 4;
        const float at = k * bar;
        const bool full = k >= 4 && !(k >= 16 && k < 18);
        for (int b = 0; b < 8; ++b) {
            const int ost[8] = {0, 0, 7, 0, third, 0, 7, 12};
            t.saw(at + b * beat / 2, beat * 0.42f, note((float)(r - 24 + ost[b])), 0.13f, 6.5f);
            t.saw(at + b * beat / 2, beat * 0.42f, note((float)(r - 12 + ost[b])), 0.05f, 8.0f);
            if (full) t.hat(at + b * beat / 2 + beat / 4, 0.05f);
        }
        t.kick(at, 0.8f);
        t.kick(at + beat * 1.5f, 0.5f);
        if (full) { t.kick(at + beat * 2.5f, 0.6f); t.snare(at + beat, 0.20f); t.snare(at + beat * 3, 0.24f); }
        if (k % 4 == 3) for (int b = 0; b < 6; ++b) t.tone(at + beat * 2.5f + b * beat / 4, 0.25f, [b](float s) { return (120.0f - b * 9) * std::exp(-s * 5); }, 0.30f, 0, 9.0f);
        for (const int c : {-12, -12 + third, -5, 0}) t.pad(at, bar * 1.05f, note((float)(r + c)), full ? 0.055f : 0.035f, 0.06f);
        if (k >= 8) for (int o = 0; o < 3; ++o) t.saw(at, bar * (k % 2 ? 0.95f : 1.0f), note((float)(horn[k % 8] - 12 * o)), o ? 0.055f : 0.03f, 0.55f);
        if (k >= 8 && k % 2) t.saw(at + beat * 3, beat * 0.9f, note((float)(horn[k % 8] + 2 - 12)), 0.05f, 2.0f);
        if (k % 8 == 0) t.noiseBurst(at, 1.6f, 0.16f, 2.2f, 0.7f, 0.2f);
    }
    t.normalize(0.68f);
    return t.d;
}
SoundData horizonTrack() {   // something enormous is behind you: a pulse that never stops, an arpeggio that keeps climbing, and every eighth bar the floor drops away
    const float beat = 60.0f / 164, bar = beat * 4;
    Track t(bar * 32);
    const int root[8] = {-9, -9, -13, -13, -6, -6, -11, -11};
    const bool minor[8] = {true, true, false, false, false, false, false, false};
    static const int arp[16] = {0, 7, 12, 15, 19, 15, 12, 7, 0, 7, 12, 15, 24, 19, 15, 12};
    static const int lead[16] = {15, 0, 0, 14, 0, 0, 12, 0, 10, 0, 12, 0, 14, 0, 15, 17};
    for (int k = 0; k < 32; ++k) {
        const int r = root[k % 8], third = minor[k % 8] ? 3 : 4;
        const float at = k * bar;
        const bool drop = k % 8 == 7, full = k >= 4 && !drop;
        for (int b = 0; b < 16; ++b) {
            const float q = at + b * beat / 4;
            if (b % 4) t.saw(q, beat * 0.22f, note((float)(r - 24)), 0.14f, 9.0f);   // the bass ducks under the drum
            int a = arp[(b + (k % 2) * 3) % 16];
            if (a % 12 == 3) a += third - 3;
            t.saw(q, beat * 0.24f, note((float)(r + a)), (full ? 0.040f : 0.028f) * (b % 4 ? 0.8f : 1.2f), 7.0f);
            if (full && b % 4 == 2) t.hat(q, 0.07f);
            if (full && b % 2) t.hat(q, 0.025f);
        }
        for (int b = 0; b < 4; ++b) { if (!drop) t.kick(at + b * beat, 0.72f); if (full && b % 2) t.snare(at + b * beat, 0.22f); }
        for (const int c : {-12, -5, 0, third}) t.pad(at, bar * 1.05f, note((float)(r + c)), drop ? 0.09f : 0.05f, 0.10f);
        if (k >= 8) for (int b = 0; b < 16; b += 2) if (const int l = lead[(b / 2 + (k % 2) * 8) % 16]) t.saw(at + b * beat / 4, beat * 0.9f, note((float)(-9 + l + (k >= 24 ? 12 : 0))), 0.055f, 2.4f);
        if (drop) { for (int b = 0; b < 12; ++b) t.snare(at + beat + b * beat / 4, 0.05f + 0.018f * b); t.tone(at, bar, [bar](float s) { return 90.0f + 260.0f * s / bar; }, 0.10f, 0, 0.2f); }
        if (k % 8 == 0) { t.noiseBurst(at, 1.8f, 0.18f, 2.0f, 0.7f, 0.2f); t.tone(at, 1.4f, [](float s) { return 70.0f * std::exp(-s * 1.4f) + 26.0f; }, 0.45f, 0, 1.6f); }
    }
    t.normalize(0.68f);
    return t.d;
}
}  // namespace

SoundData makeMusic(int id) {
    switch (id) {
    case MUS_HUB: return hubTrack();
    case MUS_MONK: return monkTrack();
    case MUS_NEXUS: return nexusTrack();
    case MUS_RIFT: return riftTrack();
    case MUS_INCURSION: { SoundData song = loadSong("music/incursion.mp3"); return song.pcm.empty() ? riftTrack() : song; }   // the song is not in the repository: without it, our own piece plays
    case MUS_HORIZON: return horizonTrack();
    case MUS_BASE: return baseTrack();
    case MUS_HUNT: return huntTrack();
    case MUS_CHASE: return chaseTrack();
    case MUS_BACKROOMS: return backroomsTrack();
    case MUS_GAMES: return gamesTrack();
    case MUS_MONSTER: return monsterTrack();
    case MUS_ARENA: return arenaTrack();
    default: return SoundData{};
    }
}
