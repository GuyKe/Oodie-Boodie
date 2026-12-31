#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

// Decoded audio, 16-bit. The effects and the synthesised music are mono; a recording has two channels, one sample after the other.
struct SoundData {
    std::vector<int16_t> pcm;
    int rate = 44100;
    int channels = 1;
};

enum SoundId {
    // interface
    SND_SELECT, SND_CONFIRM, SND_BACK, SND_BUZZ, SND_COIN, SND_LEVELUP, SND_QUEST, SND_BEEP, SND_BELL, SND_PICKUP, SND_DROP,
    // body and world
    SND_SLAP, SND_THUD, SND_SPLASH, SND_DOOR, SND_GEN, SND_CRANK, SND_GLASS, SND_CLANG, SND_PICK, SND_ORE, SND_FUSE, SND_ALARM, SND_SONAR, SND_ELEVATOR, SND_CRACK,
    // gore
    SND_SQUELCH, SND_BONE, SND_RIP, SND_SPLAT, SND_SCREAM_A, SND_SCREAM_B, SND_GURGLE, SND_HIT,
    // creatures
    SND_GROWL, SND_ROAR, SND_SHRIEK, SND_HUM, SND_CLICK, SND_SKITTER, SND_HEARTBEAT, SND_BREATH, SND_BITE,
    // gadgets and guns
    SND_SHOT, SND_SHOTGUN, SND_STUN, SND_GRAPPLE, SND_EMPTY, SND_HITMARK,
    // the games
    SND_DOLL, SND_GO, SND_WHISTLE, SND_ROPE,
    SND_DRIP, SND_SQUEAK, SND_FLIES, SND_CRUNCH, SND_TEAR,
    // the dark
    SND_WHISPER, SND_STINGER, SND_BREAKER, SND_GIGGLE, SND_SIREN, SND_RUMBLE, SND_SWELL, SND_MOAN,
    // between worlds
    SND_SPARKLE, SND_BOOM, SND_LAUNCH, SND_LASER, SND_ZAP,
    SND_COUNT
};
enum MusicId { MUS_NONE = -1, MUS_HUB = 0, MUS_BASE, MUS_HUNT, MUS_CHASE, MUS_BACKROOMS, MUS_GAMES, MUS_MONSTER, MUS_ARENA, MUS_MONK, MUS_NEXUS, MUS_RIFT, MUS_INCURSION, MUS_HORIZON, MUS_COUNT };

SoundData makeSfx(int id);       // the synthesised effects
SoundData loadSong(const char* asset);   // an MP3 among the assets, its silent ends cut off so that it loops
SoundData makeMusic(int id);     // the synthesised loops (a few seconds of CPU each: the app builds them on a background thread)

// Mixer + output. On Android the output is an AAudio stream; elsewhere there is no device, but mix() still works
// (used by the tests). Music is synthesised on a background thread so startup does not wait for it.
class Audio {
public:
    ~Audio() { shutdown(); }
    bool init();
    void shutdown();
    void setPaused(bool paused);
    // Crossfade to a looping music track (MUS_NONE fades out).
    void playMusic(int id, float fadeSeconds = 1.5f);
    // pan: -1 (left) .. 1 (right)
    void playSound(int id, float gain = 1.0f, float pitch = 1.0f, float pan = 0.0f);
    void setMasterGain(float g) { master_ = g; }
    void setMusicVolume(float v) { musicVol_ = v; }  // 0..1
    void setSfxVolume(float v) { sfxVol_ = v; }      // 0..1
    void setEcho(float v) { echo_ = v; }             // 0..1: how much the building answers
    // Interleaved stereo float frames at outRate.
    void mix(float* out, int frames, int outRate);

    bool musicReady(int id) const { return id >= 0 && id < MUS_COUNT && musicReady_[id].load(); }
    int currentMusic() const { return wantMusic_; }
    bool soundReady(int id) const { return id >= 0 && id < SND_COUNT && !sounds_[id].pcm.empty(); }
    double musicAt(int id) const { return id >= 0 && id < MUS_COUNT && musicReady_[id].load() ? tracks_[id].pos / tracks_[id].data.rate : -1; }   // seconds into it
    double musicLength(int id) const { return id >= 0 && id < MUS_COUNT && musicReady_[id].load() ? (double)(tracks_[id].data.pcm.size() / tracks_[id].data.channels) / tracks_[id].data.rate : 0; }
    size_t activeVoices() const { return voices_.size(); }

private:
    struct Track {
        SoundData data;
        double pos = 0;
        float gain = 0, target = 0, step = 0;  // gain moves toward target by `step` per output frame
    };
    struct Voice {
        int sound;
        double pos;
        float gain, pitch, pan;
    };
    void buildThread();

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
    std::atomic<float> echo_{0.0f};
    std::vector<float> bus_, comb_[4], pass_[2];     // a small reverb behind the effects
    size_t combAt_[4] = {}, passAt_[2] = {};
    float damp_[4] = {}, wet_ = 0;
    void* stream_ = nullptr;  // AAudioStream*
    int streamRate_ = 48000;
    bool paused_ = false;
};
