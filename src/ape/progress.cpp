#include "ape/progress.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

const char* gadgetName(int g) {
    static const char* const n[GD_COUNT] = {"NONE", "GRAPPLE HOOK", "STUN GUN", "FLARES"};
    return n[std::clamp(g, 0, (int)GD_COUNT - 1)];
}

const char* questTitle(int t) {
    static const char* const n[Q_COUNT] = {"SELL LOOT AT THE RECYCLER", "MINE ORE", "KILL SURVIVORS", "SURVIVE A HUNT", "CROSS THE FLOODED HALL", "WIN APE GAMES ROUNDS", "WIN RIVALRY FIGHTS", "FIND BACKROOMS EXITS", "KILL ZOMBIES AND ALIENS ON THE ROAD", "DRIVE KILOMETRES ON THE ROAD", "REFUEL THE TRUCK WITH FUEL CANS"};
    return n[std::clamp(t, 0, (int)Q_COUNT - 1)];
}

const std::vector<Unlock>& unlockTable() {
    static const std::vector<Unlock> t = {
        {Unlock::K_GADGET, GD_GRAPPLE, "GRAPPLE HOOK", 60, true, 2},
        {Unlock::K_GADGET, GD_STUN, "STUN GUN", 40, true, 3},
        {Unlock::K_GADGET, GD_FLARE, "FLARES", 20, true, 1},
        {Unlock::K_PACK, 0, "BIGGER BACKPACK", 50, true, 4},
        {Unlock::K_FUR, 3, "WHITE FUR", 150, false, 1},
        {Unlock::K_FUR, 4, "GOLD FUR", 300, false, 3},
        {Unlock::K_FUR, 5, "RED FUR", 200, false, 2},
        {Unlock::K_FUR, 6, "BLUE FUR", 200, false, 2},
        {Unlock::K_FUR, 7, "GREEN FUR", 200, false, 2},
        {Unlock::K_WRAP, 1, "RED WRAP", 80, false, 1},
        {Unlock::K_WRAP, 2, "CYAN WRAP", 80, false, 1},
        {Unlock::K_WRAP, 3, "YELLOW WRAP", 80, false, 1},
        {Unlock::K_WRAP, 4, "PINK WRAP", 80, false, 1},
        {Unlock::K_WRAP, 5, "WHITE WRAP", 80, false, 1},
        {Unlock::K_MONSTER_SKIN, 0, "RIPPER: BONE SKIN", 80, true, 5},
        {Unlock::K_MONSTER_SKIN, 1, "RIPPER: EMBER SKIN", 120, true, 8},
    };
    return t;
}

int Progress::addXp(int n) {
    xp += std::max(0, n);
    int gained = 0;
    while (xp >= xpForLevel(level) && level < 99) {
        xp -= xpForLevel(level);
        ++level;
        ++gained;
        research += 10;   // every level is worth a little research
    }
    return gained;
}

bool Progress::canBuy(int i) const {
    const auto& t = unlockTable();
    if (i < 0 || i >= (int)t.size() || owns(i) || level < t[i].level) return false;
    return (t[i].research ? research : scraps) >= t[i].cost;
}

bool Progress::buy(int i) {
    if (!canBuy(i)) return false;
    const Unlock& u = unlockTable()[i];
    (u.research ? research : scraps) -= u.cost;
    unlocked |= 1u << i;
    if (u.kind == Unlock::K_GADGET && gadget == GD_NONE) gadget = u.arg;
    return true;
}

bool Progress::hasGadget(int g) const {
    if (g == GD_NONE) return true;
    const auto& t = unlockTable();
    for (size_t i = 0; i < t.size(); ++i)
        if (t[i].kind == Unlock::K_GADGET && t[i].arg == g) return owns((int)i);
    return false;
}

const ClassDef& classDef(int id) {
    static const ClassDef t[CL_COUNT] = {
        {"NO CLASS", "", {"", "", ""}, 0, 1},
        {"SURVIVOR", "MAKES DO WITH WHAT THE DUST LEAVES", {"+1 BACKPACK SLOT", "+10% SCRAPS FROM RUNS", "+5% XP FROM RUNS"}, 0, 1},
    };
    return t[std::clamp(id, 0, (int)CL_COUNT - 1)];
}

