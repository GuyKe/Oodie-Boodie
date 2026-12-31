// A finished recording (assets/music/*.mp3), decoded once into memory.
#include <algorithm>
#include <cstdlib>
#include <cstring>

#define MINIMP3_IMPLEMENTATION
#define MINIMP3_NO_STDIO
#include "minimp3/minimp3.h"

#include "audio/audio.h"
#include "common/log.h"
#include "render/mesh.h"

SoundData loadSong(const char* asset) {
    SoundData d;
    const Asset a = findAsset(asset);
    if (!a) { LOGI("No such song: %s", asset); return d; }
    static mp3dec_t dec;   // a few kilobytes; only the background thread is ever in here
    mp3dec_init(&dec);
    std::vector<mp3d_sample_t> frame(MINIMP3_MAX_SAMPLES_PER_FRAME);
    d.pcm.reserve(a.size * 8);
    size_t at = 0;
    while (at < a.size) {
        mp3dec_frame_info_t info{};
        const int n = mp3dec_decode_frame(&dec, a.data + at, (int)std::min<size_t>(a.size - at, 1 << 20), frame.data(), &info);
        if (info.frame_bytes <= 0) break;
        at += info.frame_bytes;
        if (n <= 0) continue;
        d.rate = info.hz;
        d.channels = info.channels;
        d.pcm.insert(d.pcm.end(), frame.begin(), frame.begin() + (size_t)n * info.channels);
    }
    // the encoder's silence at both ends would be a hole every time round
    const size_t ch = d.channels, n = d.pcm.size() / ch;
    auto quiet = [&](size_t i) { for (size_t k = 0; k < ch; ++k) if (std::abs((int)d.pcm[i * ch + k]) > 90) return false; return true; };
    size_t from = 0, to = n;
    while (from < to && quiet(from)) ++from;
    while (to > from && quiet(to - 1)) --to;
    d.pcm.erase(d.pcm.begin() + to * ch, d.pcm.end());
    d.pcm.erase(d.pcm.begin(), d.pcm.begin() + from * ch);
    // the last moment runs into the first without a click
    const size_t len = d.pcm.size() / ch, ease = std::min<size_t>(len / 4, d.rate / 100);
    for (size_t i = 0; i < ease; ++i) for (size_t k = 0; k < ch; ++k) { int16_t &p = d.pcm[i * ch + k], &q = d.pcm[(len - 1 - i) * ch + k]; const float g = (float)i / ease; p = (int16_t)(p * g); q = (int16_t)(q * g); }
    d.pcm.shrink_to_fit();
    return d;
}
