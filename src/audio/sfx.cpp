#include "synth.h"

using namespace synth;

// The game's sound effects, all synthesised: interface blips, wet gore, creature voices, machinery, guns.
SoundData makeSfx(int id) {
    auto up = [](float t, float a, float b, float k) { return a + (b - a) * (1.0f - std::exp(-t * k)); };
    switch (id) {
    // ------------------------------------------------------------------ interface
    case SND_SELECT: { Synth s(0.08f); s.tone(0, 0.07f, 880.0f, 0.3f, 2, 25.0f); return s.d; }
    case SND_CONFIRM: { Synth s(0.24f); s.tone(0, 0.08f, note(3), 0.35f, 1, 12.0f); s.tone(0.07f, 0.16f, note(10), 0.35f, 1, 9.0f); return s.d; }
    case SND_BACK: { Synth s(0.2f); s.tone(0, 0.08f, note(7), 0.3f, 1, 12.0f); s.tone(0.07f, 0.12f, note(0), 0.3f, 1, 12.0f); return s.d; }
    case SND_BUZZ: { Synth s(0.28f); s.tone(0, 0.25f, 110.0f, 0.4f, 4, 4.0f); s.tone(0, 0.25f, 117.0f, 0.3f, 4, 4.0f); return s.d; }
    case SND_COIN: { Synth s(0.5f); s.fm(0, 0.4f, 1568.0f, 3.5f, 1.2f, 0.3f, 7.0f); s.fm(0.07f, 0.4f, 2093.0f, 3.5f, 1.0f, 0.3f, 7.0f); return s.d; }
    case SND_LEVELUP: { Synth s(1.2f); const int n[5] = {0, 4, 7, 12, 16}; for (int i = 0; i < 5; ++i) s.fm(i * 0.11f, 0.8f, note(n[i]) * 2, 2.0f, 1.0f, 0.28f, 4.0f); return s.d; }
    case SND_QUEST: { Synth s(0.7f); s.fm(0, 0.5f, note(-2), 2.0f, 0.8f, 0.3f, 5.0f); s.fm(0.14f, 0.5f, note(5), 2.0f, 0.8f, 0.3f, 5.0f); s.fm(0.28f, 0.6f, note(12), 2.0f, 0.8f, 0.3f, 4.0f); return s.d; }
    case SND_BEEP: { Synth s(0.2f); s.tone(0, 0.16f, 1000.0f, 0.35f, 0, 6.0f); return s.d; }
    case SND_BELL: { Synth s(2.0f); s.fm(0, 1.9f, 523.0f, 2.76f, 2.0f, 0.4f, 2.2f); return s.d; }
    case SND_PICKUP: { Synth s(0.15f); s.tone(0, 0.12f, [](float t) { return 500.0f + 900.0f * t * 6; }, 0.3f, 0, 12.0f); return s.d; }
    case SND_DROP: { Synth s(0.16f); s.tone(0, 0.14f, [](float t) { return 220.0f * std::exp(-t * 10.0f) + 70.0f; }, 0.45f, 0, 18.0f); s.noiseBurst(0, 0.04f, 0.2f, 60.0f, 0.4f); return s.d; }
    // ------------------------------------------------------------------ body and world
    case SND_SLAP: { Synth s(0.14f); s.noiseBurst(0, 0.1f, 0.5f, 40.0f, 0.25f); s.tone(0, 0.1f, [](float t) { return 150.0f * std::exp(-t * 25.0f) + 60.0f; }, 0.4f, 0, 28.0f); return s.d; }
    case SND_THUD: { Synth s(0.55f); s.tone(0, 0.5f, [](float t) { return 46.0f + 60.0f * std::exp(-t * 20.0f); }, 0.9f, 0, 9.0f); s.noiseBurst(0, 0.12f, 0.5f, 28.0f, 0.18f); return s.d; }
    case SND_SPLASH: {
        Synth s(1.1f);
        s.noiseSweep(0, 1.0f, 0.7f, [](float t) { return 0.5f * std::exp(-t * 2.5f) + 0.06f; }, [](float t) { return std::min(1.0f, t / 0.01f) * std::exp(-t * 3.4f); });
        for (int i = 0; i < 7; ++i) s.tone(0.05f + i * 0.07f, 0.12f, [i](float t) { return 400.0f + i * 130.0f + t * 1500.0f; }, 0.07f, 0, 14.0f);
        s.tone(0, 0.4f, [](float t) { return 60.0f + 40.0f * std::exp(-t * 12.0f); }, 0.5f, 0, 8.0f);
        return s.d;
    }
    case SND_DOOR: {
        Synth s(1.0f);
        s.tone(0, 0.7f, [](float t) { return 180.0f + 220.0f * t; }, 0.22f, 4, 2.0f, 0.1f);
        s.noiseBurst(0, 0.7f, 0.12f, 2.0f, 0.15f);
        s.noiseBurst(0.7f, 0.1f, 0.5f, 30.0f, 0.2f);
        s.tone(0.7f, 0.25f, 60.0f, 0.6f, 0, 10.0f);
        return s.d;
    }
    case SND_GEN: { Synth s(1.0f); s.tone(0, 1.0f, 55.0f, 0.45f, 4, 0.0f, 0.2f); s.tone(0, 1.0f, 82.5f, 0.25f, 3, 0.0f, 0.2f); s.noiseBurst(0, 1.0f, 0.1f, 0.0f, 0.1f); return s.d; }
    case SND_CRANK: { Synth s(0.35f); for (int i = 0; i < 4; ++i) { s.noiseBurst(i * 0.075f, 0.03f, 0.4f, 90.0f, 0.5f, 0.3f); s.tone(i * 0.075f, 0.05f, 900.0f - i * 40, 0.15f, 2, 40.0f); } return s.d; }
    case SND_GLASS: {
        Synth s(1.2f);
        s.noiseBurst(0, 0.15f, 0.8f, 18.0f, 0.9f, 0.2f);
        for (int i = 0; i < 18; ++i) s.tone(0.02f + i * 0.04f, 0.1f, 2500.0f + (i * 977) % 3000, 0.1f, 0, 30.0f, 0.001f);
        s.noiseSweep(0.1f, 1.0f, 0.2f, [](float) { return 0.9f; }, [](float t) { return std::exp(-t * 6.0f) * (std::sin(t * 90.0f) > 0.7f ? 1.0f : 0.1f); });
        return s.d;
    }
    case SND_CLANG: { Synth s(1.2f); s.fm(0, 1.1f, 311.0f, 1.41f, 3.0f, 0.4f, 3.0f); s.fm(0, 0.8f, 623.0f, 2.3f, 2.0f, 0.2f, 5.0f); s.noiseBurst(0, 0.03f, 0.5f, 100.0f, 0.8f); return s.d; }
    case SND_PICK: { Synth s(0.4f); s.noiseBurst(0, 0.02f, 0.7f, 150.0f, 0.9f); s.fm(0, 0.35f, 1760.0f, 1.9f, 1.5f, 0.35f, 14.0f); s.tone(0, 0.08f, 140.0f, 0.4f, 0, 30.0f); return s.d; }
    case SND_ORE: { Synth s(0.6f); s.noiseBurst(0, 0.5f, 0.6f, 9.0f, 0.3f); for (int i = 0; i < 6; ++i) s.tone(0.05f + i * 0.06f, 0.05f, 300.0f + i * 90, 0.1f, 0, 40.0f); return s.d; }
    case SND_FUSE: { Synth s(0.6f); s.noiseBurst(0, 0.12f, 0.7f, 20.0f, 0.8f, 0.05f); s.tone(0, 0.4f, [](float t) { return 800.0f * std::exp(-t * 6.0f) + 100.0f; }, 0.3f, 4, 8.0f); s.tone(0.12f, 0.3f, note(-5), 0.25f, 0, 6.0f); return s.d; }
    case SND_ALARM: { Synth s(1.6f); for (int i = 0; i < 4; ++i) s.tone(i * 0.4f, 0.38f, [](float t) { return 640.0f + 280.0f * (t > 0.19f ? 1 : 0); }, 0.3f, 1, 0.0f, 0.01f); return s.d; }
    case SND_SONAR: {
        Synth s(3.0f);
        for (int k = 0; k < 4; ++k) s.tone(k * 0.5f, 1.6f, [](float t) { return 1320.0f - 220.0f * t; }, 0.4f / (1 + k * 1.6f), 0, 2.2f, 0.005f);
        s.tone(0, 2.5f, 55.0f, 0.3f, 0, 2.0f, 0.2f);
        return s.d;
    }
    case SND_ELEVATOR: { Synth s(1.4f); s.fm(0, 1.3f, 988.0f, 2.0f, 0.6f, 0.4f, 2.5f); s.fm(0.5f, 0.9f, 740.0f, 2.0f, 0.6f, 0.4f, 3.0f); return s.d; }
    case SND_CRACK: { Synth s(0.5f); s.noiseBurst(0, 0.05f, 0.9f, 60.0f, 0.9f, 0.15f); s.tone(0, 0.1f, [](float t) { return 900.0f - t * 6000; }, 0.3f, 3, 30.0f); s.noiseBurst(0.05f, 0.3f, 0.2f, 12.0f, 0.2f); return s.d; }
    // ------------------------------------------------------------------ gore
    case SND_SQUELCH: {
        Synth s(0.6f);
        s.noiseSweep(0, 0.5f, 1.0f, [](float t) { return 0.3f - 0.26f * t * 2; }, [](float t) { return std::min(1.0f, t / 0.01f) * std::exp(-t * 6.0f) * (0.6f + 0.4f * std::sin(t * 120.0f)); });
        s.tone(0, 0.3f, [](float t) { return 150.0f - 100.0f * t * 3; }, 0.5f, 0, 6.0f);
        for (int i = 0; i < 4; ++i) s.tone(0.06f + 0.07f * i, 0.07f, [i](float t) { return 300.0f + 200.0f * i - 700.0f * t; }, 0.14f, 0, 25.0f);
        return s.d;
    }
    case SND_BONE: {
        Synth s(0.5f);
        s.noiseBurst(0, 0.03f, 0.9f, 140.0f, 0.9f, 0.25f);
        s.tone(0, 0.08f, [](float t) { return 700.0f - 4000.0f * t; }, 0.4f, 3, 30.0f, 0.001f);
        s.noiseBurst(0.07f, 0.03f, 0.7f, 140.0f, 0.8f, 0.25f);
        s.tone(0.07f, 0.06f, [](float t) { return 500.0f - 3000.0f * t; }, 0.35f, 3, 35.0f, 0.001f);
        s.tone(0, 0.2f, 90.0f, 0.4f, 0, 14.0f);
        return s.d;
    }
    case SND_RIP: {
        Synth s(1.3f);
        s.noiseSweep(0, 1.2f, 0.9f, [](float t) { return 0.35f - 0.1f * t; }, [](float t) { return std::min(1.0f, t / 0.04f) * std::exp(-t * 1.6f) * (0.55f + 0.45f * std::fabs(std::sin(t * 55.0f))); });
        s.voice(0, 1.1f, [](float t) { return 70.0f - 20.0f * t; }, [](float) { return 350.0f; }, [](float) { return 700.0f; }, 0.2f, [](float t) { return std::exp(-t * 1.8f); }, 1.0f);
        for (int i = 0; i < 5; ++i) { s.tone(0.15f + i * 0.17f, 0.05f, 300.0f + 80.0f * i, 0.18f, 3, 40.0f); s.noiseBurst(0.15f + i * 0.17f, 0.05f, 0.5f, 60.0f, 0.5f); }
        s.tone(0.9f, 0.3f, [](float t) { return 100.0f - 150.0f * t; }, 0.5f, 0, 8.0f);
        return s.d;
    }
    case SND_SPLAT: {
        Synth s(0.6f);
        s.noiseBurst(0, 0.35f, 0.9f, 12.0f, 0.35f);
        s.tone(0, 0.35f, [](float t) { return 85.0f - 90.0f * t; }, 0.8f, 0, 9.0f);
        s.noiseBurst(0, 0.02f, 0.8f, 150.0f, 0.9f);
        for (int i = 0; i < 6; ++i) s.noiseBurst(0.1f + i * 0.05f, 0.05f, 0.25f, 40.0f, 0.3f);
        return s.d;
    }
    case SND_SCREAM_A: {
        Synth s(1.3f);
        s.voice(0, 1.2f, [](float t) { return 520.0f + 500.0f * std::min(t * 5.0f, 1.0f) + 40.0f * std::sin(t * 40.0f) - 150.0f * t; }, [](float t) { return 900.0f + 300.0f * t; },
                [](float t) { return 1900.0f - 400.0f * t; }, 0.3f, [](float t) { return std::min(1.0f, t / 0.03f) * std::exp(-t * 1.5f); }, 0.6f);
        return s.d;
    }
    case SND_SCREAM_B: {
        Synth s(1.5f);
        s.voice(0, 1.4f, [](float t) { return 300.0f + 380.0f * std::min(t * 4.0f, 1.0f) + 30.0f * std::sin(t * 31.0f) - 100.0f * t; }, [](float t) { return 700.0f + 200.0f * std::sin(t * 6.0f); },
                [](float) { return 1300.0f; }, 0.3f, [](float t) { return std::min(1.0f, t / 0.05f) * std::exp(-t * 1.2f); }, 0.7f);
        return s.d;
    }
    case SND_GURGLE: {
        Synth s(1.0f);
        s.voice(0, 0.9f, [](float t) { return 95.0f + 30.0f * std::sin(t * 25.0f); }, [](float) { return 400.0f; }, [](float) { return 800.0f; }, 0.3f, [](float t) { return std::exp(-t * 2.5f); }, 1.0f);
        for (int i = 0; i < 9; ++i) s.tone(i * 0.09f, 0.08f, [i](float t) { return 200.0f + 90.0f * (i % 3) + 900.0f * t; }, 0.1f, 0, 20.0f);
        s.noiseSweep(0, 0.9f, 0.3f, [](float) { return 0.2f; }, [](float t) { return std::exp(-t * 2.0f) * (0.5f + 0.5f * std::sin(t * 60.0f)); });
        return s.d;
    }
    case SND_HIT: { Synth s(0.25f); s.noiseBurst(0, 0.08f, 0.7f, 35.0f, 0.3f); s.tone(0, 0.18f, [](float t) { return 110.0f * std::exp(-t * 14.0f) + 55.0f; }, 0.8f, 0, 12.0f); return s.d; }
    // ------------------------------------------------------------------ creatures
    case SND_GROWL: {
        Synth s(1.4f);
        s.voice(0, 1.3f, [](float t) { return 62.0f + 14.0f * std::sin(t * 18.0f) + 12.0f * t; }, [](float t) { return 380.0f + 150.0f * std::sin(t * 3.0f); }, [](float) { return 900.0f; }, 0.35f,
                [](float t) { return std::min(1.0f, t / 0.15f) * std::exp(-t * 1.1f); }, 1.0f);
        return s.d;
    }
    case SND_ROAR: {
        Synth s(2.0f);
        s.voice(0, 1.9f, [](float t) { return 120.0f - 55.0f * t + 20.0f * std::sin(t * 30.0f); }, [](float t) { return 500.0f + 700.0f * std::min(t * 2.0f, 1.0f); }, [](float t) { return 1200.0f + 500.0f * t; }, 0.45f,
                [](float t) { return std::min(1.0f, t / 0.08f) * std::exp(-t * 0.9f); }, 1.0f);
        s.noiseBurst(0, 1.8f, 0.25f, 1.2f, 0.25f);
        s.tone(0, 1.5f, 38.0f, 0.4f, 0, 1.0f, 0.1f);
        return s.d;
    }
    case SND_SHRIEK: {   // the jump-scare
        Synth s(1.5f);
        s.voice(0, 1.3f, [](float t) { return 700.0f + 900.0f * std::min(t * 6.0f, 1.0f) + 60.0f * std::sin(t * 70.0f); }, [](float) { return 1700.0f; }, [](float) { return 2900.0f; }, 0.4f,
                [](float t) { return std::min(1.0f, t / 0.01f) * std::exp(-t * 1.6f); }, 0.8f);
        s.noiseBurst(0, 0.5f, 0.6f, 3.0f, 0.7f);
        s.tone(0, 0.5f, [](float t) { return 50.0f + 80.0f * std::exp(-t * 16.0f); }, 0.9f, 0, 4.0f);
        return s.d;
    }
    case SND_HUM: {   // something humming in the dark
        Synth s(2.4f);
        s.tone(0, 2.4f, [](float t) { return 98.0f + 6.0f * std::sin(t * 2.0f); }, 0.3f, 0, 0.0f, 0.4f);
        s.tone(0, 2.4f, [](float t) { return 147.0f + 8.0f * std::sin(t * 2.3f); }, 0.2f, 0, 0.0f, 0.4f);
        s.tone(0, 2.4f, [](float t) { return 233.0f + 8.0f * std::sin(t * 3.1f); }, 0.1f, 3, 0.0f, 0.6f);
        s.fadeEnds(0.3f);
        return s.d;
    }
    case SND_CLICK: { Synth s(0.45f); for (int i = 0; i < 3; ++i) { s.noiseBurst(i * 0.13f, 0.02f, 0.6f, 160.0f, 0.7f, 0.3f); s.tone(i * 0.13f, 0.05f, 1200.0f + i * 150, 0.15f, 2, 50.0f); } return s.d; }
    case SND_SKITTER: { Synth s(0.8f); for (int i = 0; i < 22; ++i) s.noiseBurst(i * 0.034f, 0.012f, 0.35f * (0.6f + 0.4f * std::sin(i * 1.3f)), 200.0f, 0.8f, 0.3f); return s.d; }
    case SND_HEARTBEAT: { Synth s(0.7f); s.tone(0, 0.2f, [](float t) { return 70.0f - 100.0f * t; }, 0.9f, 0, 14.0f); s.tone(0.22f, 0.2f, [](float t) { return 62.0f - 90.0f * t; }, 0.6f, 0, 14.0f); return s.d; }
    case SND_BREATH: { Synth s(1.8f); s.noiseSweep(0, 1.7f, 0.35f, [](float t) { return 0.04f + 0.1f * std::sin(t * 1.8f) * std::sin(t * 1.8f); }, [](float t) { return std::sin(t * 1.8f) > 0 ? std::sin(t * 1.8f) : 0.0f; }); return s.d; }
    case SND_BITE: { Synth s(0.6f); s.noiseBurst(0, 0.06f, 0.9f, 60.0f, 0.9f, 0.2f); s.tone(0, 0.3f, [](float t) { return 220.0f * std::exp(-t * 9.0f) + 45.0f; }, 0.8f, 0, 8.0f); s.noiseBurst(0.05f, 0.3f, 0.5f, 10.0f, 0.3f);
                       s.tone(0.08f, 0.05f, 400.0f, 0.2f, 3, 40.0f); return s.d; }
    case SND_DRIP: { Synth s(0.5f); s.tone(0, 0.09f, [](float t) { return 900.0f + 5200.0f * t; }, 0.35f, 0, 24.0f); s.tone(0.05f, 0.35f, 1350.0f, 0.10f, 0, 12.0f); return s.d; }
    case SND_SQUEAK: { Synth s(0.5f); for (int i = 0; i < 3; ++i) s.tone(i * 0.11f, 0.08f, [i](float t) { return 2600.0f + i * 260.0f + 700.0f * std::sin(t * 60.0f); }, 0.22f, 1, 14.0f); return s.d; }
    case SND_FLIES: { Synth s(1.6f); for (int i = 0; i < 3; ++i) s.tone(i * 0.2f, 1.2f, [i](float t) { return 190.0f + i * 37.0f + 24.0f * std::sin(t * (7.0f + i * 3)); }, 0.10f, 3, 1.2f, 0.2f); return s.d; }
    case SND_CRUNCH: { Synth s(0.7f); for (int i = 0; i < 9; ++i) s.noiseBurst(i * 0.026f, 0.035f, 0.9f - i * 0.06f, 70.0f, 0.75f, 0.15f); s.tone(0, 0.35f, [](float t) { return 160.0f * std::exp(-t * 14.0f) + 42.0f; }, 0.9f, 0, 9.0f); s.noiseBurst(0.12f, 0.45f, 0.5f, 8.0f, 0.22f); return s.d; }
    case SND_TEAR: { Synth s(0.8f); s.noiseSweep(0, 0.75f, 0.8f, [](float t) { return 0.18f + 0.5f * t; }, [](float t) { return (0.35f + 0.65f * std::fabs(std::sin(t * 85.0f))) * std::min(1.0f, t / 0.05f) * std::exp(-t * 2.2f); }); s.tone(0, 0.5f, [](float t) { return 95.0f - 60.0f * t; }, 0.3f, 3, 4.0f); return s.d; }
    // ------------------------------------------------------------------ gadgets and guns
    case SND_SHOT: { Synth s(0.5f); s.noiseBurst(0, 0.18f, 0.9f, 22.0f, 0.7f); s.tone(0, 0.2f, [](float t) { return 380.0f * std::exp(-t * 30.0f) + 70.0f; }, 0.7f, 0, 18.0f); s.noiseBurst(0.02f, 0.3f, 0.2f, 8.0f, 0.15f); return s.d; }
    case SND_SHOTGUN: { Synth s(0.9f); s.noiseBurst(0, 0.35f, 1.0f, 10.0f, 0.6f); s.tone(0, 0.35f, [](float t) { return 220.0f * std::exp(-t * 20.0f) + 45.0f; }, 0.9f, 0, 9.0f); s.noiseBurst(0.04f, 0.6f, 0.3f, 5.0f, 0.1f); return s.d; }
    case SND_STUN: { Synth s(0.5f); s.tone(0, 0.45f, [](float t) { return 150.0f + 80.0f * std::sin(t * 90.0f); }, 0.3f, 4, 3.0f); s.noiseBurst(0, 0.45f, 0.4f, 3.0f, 0.9f, 0.1f); return s.d; }
    case SND_GRAPPLE: { Synth s(0.7f); s.noiseSweep(0, 0.4f, 0.5f, [](float t) { return 0.05f + t * 0.6f; }, [](float t) { return std::min(1.0f, t * 12.0f) * std::exp(-t * 6.0f); }); s.tone(0.35f, 0.25f, [](float t) { return 400.0f * std::exp(-t * 14.0f); }, 0.4f, 3, 14.0f); s.noiseBurst(0.35f, 0.04f, 0.6f, 80.0f, 0.8f); return s.d; }
    case SND_EMPTY: { Synth s(0.1f); s.noiseBurst(0, 0.015f, 0.6f, 200.0f, 0.9f, 0.4f); s.tone(0, 0.04f, 1800.0f, 0.1f, 2, 60.0f); return s.d; }
    case SND_HITMARK: { Synth s(0.1f); s.tone(0, 0.07f, 1500.0f, 0.3f, 2, 40.0f, 0.001f); return s.d; }
    // ------------------------------------------------------------------ the games
    // ------------------------------------------------------------------ the dark
    case SND_WHISPER: {   // words you cannot quite make out
        Synth s(1.7f);
        for (int i = 0; i < 7; ++i) { const float a = 0.06f + i * 0.21f, hi = 0.35f + 0.25f * ((i * 5) % 3); s.noiseSweep(a, 0.17f + 0.05f * (i % 3), 0.55f, [hi](float t) { return hi * (0.6f + 2.0f * t); }, [](float t) { return std::sin(std::min(1.0f, t / 0.17f) * 3.14f); }); if (i % 2) s.noiseBurst(a + 0.15f, 0.07f, 0.35f, 30.0f, 0.95f, 0.5f); }
        s.normalize(0.75f);
        return s.d;
    }
    case SND_STINGER: {   // a string section falling down the stairs
        Synth s(2.6f);
        static const float f[7] = {311, 330, 466, 493, 740, 784, 1109};
        for (int i = 0; i < 7; ++i) { const float b = f[i]; s.tone(0, 2.5f, [b, i](float t) { return b * (1.0f + 0.05f * std::min(1.0f, t * 9.0f)) * (1 + 0.012f * std::sin(t * (31.0f + i * 5))); }, 0.16f, 4, 1.7f, 0.006f); }
        s.tone(0, 1.6f, [](float t) { return 38.0f + 70.0f * std::exp(-t * 13.0f); }, 0.9f, 0, 2.2f);
        s.noiseBurst(0, 0.35f, 0.6f, 9.0f, 0.5f);
        s.normalize(0.95f);
        return s.d;
    }
    case SND_BREAKER: {   // a big relay falls open
        Synth s(1.4f);
        s.noiseBurst(0, 0.04f, 1.0f, 60.0f, 0.8f, 0.05f);
        s.tone(0, 0.7f, [](float t) { return 44.0f + 95.0f * std::exp(-t * 26.0f); }, 0.95f, 0, 5.5f);
        s.fm(0.01f, 1.2f, 143.0f, 2.76f, 2.0f, 0.3f, 4.0f);
        s.noiseBurst(0.05f, 0.5f, 0.2f, 7.0f, 0.1f);
        return s.d;
    }
    case SND_GIGGLE: {   // a very small child, or something that has heard one
        Synth s(1.5f);
        for (int i = 0; i < 6; ++i) { const float b = 520.0f - i * 26.0f + (i % 2) * 45.0f; s.voice(i * 0.155f, 0.13f, [b](float t) { return b + 900.0f * t - 5200.0f * t * t; }, [](float) { return 980.0f; }, [](float) { return 2500.0f; }, 0.5f, [](float t) { return std::min(1.0f, t / 0.02f) * std::exp(-t * 9.0f); }, 0.35f); }
        s.normalize(0.7f);
        return s.d;
    }
    case SND_SIREN: {
        Synth s(4.0f);
        for (int k = 0; k < 2; ++k) s.tone(0, 3.95f, [k](float t) { return (k ? 1.012f : 1.0f) * (290.0f + 260.0f * std::sin(std::min(t, 3.95f) * 0.795f)); }, 0.22f, 4, 0.0f, 0.25f);
        s.fadeEnds(0.2f);
        return s.d;
    }
    case SND_RUMBLE: {   // something very big turns over, far below
        Synth s(4.5f);
        s.noiseSweep(0, 4.4f, 5.0f, [](float) { return 0.006f; }, [](float t) { const float k = std::sin(std::min(1.0f, t / 4.4f) * 3.14159f); return k * k; });
        s.tone(0, 4.4f, [](float t) { return 34.0f + 4.0f * std::sin(t * 2.1f); }, 0.35f, 0, 0.0f, 1.6f);
        s.fadeEnds(0.4f);
        s.normalize(0.85f);
        return s.d;
    }
    case SND_SPARKLE: {   // a ring of sparks: crackle that swirls, and glass far inside it
        Synth s(1.6f);
        s.noiseSweep(0, 1.5f, 0.5f, [](float t) { return 0.35f + 0.3f * std::sin(t * 26); }, [](float t) { return std::min(1.0f, t * 6) * std::exp(-t * 1.8f) * (0.6f + 0.4f * std::sin(t * 60)); });
        for (int i = 0; i < 14; ++i) s.fm(0.03f + i * 0.075f, 0.3f, 1400.0f + 230.0f * ((i * 5) % 9), 2.7f, 1.2f, 0.07f, 14.0f);
        s.tone(0, 1.4f, [](float t) { return 150.0f + 210.0f * t; }, 0.10f, 4, 1.8f, 0.05f);
        s.normalize(0.75f);
        return s.d;
    }
    case SND_BOOM: {   // a very large explosion a long way off
        Synth s(3.0f);
        s.noiseSweep(0, 2.9f, 3.2f, [](float t) { return 0.02f + 0.30f * std::exp(-t * 7); }, [](float t) { return std::min(1.0f, t * 90) * std::exp(-t * 1.9f); });
        s.tone(0, 1.6f, [](float t) { return 30.0f + 72.0f * std::exp(-t * 7); }, 0.75f, 0, 2.4f);
        s.noiseBurst(0, 0.10f, 0.6f, 40.0f, 0.8f, 0.1f);
        for (int i = 0; i < 7; ++i) s.noiseBurst(0.35f + i * 0.21f, 0.16f, 0.22f, 22.0f, 0.12f);
        s.normalize(0.95f);
        return s.d;
    }
    case SND_LAUNCH: {   // a missile leaves
        Synth s(2.4f);
        s.noiseSweep(0, 2.3f, 1.3f, [](float t) { return 0.05f + 0.22f * std::min(1.0f, t * 1.2f); }, [](float t) { return std::min(1.0f, t * 9) * std::exp(-std::max(0.0f, t - 0.5f) * 1.7f); });
        s.tone(0, 2.2f, [](float t) { return 58.0f + 90.0f * t; }, 0.22f, 4, 1.2f, 0.06f);
        s.noiseBurst(0, 0.12f, 0.8f, 30.0f, 0.5f);
        s.normalize(0.85f);
        return s.d;
    }
    case SND_LASER: {   // a beam that hums
        Synth s(0.5f);
        s.tone(0, 0.48f, [](float t) { return 420.0f - 260.0f * t + 24.0f * std::sin(t * 190); }, 0.28f, 4, 4.0f);
        s.tone(0, 0.48f, [](float t) { return 844.0f - 540.0f * t; }, 0.16f, 0, 5.0f);
        s.noiseBurst(0, 0.4f, 0.12f, 6.0f, 0.7f, 0.3f);
        s.normalize(0.6f);
        return s.d;
    }
    case SND_ZAP: {
        Synth s(0.25f);
        s.tone(0, 0.24f, [](float t) { return 1500.0f * std::exp(-t * 14) + 140.0f; }, 0.4f, 1, 12.0f);
        s.noiseBurst(0, 0.12f, 0.35f, 28.0f, 0.9f, 0.4f);
        s.normalize(0.7f);
        return s.d;
    }
    case SND_SWELL: {   // rises and stops dead
        Synth s(2.6f);
        for (int i = 0; i < 5; ++i) { const float b = 180.0f * (1.0f + i * 0.333f); s.tone(0, 2.45f, [b, i](float t) { return b * (1.0f + 0.13f * t * t / 6.0f * (1 + i * 0.4f)); }, 0.013f, 4, -1.25f, 0.6f); }
        s.noiseSweep(0, 2.45f, 0.35f, [](float t) { return 0.02f + 0.2f * t; }, [](float t) { return std::pow(t / 2.45f, 2.5f); });
        s.normalize(0.8f);
        return s.d;
    }
    case SND_MOAN: {   // far down the hall, and not quite a person
        Synth s(3.2f);
        s.voice(0, 3.1f, [](float t) { return 128.0f - 16.0f * t + 7.0f * std::sin(t * 5.0f); }, [](float t) { return 430.0f + 170.0f * std::sin(t * 1.4f); }, [](float) { return 950.0f; }, 0.5f, [](float t) { return std::sin(std::min(1.0f, t / 3.1f) * 3.14159f); }, 0.5f);
        s.normalize(0.7f);
        return s.d;
    }
    case SND_DOLL: {   // a child's chant, music-box notes
        Synth s(1.6f);
        const int n[8] = {7, 4, 4, 5, 2, 2, 0, 2};
        for (int i = 0; i < 8; ++i) s.fm(i * 0.19f, 0.5f, note(n[i]) * 1.0f, 3.0f, 1.2f, 0.28f, 5.0f);
        return s.d;
    }
    case SND_GO: { Synth s(0.8f); s.fm(0, 0.7f, 1046.0f, 2.0f, 1.0f, 0.35f, 5.0f); s.fm(0.12f, 0.7f, 1568.0f, 2.0f, 1.0f, 0.3f, 5.0f); return s.d; }
    case SND_WHISTLE: { Synth s(0.9f); s.tone(0, 0.8f, [](float t) { return 2400.0f + 120.0f * std::sin(t * 55.0f); }, 0.3f, 0, 1.5f, 0.02f); s.noiseBurst(0, 0.8f, 0.12f, 1.5f, 0.9f, 0.1f); return s.d; }
    case SND_ROPE: { Synth s(0.7f); s.noiseSweep(0, 0.65f, 0.7f, [](float t) { return 0.04f + 0.25f * std::sin(t * 4.8f) * std::sin(t * 4.8f); }, [](float t) { return std::sin(t * 4.8f) * std::sin(t * 4.8f); }); return s.d; }
    default: { Synth s(0.05f); (void)up; return s.d; }
    }
}
