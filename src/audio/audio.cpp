#include "audio.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#define MINIMP3_IMPLEMENTATION
#include "minimp3/minimp3.h"

#include "app/asset_blobs.h"
#include "common/log.h"

#ifdef __ANDROID__
#include <aaudio/AAudio.h>
#endif

bool decodeMp3(const uint8_t* data, size_t size, SoundData& out) {
    mp3dec_t dec;
    mp3dec_init(&dec);
    mp3dec_frame_info_t info;
    short pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
    out.pcm.clear();
    out.rate = 0;
    size_t off = 0;
    while (off < size) {
        int samples = mp3dec_decode_frame(&dec, data + off, (int)(size - off), pcm, &info);
        if (info.frame_bytes <= 0) break;
        off += info.frame_bytes;
        if (samples <= 0) continue;
        if (!out.rate) out.rate = info.hz;
        const int ch = std::max(info.channels, 1);
        for (int i = 0; i < samples; ++i) {
            int sum = 0;
            for (int c = 0; c < ch; ++c) sum += pcm[i * ch + c];
            out.pcm.push_back((int16_t)(sum / ch));
        }
    }
    return !out.pcm.empty() && out.rate > 0;
}

bool decodeWav(const uint8_t* d, size_t n, SoundData& out) {
    auto u16 = [&](size_t o) { return (uint32_t)d[o] | ((uint32_t)d[o + 1] << 8); };
    auto u32 = [&](size_t o) { return u16(o) | (u16(o + 2) << 16); };
    if (n < 44 || std::memcmp(d, "RIFF", 4) || std::memcmp(d + 8, "WAVE", 4)) return false;
    size_t off = 12;
    int channels = 0, bits = 0;
    out.pcm.clear();
    while (off + 8 <= n) {
        uint32_t len = u32(off + 4);
        if (!std::memcmp(d + off, "fmt ", 4) && off + 8 + 16 <= n) {
            if (u16(off + 8) != 1) return false;  // PCM only
            channels = (int)u16(off + 10);
            out.rate = (int)u32(off + 12);
            bits = (int)u16(off + 22);
        } else if (!std::memcmp(d + off, "data", 4) && channels > 0 && bits == 16) {
            size_t avail = std::min<size_t>(len, n - off - 8);
            size_t frames = avail / (2 * channels);
            for (size_t i = 0; i < frames; ++i) {
                int sum = 0;
                for (int c = 0; c < channels; ++c) sum += (int16_t)u16(off + 8 + (i * channels + c) * 2);
                out.pcm.push_back((int16_t)(sum / channels));
            }
            return !out.pcm.empty();
        }
        off += 8 + len + (len & 1);
    }
    return false;
}

SoundData makeThump() {
    SoundData s;
    s.rate = 44100;
    const int n = (int)(0.32f * s.rate);
    s.pcm.resize(n);
    double phase = 0;
    uint32_t rng = 12345;
    float lp = 0;
    for (int i = 0; i < n; ++i) {
        float t = (float)i / s.rate;
        float f = 38.0f + 70.0f * std::exp(-t * 22.0f);  // a low body that drops in pitch
        phase += 2.0 * 3.14159265358979 * f / s.rate;
        float body = std::sin((float)phase) * std::exp(-t * 11.0f);
        rng = rng * 1664525u + 1013904223u;
        float noise = ((rng >> 8) / 8388608.0f - 1.0f) * std::exp(-t * 90.0f);  // a short click
        lp += 0.25f * (noise - lp);
        float v = std::clamp(0.95f * body + 0.5f * lp, -1.0f, 1.0f);
        s.pcm[i] = (int16_t)(v * 30000.0f);
    }
    return s;
}

bool Audio::init() {
    static const BlobId kBlips[] = {BLOB_BLIP1, BLOB_BLIP2, BLOB_BLIP3, BLOB_BLIP4, BLOB_BLIP_SWEET, BLOB_EVIL1, BLOB_EVIL2};
    for (int i = 0; i < 7; ++i) {
        Blob b = getBlob(kBlips[i]);
        if (!decodeWav(b.data, b.size, sounds_[i])) LOGW("Could not decode sound %d", i);
    }
    sounds_[SND_THUMP] = makeThump();
    for (int i = SND_SELECT; i < SND_COUNT; ++i) sounds_[i] = makeSfx(i);
    decoder_ = std::thread([this] { decodeMusicThread(); });

#ifdef __ANDROID__
    AAudioStreamBuilder* b = nullptr;
    if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return false;
    AAudioStreamBuilder_setDirection(b, AAUDIO_DIRECTION_OUTPUT);
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setChannelCount(b, 2);
    AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setUsage(b, AAUDIO_USAGE_GAME);
    AAudioStreamBuilder_setDataCallback(
        b,
        [](AAudioStream* st, void* user, void* data, int32_t frames) -> aaudio_data_callback_result_t {
            static_cast<Audio*>(user)->mix((float*)data, frames, AAudioStream_getSampleRate(st));
            return AAUDIO_CALLBACK_RESULT_CONTINUE;
        },
        this);
    AAudioStream* st = nullptr;
    aaudio_result_t r = AAudioStreamBuilder_openStream(b, &st);
    AAudioStreamBuilder_delete(b);
    if (r != AAUDIO_OK) {
        LOGW("Audio output unavailable (%d)", (int)r);
        return false;
    }
    stream_ = st;
    streamRate_ = AAudioStream_getSampleRate(st);
    AAudioStream_requestStart(st);
    LOGI("Audio output: %d Hz", streamRate_);
#endif
    return true;
}

