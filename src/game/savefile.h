#pragma once
#include <cstdint>
#include <string>

// Everything that survives a restart: settings, the avatar, and three save files. A tiny key=value text file.
constexpr int kSaveSlots = 3;
constexpr size_t kMaxNameLen = 10;

struct SaveSlot {
    bool used = false;          // a star has written this file
    std::string name = "OODIE";
    int star = -1;              // last save star (0 ruins, 1 Glowmere, 2 Overlook); -1 = none yet (new game)
    bool tutorialDone = false;
    bool switches = false, gems = false, chime = false;
    uint32_t doneMask = 0;      // Deep encounters finished
    int spared = 0, killed = 0, embers = 0, seconds = 0;
    int hp = 20, maxHp = 20;
    uint32_t seen = 0, sparedMask = 0, killedMask = 0;  // bestiary: by enemy id
    bool ending = false;
};

struct Settings {
    float music = 0.8f, sfx = 1.0f, textSpeed = 1.0f;
    bool gentle = false;
    std::string name = "OODIE";
    int cosmetic = 0;
};

struct SaveFile {
    Settings settings;
    SaveSlot slots[kSaveSlots];
    int lastSlot = 0;
};

std::string sanitizeSaveName(const std::string& raw);  // A-Z 0-9 '-', at most kMaxNameLen
std::string serializeSave(const SaveFile& f);
bool parseSave(const std::string& text, SaveFile& out);   // tolerant: unknown keys are ignored, values are clamped
bool loadSaveFile(const std::string& path, SaveFile& out);
bool writeSaveFile(const std::string& path, const SaveFile& f);   // via a temp file and rename
std::string playTime(int seconds);                        // "1:05:09" / "12:03"
std::string areaName(int star);                           // "THE RUINS", "GLOWMERE", "THE OVERLOOK"
