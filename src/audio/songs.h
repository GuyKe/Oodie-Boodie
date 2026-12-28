// The three songs of BONGO BATTLE. The band (audio) and the notes you hit (game) are both made from this, so they cannot drift apart.
#pragma once
#include <cmath>

namespace songs {
constexpr int kSongs = 3, kPhrases = 8, kSteps = 16, kBeats = 8;   // a phrase is two bars: 16 eighth notes
struct Song {
    const char* name;
    const char* rival;
    float bpm;
    int root[2][2];                  // semitones from A4: the chord of each bar, in part A and part B
    bool minor[2][2];
    const char* lead[kPhrases];      // '.' nothing, 0-3 one drum, a = 0+3, b = 1+2, c = 0+2, d = 1+3
};
inline const Song kSong[kSongs] = {
    {"SUNNY SIDE SWING", "MELLOW MO", 96, {{-9, -4}, {-2, -9}}, {{false, false}, {false, false}},
     {"0...1...2...1...", "0...2...1...3...", "0.1.2...3...2...", "3...2.1.0.......", "0.0.1...2.2.3...", "3.2.1...0...b...", "0.1.2.3.2...1...", "0.1.2.3.a...a..."}},
    {"COCONUT SHUFFLE", "SLAPJACK", 116, {{-12, -14}, {-16, -14}}, {{true, false}, {false, false}},
     {"0.1.2.1.3...2...", "0..1..2.3...a...", "3.2.3.1.2.0.1...", "0.00..1.2.22..3.", "0.1.2.3.b...b...", "3..2..1.0..1..2.", "01..23..01..3...", "0.2.1.3.a.b.a..."}},
    {"THUNDER IN THE CANOPY", "QUEEN BOOMBA", 134, {{-14, -10}, {-17, -12}}, {{true, false}, {false, true}},
     {"0.12..3.2.10..1.", "0.0.3.3.1.1.2.2.", "012.123.210.a...", "0..3..0.1..2..b.", "01.23.10.32.a.a.", "3.21.0.12.3.b.b.", "0123..3210..c.d.", "0.12.3.a.b.a.b.a"}},
};
inline int root(int song, int phrase, int step) { return kSong[song].root[phrase & 1][step / 8]; }
inline float phraseLen(int song) { return kBeats * 60.0f / kSong[song].bpm; }
inline float stepLen(int song) { return phraseLen(song) / kSteps; }
inline bool on(char c, int lane) {
    switch (c) {
    case '0': case '1': case '2': case '3': return c - '0' == lane;
    case 'a': return lane == 0 || lane == 3;
    case 'b': return lane == 1 || lane == 2;
    case 'c': return lane == 0 || lane == 2;
    case 'd': return lane == 1 || lane == 3;
    default: return false;
    }
}
// every drum is a note of the chord playing underneath, so whatever you hit fits. SND_BONGO is an A4.
inline float pitch(int song, int phrase, int step, int lane) {
    const bool minor = kSong[song].minor[phrase & 1][step / 8];
    const int up[4] = {0, minor ? 3 : 4, 7, 12};
    return std::pow(2.0f, (root(song, phrase, step) + 12 + up[lane]) / 12.0f);
}
}  // namespace songs
