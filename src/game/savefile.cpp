#include "savefile.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

std::string sanitizeSaveName(const std::string& raw) {
    std::string out;
    for (char c : raw) {
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-') out.push_back(c);
        if (out.size() >= kMaxNameLen) break;
    }
    return out;
}

std::string serializeSave(const SaveFile& f) {
    std::ostringstream o;
    o << "primal_soul_save 1\n";
    o << "music " << f.settings.music << "\nsfx " << f.settings.sfx << "\ntext " << f.settings.textSpeed << "\ngentle " << (int)f.settings.gentle << "\n";
    o << "name " << (f.settings.name.empty() ? "OODIE" : f.settings.name) << "\ncosmetic " << f.settings.cosmetic << "\nlast " << f.lastSlot << "\n";
    for (int i = 0; i < kSaveSlots; ++i) {
        const SaveSlot& s = f.slots[i];
        if (!s.used) continue;
        o << "slot " << i << " " << (s.name.empty() ? "OODIE" : s.name) << " " << s.star << " " << (int)s.tutorialDone << " " << (int)s.switches << " " << (int)s.gems << " " << (int)s.chime
          << " " << s.doneMask << " " << s.spared << " " << s.killed << " " << s.embers << " " << s.seconds << " " << s.hp << " " << s.maxHp << " " << s.seen << " " << s.sparedMask << " "
          << s.killedMask << " " << (int)s.ending << "\n";
    }
    return o.str();
}

bool parseSave(const std::string& text, SaveFile& out) {
    std::istringstream in(text);
    std::string line;
    if (!std::getline(in, line) || line.rfind("primal_soul_save", 0) != 0) return false;
    SaveFile f;
    while (std::getline(in, line)) {
        std::istringstream ls(line);
        std::string key;
        ls >> key;
        if (key == "music") ls >> f.settings.music;
        else if (key == "sfx") ls >> f.settings.sfx;
        else if (key == "text") ls >> f.settings.textSpeed;
        else if (key == "gentle") { int v = 0; ls >> v; f.settings.gentle = v != 0; }
        else if (key == "name") { std::string n; ls >> n; n = sanitizeSaveName(n); if (!n.empty()) f.settings.name = n; }
        else if (key == "cosmetic") ls >> f.settings.cosmetic;
        else if (key == "last") ls >> f.lastSlot;
        else if (key == "slot") {
            int i = -1;
            ls >> i;
            if (i < 0 || i >= kSaveSlots) continue;
            SaveSlot s;
            int tut = 0, sw = 0, gm = 0, ch = 0, en = 0;
            std::string n;
            ls >> n >> s.star >> tut >> sw >> gm >> ch >> s.doneMask >> s.spared >> s.killed >> s.embers >> s.seconds >> s.hp >> s.maxHp >> s.seen >> s.sparedMask >> s.killedMask >> en;
            if (ls.fail()) continue;
            s.used = true;
            s.name = sanitizeSaveName(n).empty() ? "OODIE" : sanitizeSaveName(n);
            s.tutorialDone = tut != 0; s.switches = sw != 0; s.gems = gm != 0; s.chime = ch != 0; s.ending = en != 0;
            s.star = std::clamp(s.star, -1, 3);
            s.maxHp = std::clamp(s.maxHp, 10, 99);
            s.hp = std::clamp(s.hp, 1, s.maxHp);
            s.spared = std::max(0, s.spared); s.killed = std::max(0, s.killed); s.embers = std::max(0, s.embers); s.seconds = std::max(0, s.seconds);
            f.slots[i] = s;
        }
    }
    f.settings.music = std::clamp(f.settings.music, 0.0f, 1.0f);
    f.settings.sfx = std::clamp(f.settings.sfx, 0.0f, 1.0f);
    f.settings.textSpeed = std::clamp(f.settings.textSpeed, 0.5f, 2.0f);
    f.settings.cosmetic = std::clamp(f.settings.cosmetic, 0, 4);
    f.lastSlot = std::clamp(f.lastSlot, 0, kSaveSlots - 1);
    out = f;
    return true;
}

bool loadSaveFile(const std::string& path, SaveFile& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::stringstream ss;
    ss << in.rdbuf();
    return parseSave(ss.str(), out);
}

bool writeSaveFile(const std::string& path, const SaveFile& f) {
    const std::string tmp = path + ".tmp";
    {
        std::ofstream o(tmp, std::ios::binary | std::ios::trunc);
        if (!o) return false;
        o << serializeSave(f);
        if (!o) return false;
    }
    return std::rename(tmp.c_str(), path.c_str()) == 0;
}

std::string playTime(int seconds) {
    char b[32];
    const int h = seconds / 3600, m = (seconds / 60) % 60, s = seconds % 60;
    if (h > 0) std::snprintf(b, sizeof b, "%d:%02d:%02d", h, m, s);
    else std::snprintf(b, sizeof b, "%d:%02d", m, s);
    return b;
}

std::string areaName(int star) {
    switch (star) {
    case 0: return "THE RUINS";
    case 1: return "GLOWMERE";
    case 2: return "THE OVERLOOK";
    case 3: return "THE THRONE";
    default: return "THE CAVES";
    }
}