bool Progress::canBuyClass(int c) const {
    if (c <= 0 || c >= CL_COUNT || ownsClass(c)) return false;
    return scraps >= classDef(c).cost && level >= classDef(c).level;
}

bool Progress::buyClass(int c) {
    if (!canBuyClass(c)) return false;
    scraps -= classDef(c).cost;
    classes |= 1u << c;
    cls = c;
    return true;
}

int Progress::packSlots() const {
    const auto& t = unlockTable();
    for (size_t i = 0; i < t.size(); ++i)
        if (t[i].kind == Unlock::K_PACK && owns((int)i)) return 6 + (cls == CL_SURVIVOR ? 1 : 0);
    return 4 + (cls == CL_SURVIVOR ? 1 : 0);
}

bool Progress::furOwned(int f) const {
    if (f < 3) return true;
    const auto& t = unlockTable();
    for (size_t i = 0; i < t.size(); ++i) if (t[i].kind == Unlock::K_FUR && t[i].arg == f) return owns((int)i);
    return false;
}
bool Progress::wrapOwned(int w) const {
    if (w == 0) return true;
    const auto& t = unlockTable();
    for (size_t i = 0; i < t.size(); ++i) if (t[i].kind == Unlock::K_WRAP && t[i].arg == w) return owns((int)i);
    return false;
}

void Progress::rollDay(int d) {
    if (d == day) return;
    day = d;
    Rng r((uint32_t)(d * 2654435761u + 17u));
    int picked[3] = {-1, -1, -1};
    for (int i = 0; i < 3; ++i) {
        int t;
        bool dup;
        do {
            t = r.i(Q_COUNT);
            dup = false;
            for (int j = 0; j < i; ++j) dup |= picked[j] == t;
        } while (dup);
        picked[i] = t;
        Quest q;
        q.type = t;
        switch (t) {
        case Q_SELL_LOOT: q.target = 300 + 100 * r.i(4); break;
        case Q_MINE_ORE: q.target = 3 + r.i(4); break;
        case Q_KILL_SURVIVORS: q.target = 4 + r.i(5); break;
        case Q_SURVIVE_HUNT: q.target = 1 + r.i(2); break;
        case Q_SPLASH_ROUNDS: q.target = 3 + r.i(4); break;
        case Q_GAMES_ROUNDS: q.target = 2 + r.i(3); break;
        case Q_RIVALRY_KILLS: q.target = 5 + r.i(6); break;
        case Q_ROAD_KILLS: q.target = 12 + 4 * r.i(4); break;
        case Q_ROAD_KM: q.target = 1 + r.i(2); break;
        case Q_ROAD_FUEL: q.target = 2 + r.i(3); break;
        default: q.target = 1 + r.i(2); break;
        }
        q.rewardScraps = 80 + 20 * r.i(6);
        q.rewardXp = 60 + 20 * r.i(5);
        quests[i] = q;
    }
}

void Progress::quest(int type, int amount) {
    for (Quest& q : quests)
        if (q.type == type && !q.claimed) q.progress = std::min(q.target, q.progress + amount);
}

int Progress::claimQuests() {
    int paid = 0;
    for (Quest& q : quests)
        if (q.done() && !q.claimed) {
            q.claimed = true;
            paid += q.rewardScraps;
            addScraps(q.rewardScraps);
            addXp(q.rewardXp);
        }
    return paid;
}

std::string serializeProgress(const Progress& p) {
    std::ostringstream o;
    o << "version=1\nlevel=" << p.level << "\nxp=" << p.xp << "\nscraps=" << p.scraps << "\nresearch=" << p.research << "\nunlocked=" << p.unlocked << "\nfur=" << p.fur
      << "\nwrap=" << p.wrap << "\ngadget=" << p.gadget << "\nday=" << p.day << "\nbeaten=" << p.beaten << "\nclasses=" << p.classes << "\ncls=" << p.cls << "\nmusic=" << p.settings.music << "\nsfx=" << p.settings.sfx
      << "\ncomfort=" << (p.settings.comfort ? 1 : 0) << "\nvignette=" << (p.settings.vignette ? 1 : 0)
      << "\nbench=" << p.benchTank << "," << p.benchEngine << "," << p.benchArmor << "," << p.benchAmmo << "\n";
    for (int i = 0; i < 16; ++i) o << "stat" << i << "=" << p.stats[i] << "\n";
    for (int i = 0; i < 3; ++i) {
        const Quest& q = p.quests[i];
        o << "quest" << i << "=" << q.type << "," << q.target << "," << q.progress << "," << q.rewardScraps << "," << q.rewardXp << "," << (q.claimed ? 1 : 0) << "\n";
    }
    return o.str();
}

