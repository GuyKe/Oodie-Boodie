#include "audio.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "common/log.h"

#ifdef __ANDROID__
#include <aaudio/AAudio.h>
#endif

bool Audio::init() {
    for (int i = 0; i < SND_BAND0; ++i) sounds_[i] = makeSfx(i);   // the bands take longer: they are built with the music
    decoder_ = std::thread([this] { buildThread(); });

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

void Audio::buildThread() {
    if (!quit_) { tracks_[MUS_HUB].data = makeMusic(MUS_HUB); musicReady_[MUS_HUB] = true; }   // the first one you hear
    for (int i = SND_BAND0; i < SND_COUNT && !quit_; ++i) { sounds_[i] = makeBand((i - SND_BAND0) / 2, (i - SND_BAND0) % 2); bandReady_[i - SND_BAND0] = true; }
    for (int i = MUS_HUB + 1; i < MUS_COUNT && !quit_; ++i) {
        SoundData d = makeMusic(i);
        if (d.pcm.empty()) continue;
        tracks_[i].data = std::move(d);
        musicReady_[i] = true;
        LOGI("Music %d built: %zu samples at %d Hz", i, tracks_[i].data.pcm.size(), tracks_[i].data.rate);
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

void Audio::playSound(int id, float gain, float pitch, float pan) {
    if (id < 0 || id >= SND_COUNT || (id >= SND_BAND0 && !bandReady_[id - SND_BAND0].load()) || sounds_[id].pcm.empty()) return;
    std::lock_guard<std::mutex> lock(mu_);
    if (voices_.size() > 32) {   // drop the oldest, but never the band
        size_t old = 0;
        while (old + 1 < voices_.size() && voices_[old].sound >= SND_BAND0) ++old;
        voices_.erase(voices_.begin() + (long)old);
    }
    voices_.push_back({id, 0.0, gain, pitch, std::clamp(pan, -1.0f, 1.0f)});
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
    bus_.assign((size_t)frames, 0.0f);
    for (size_t v = 0; v < voices_.size();) {
        Voice& vo = voices_[v];
        const std::vector<int16_t>& pcm = sounds_[vo.sound].pcm;
        const double inc = (double)sounds_[vo.sound].rate / outRate * vo.pitch;
        const float ang = (vo.pan + 1.0f) * 0.7853982f, panL = std::cos(ang) * 1.4142f, panR = std::sin(ang) * 1.4142f;
        int i = 0;
        for (; i < frames && vo.pos < (double)pcm.size() - 1; ++i) {
            size_t i0 = (size_t)vo.pos;
            float frac = (float)(vo.pos - (double)i0);
            float s = (pcm[i0] + (pcm[i0 + 1] - pcm[i0]) * frac) * (1.0f / 32768.0f) * vo.gain * sfxVol;
            out[i * 2] += s * panL;
            out[i * 2 + 1] += s * panR;
            bus_[(size_t)i] += s;
            vo.pos += inc;
        }
        if (vo.pos >= (double)pcm.size() - 1) voices_.erase(voices_.begin() + v);
        else ++v;
    }
    // long concrete halls: four combs that lose their highs, two all-passes, a little wider than the source
    static const float kComb[4] = {0.0797f, 0.0911f, 0.1033f, 0.1171f}, kPass[2] = {0.0137f, 0.0053f};
    for (int c = 0; c < 4; ++c) if (comb_[c].size() != (size_t)(kComb[c] * outRate)) { comb_[c].assign((size_t)(kComb[c] * outRate), 0.0f); combAt_[c] = 0; damp_[c] = 0; }
    for (int c = 0; c < 2; ++c) if (pass_[c].size() != (size_t)(kPass[c] * outRate)) { pass_[c].assign((size_t)(kPass[c] * outRate), 0.0f); passAt_[c] = 0; }
    const float echo = echo_.load();
    for (int i = 0; i < frames; ++i) {
        wet_ += (echo - wet_) * 0.0001f;
        float sum[2] = {0, 0};
        for (int c = 0; c < 4; ++c) {
            float& q = comb_[c][combAt_[c]];
            damp_[c] += 0.32f * (q - damp_[c]);
            sum[c & 1] += q;
            q = bus_[(size_t)i] * 0.25f + damp_[c] * 0.80f + 1e-18f;
            if (++combAt_[c] >= comb_[c].size()) combAt_[c] = 0;
        }
        for (int c = 0; c < 2; ++c) {
            float& q = pass_[c][passAt_[c]];
            const float y = q - 0.6f * sum[c];
            q = sum[c] + 0.6f * y;
            sum[c] = y;
            if (++passAt_[c] >= pass_[c].size()) passAt_[c] = 0;
        }
        out[i * 2] += (sum[0] * 0.8f + sum[1] * 0.35f) * wet_;
        out[i * 2 + 1] += (sum[1] * 0.8f + sum[0] * 0.35f) * wet_;
    }
    for (int i = 0; i < frames * 2; ++i) out[i] = std::clamp(out[i] * master_, -1.0f, 1.0f);
}
