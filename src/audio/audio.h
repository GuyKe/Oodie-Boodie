#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

// Decoded mono audio, 16-bit.
struct SoundData {
    std::vector<int16_t> pcm;
    int rate = 44100;
};

bool decodeMp3(const uint8_t* data, size_t size, SoundData& out);  // mono mix-down of any MP3
bool decodeWav(const uint8_t* data, size_t size, SoundData& out);  // 16-bit PCM, mono or stereo (mixed down)
SoundData makeThump();                                              // the low "you got hit" thump, synthesised

SoundData makeSfx(int id);                                          // the synthesised effects (SND_SELECT and up)

enum SoundId {
    SND_BLIP1, SND_BLIP2, SND_BLIP3, SND_BLIP4, SND_BLIP_SWEET, SND_EVIL1, SND_EVIL2, SND_THUMP,
    SND_SELECT, SND_CONFIRM, SND_BACK, SND_HURT, SND_HEAL, SND_SAVE, SND_ENCOUNTER, SND_SHOOT, SND_SLASH, SND_STONE, SND_CHIME, SND_BUZZ,
    SND_SPARE, SND_DEATH, SND_OPEN, SND_DRIP, SND_BELL, SND_COUNT
};
enum MusicId { MUS_NONE = -1, MUS_OPENING = 0, MUS_FRIENDLY, MUS_MENU, MUS_RUINS, MUS_BATTLE, MUS_BOSS, MUS_GLOW, MUS_FINALE, MUS_COUNT };

// Mixer + output. On Android the output is an AAudio stream; elsewhere there is no device, but mix() still works
// (used by the tests). Music is decoded on a background thread so startup does not wait for it.
class Audio {
public:
    ~Audio() { shutdown(); }
    bool init();
    void shutdown();
    void setPaused(bool paused);
    // Crossfade to a looping music track (MUS_NONE fades out).
    void playMusic(int id, float fadeSeconds = 1.5f);
    void playSound(int id, float gain = 1.0f, float pitch = 1.0f);
    void setMasterGain(float g) { master_ = g; }
    void setMusicVolume(float v) { musicVol_ = v; }  // 0..1
    void setSfxVolume(float v) { sfxVol_ = v; }      // 0..1
    // Interleaved stereo float frames at outRate.
    void mix(float* out, int frames, int outRate);

    bool musicReady(int id) const { return id >= 0 && id < MUS_COUNT && musicReady_[id].load(); }
    int currentMusic() const { return wantMusic_; }

private:
    struct Track {
        SoundData data;
        double pos = 0;
        float gain = 0, target = 0, step = 0;  // gain moves toward target by `step` per output frame
    };
    struct Voice {
        int sound;
        double pos;
        float gain, pitch;
    };
    void decodeMusicThread();

    SoundData sounds_[SND_COUNT];
    Track tracks_[MUS_COUNT];
    std::atomic<bool> musicReady_[MUS_COUNT] = {};
    std::vector<Voice> voices_;
    std::mutex mu_;
    std::thread decoder_;
    std::atomic<bool> quit_{false};
    int wantMusic_ = MUS_NONE;
    float master_ = 0.8f;
    std::atomic<float> musicVol_{1.0f}, sfxVol_{1.0f};
    void* stream_ = nullptr;  // AAudioStream*
    int streamRate_ = 48000;
    bool paused_ = false;
};