bool parseProgress(const std::string& text, Progress& p) {
    std::istringstream in(text);
    std::string line;
    Progress q;
    bool any = false;
    while (std::getline(in, line)) {
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        const long n = std::strtol(v.c_str(), nullptr, 10);
        if (k == "version") any = true;
        else if (k == "level") q.level = std::clamp((int)n, 1, 99);
        else if (k == "xp") q.xp = std::max(0, (int)n);
        else if (k == "scraps") q.scraps = std::max(0, (int)n);
        else if (k == "research") q.research = std::max(0, (int)n);
        else if (k == "unlocked") q.unlocked = (uint32_t)std::strtoul(v.c_str(), nullptr, 10);
        else if (k == "fur") q.fur = std::clamp((int)n, 0, 7);
        else if (k == "wrap") q.wrap = std::clamp((int)n, 0, 5);
        else if (k == "gadget") q.gadget = std::clamp((int)n, 0, (int)GD_COUNT - 1);
        else if (k == "day") q.day = (int)n;
        else if (k == "beaten") q.beaten = (uint32_t)std::strtoul(v.c_str(), nullptr, 10);
        else if (k == "classes") q.classes = (uint32_t)std::strtoul(v.c_str(), nullptr, 10) & ((1u << CL_COUNT) - 2u);
        else if (k == "cls") q.cls = std::clamp((int)n, 0, (int)CL_COUNT - 1);
        else if (k == "music") q.settings.music = std::clamp((float)std::atof(v.c_str()), 0.0f, 1.0f);
        else if (k == "sfx") q.settings.sfx = std::clamp((float)std::atof(v.c_str()), 0.0f, 1.0f);
        else if (k == "comfort") q.settings.comfort = n != 0;
        else if (k == "vignette") q.settings.vignette = n != 0;
        else if (k == "bench") { int a[4] = {0, 0, 0, 0}; std::sscanf(v.c_str(), "%d,%d,%d,%d", &a[0], &a[1], &a[2], &a[3]); q.benchTank = std::clamp(a[0], 0, 2); q.benchEngine = std::clamp(a[1], 0, 2); q.benchArmor = std::clamp(a[2], 0, 2); q.benchAmmo = std::clamp(a[3], 0, 2); }
        else if (k.rfind("stat", 0) == 0) { const int i = std::atoi(k.c_str() + 4); if (i >= 0 && i < 16) q.stats[i] = (int)n; }
        else if (k.rfind("quest", 0) == 0) {
            const int i = std::atoi(k.c_str() + 5);
            if (i >= 0 && i < 3) {
                int a[6] = {0, 1, 0, 0, 0, 0};
                std::sscanf(v.c_str(), "%d,%d,%d,%d,%d,%d", &a[0], &a[1], &a[2], &a[3], &a[4], &a[5]);
                q.quests[i] = {std::clamp(a[0], 0, (int)Q_COUNT - 1), std::max(1, a[1]), std::max(0, a[2]), std::max(0, a[3]), std::max(0, a[4]), a[5] != 0};
            }
        }
    }
    if (!any) return false;
    if (!q.ownsClass(q.cls)) q.cls = CL_NONE;
    p = q;
    return true;
}

bool saveProgress(const std::string& path, const Progress& p) {
    std::ofstream f(path, std::ios::trunc);
    if (!f) return false;
    f << serializeProgress(p);
    return (bool)f;
}

bool loadProgress(const std::string& path, Progress& p) {
    std::ifstream f(path);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    return parseProgress(ss.str(), p);
}
