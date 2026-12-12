#pragma once
#include <string>

// What the player sets in the spawn area. Saved as a tiny text file so it survives restarts.
enum Cosmetic { COS_NONE = 0, COS_HELMET, COS_TOPHAT, COS_CROWN, COS_EARS, COS_COUNT };
enum GameMode { MODE_FREEPLAY = 0, MODE_INFECTION, MODE_FREEZE, MODE_HIDE, MODE_COUNT };

struct Profile {
    std::string name = "OODIE";
    int cosmetic = COS_NONE;
    int mode = MODE_FREEPLAY;
};

constexpr size_t kMaxNameLength = 12;

std::string sanitizeName(const std::string& raw);          // upper case A-Z 0-9 and '-', at most kMaxNameLength
bool loadProfile(const std::string& path, Profile& out);   // false if missing or unreadable (out untouched)
bool saveProfile(const std::string& path, const Profile& p);
