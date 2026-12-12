#include "profile.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

std::string sanitizeName(const std::string& raw) {
    std::string out;
    for (char c : raw) {
        c = (char)std::toupper((unsigned char)c);
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-') out += c;
        if (out.size() >= kMaxNameLength) break;
    }
    return out;
}

bool loadProfile(const std::string& path, Profile& out) {
    std::ifstream f(path);
    if (!f) return false;
    Profile p = out;
    std::string line;
    while (std::getline(f, line)) {
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = line.substr(0, eq), val = line.substr(eq + 1);
        if (key == "name") {
            std::string n = sanitizeName(val);
            if (!n.empty()) p.name = n;
        } else if (key == "cosmetic") {
            int v = std::atoi(val.c_str());
            if (v >= 0 && v < COS_COUNT) p.cosmetic = v;
        } else if (key == "mode") {
            int v = std::atoi(val.c_str());
            if (v >= 0 && v < MODE_COUNT) p.mode = v;
        }
    }
    out = p;
    return true;
}

bool saveProfile(const std::string& path, const Profile& p) {
    std::ofstream f(path, std::ios::trunc);
    if (!f) return false;
    f << "name=" << p.name << "\ncosmetic=" << p.cosmetic << "\nmode=" << p.mode << "\n";
    return (bool)f;
}