void Audio::decodeMusicThread() {
    static const BlobId ids[MUS_COUNT] = {BLOB_MUSIC_OPENING, BLOB_MUSIC_FRIENDLY, BLOB_MUSIC_MENU, BLOB_MUSIC_RUINS, BLOB_MUSIC_BATTLE, BLOB_MUSIC_BOSS, BLOB_MUSIC_GLOW, BLOB_MUSIC_FINALE};
    for (int i = 0; i < MUS_COUNT && !quit_; ++i) {
        Blob b = getBlob(ids[i]);
        SoundData d;
        const bool wav = b.size > 12 && !std::memcmp(b.data, "RIFF", 4);
        if (wav ? decodeWav(b.data, b.size, d) : decodeMp3(b.data, b.size, d)) {
            tracks_[i].data = std::move(d);
            musicReady_[i] = true;
            LOGI("Music %d decoded: %zu samples at %d Hz", i, tracks_[i].data.pcm.size(), tracks_[i].data.rate);
        } else {
            LOGW("Could not decode music %d", i);
        }
    }
}

void Audio::shutdown() {
    quit_ = true;
#ifdef __ANDROID__
    if (stream_) {
        AAudioStream_requestStop((AAudioStream*)stream_);
        AAudioStream_close((AAudioStream*)stream_);
        stream_ = nullptr;
    }
#endif
    if (decoder_.joinable()) decoder_.join();
}

void Audio::setPaused(bool paused) {
    if (paused == paused_) return;
    paused_ = paused;
#ifdef __ANDROID__
    if (stream_) {
        if (paused) AAudioStream_requestPause((AAudioStream*)stream_);
        else AAudioStream_requestStart((AAudioStream*)stream_);
    }
#endif
}

void Audio::playMusic(int id, float fadeSeconds) {
    std::lock_guard<std::mutex> lock(mu_);
    wantMusic_ = id;
    const float step = 1.0f / std::max(fadeSeconds * streamRate_, 1.0f);
    for (int i = 0; i < MUS_COUNT; ++i) {
        tracks_[i].target = i == id ? 1.0f : 0.0f;
        tracks_[i].step = step;
    }
}

void Audio::playSound(int id, float gain, float pitch) {
    if (id < 0 || id >= SND_COUNT || sounds_[id].pcm.empty()) return;
    std::lock_guard<std::mutex> lock(mu_);
    if (voices_.size() > 32) voices_.erase(voices_.begin());
    voices_.push_back({id, 0.0, gain, pitch});
}

void Audio::mix(float* out, int frames, int outRate) {
    std::fill(out, out + frames * 2, 0.0f);
    std::unique_lock<std::mutex> lock(mu_, std::try_to_lock);
    if (!lock.owns_lock()) return;  // the game thread is changing the voice list: skip this (tiny) block
    const float musicVol = musicVol_.load(), sfxVol = sfxVol_.load();
    for (int t = 0; t < MUS_COUNT; ++t) {
        Track& tr = tracks_[t];
        if (!musicReady_[t].load() || (tr.gain <= 0.0f && tr.target <= 0.0f)) continue;
        const std::vector<int16_t>& pcm = tr.data.pcm;
        const double inc = (double)tr.data.rate / outRate;
        const size_t n = pcm.size();
        for (int i = 0; i < frames; ++i) {
            if (tr.gain < tr.target) tr.gain = std::min(tr.gain + tr.step, tr.target);
            else if (tr.gain > tr.target) tr.gain = std::max(tr.gain - tr.step, tr.target);
            size_t i0 = (size_t)tr.pos;
            float frac = (float)(tr.pos - (double)i0);
            size_t i1 = i0 + 1 < n ? i0 + 1 : 0;
            float s = (pcm[i0] + (pcm[i1] - pcm[i0]) * frac) * (1.0f / 32768.0f) * tr.gain * 0.6f * musicVol;
            out[i * 2] += s;
            out[i * 2 + 1] += s;
            tr.pos += inc;
            if (tr.pos >= (double)n) tr.pos -= (double)n;
        }
    }
    for (size_t v = 0; v < voices_.size();) {
        Voice& vo = voices_[v];
        const std::vector<int16_t>& pcm = sounds_[vo.sound].pcm;
        const double inc = (double)sounds_[vo.sound].rate / outRate * vo.pitch;
        int i = 0;
        for (; i < frames && vo.pos < (double)pcm.size() - 1; ++i) {
            size_t i0 = (size_t)vo.pos;
            float frac = (float)(vo.pos - (double)i0);
            float s = (pcm[i0] + (pcm[i0 + 1] - pcm[i0]) * frac) * (1.0f / 32768.0f) * vo.gain * sfxVol;
            out[i * 2] += s;
            out[i * 2 + 1] += s;
            vo.pos += inc;
        }
        if (vo.pos >= (double)pcm.size() - 1) voices_.erase(voices_.begin() + v);
        else ++v;
    }
    for (int i = 0; i < frames * 2; ++i) out[i] = std::clamp(out[i] * master_, -1.0f, 1.0f);
}
