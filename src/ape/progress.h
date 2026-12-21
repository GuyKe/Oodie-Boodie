#pragma once
#include <string>
#include <vector>

#include "ape/types.h"

// Everything that persists between runs: level, scraps, research, unlocks, quests, appearance and settings.
enum Gadget { GD_NONE, GD_GRAPPLE, GD_STUN, GD_FLARE, GD_COUNT };
const char* gadgetName(int g);

enum QuestType {
    Q_SELL_LOOT,        // scraps sold in The Base
    Q_MINE_ORE,         // ore mined with the pickaxe
    Q_KILL_SURVIVORS,   // survivors killed as the monster
    Q_SURVIVE_HUNT,     // hunts survived
    Q_SPLASH_ROUNDS,    // Don't Splash rounds crossed
    Q_GAMES_ROUNDS,     // Ape Games rounds won
    Q_RIVALRY_KILLS,    // Action Rivalry kills
    Q_BACKROOMS_LEVELS, // Backrooms exits found
    Q_ROAD_KILLS,       // zombies and aliens killed on the road
    Q_ROAD_KM,          // kilometres driven on the road to Area 51
    Q_ROAD_FUEL,        // fuel cans poured into the truck
    Q_COUNT
};
const char* questTitle(int type);

struct Quest {
    int type = 0, target = 1, progress = 0, rewardScraps = 0, rewardXp = 0;
    bool claimed = false;
    bool done() const { return progress >= target; }
};

// A thing to buy in the tech terminal.
struct Unlock {
    enum Kind { K_GADGET, K_PACK, K_FUR, K_WRAP, K_MONSTER_SKIN } kind;
    int arg;              // gadget id / fur index / wrap index
    const char* name;
    int cost;             // research points for gadgets and monster skins, scraps for the rest
    bool research;
    int level;            // character level required
};
const std::vector<Unlock>& unlockTable();

// Classes: bought at the class shop in the outpost, one equipped at a time.
enum ClassId { CL_NONE, CL_SURVIVOR, CL_COUNT };
struct ClassDef {
    const char* name;
    const char* tagline;
    const char* perks[3];
    int cost;       // scraps
    int level;      // character level required
};
const ClassDef& classDef(int id);

struct Settings {
    float music = 0.8f, sfx = 1.0f;
    bool comfort = true;   // gentle screen shake and flashes
    bool vignette = true;  // comfort tunnel: the edges of the view darken while you move fast or ride
};

struct Progress {
    int level = 1;
    int xp = 0;
    int scraps = 0;
    int research = 0;
    uint32_t unlocked = 0;      // bit per unlockTable() entry
    int fur = 0, wrap = 0;
    int gadget = GD_NONE;       // the one in your hand
    int day = -1;
    Quest quests[3];
    int stats[16] = {};         // lifetime numbers (see Stat)
    Settings settings;
    int benchTank = 0, benchEngine = 0, benchArmor = 0, benchAmmo = 0;   // truck bench head-starts for the Road run, 0..2 each
    uint32_t classes = 0;       // bit per owned class
    int cls = CL_NONE;          // the equipped one
    uint32_t beaten = 0;        // modes completed at least once (bit per hub door)

    enum Stat { S_RUNS, S_KILLS, S_DEATHS, S_SOLD, S_ORE, S_SPLASH, S_GAMES, S_RIVAL, S_BACKROOMS, S_HUNTS };

    static int xpForLevel(int level) { return 100 + 60 * (level - 1) + 8 * (level - 1) * (level - 1); }
    // returns the number of levels gained
    int addXp(int n);
    void addScraps(int n) { scraps = std::max(0, scraps + n); }
    bool owns(int unlockIndex) const { return (unlocked >> unlockIndex) & 1u; }
    bool canBuy(int unlockIndex) const;
    bool buy(int unlockIndex);
    bool hasGadget(int g) const;
    bool ownsClass(int c) const { return c > 0 && c < CL_COUNT && ((classes >> c) & 1u); }
    bool canBuyClass(int c) const;
    bool buyClass(int c);                        // pays and equips
    float scrapMul() const { return cls == CL_SURVIVOR ? 1.10f : 1.0f; }
    float xpMul() const { return cls == CL_SURVIVOR ? 1.05f : 1.0f; }
    int packSlots() const;                       // 4, +2 with the backpack upgrade
    bool furOwned(int i) const;
    bool wrapOwned(int i) const;
    void rollDay(int dayNumber);                 // new quests when the day changes
    void quest(int type, int amount = 1);        // progress the quests of this type
    int claimQuests();                           // pays out every finished quest; returns scraps paid
    void stat(int s, int n = 1) { stats[s] += n; }
};

bool saveProgress(const std::string& path, const Progress& p);
bool loadProgress(const std::string& path, Progress& p);
std::string serializeProgress(const Progress& p);
bool parseProgress(const std::string& text, Progress& p);
