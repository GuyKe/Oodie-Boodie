#pragma once
#include <string>

#include "game/types.h"

// Everything that is kept between runs, and the shop's price list.
constexpr int kPlushieCost = 500, kPlushieSkins = 4;
extern const char* const kPlushieNames[kPlushieSkins];
constexpr int kHats = 12, kFurs = 3, kMonsters = 9;
constexpr int kMaskHat = 11, kNights = 5, kMaxCharms = 3;   // the mask is for whoever survives the fifth night
enum GearBit { GEAR_SCANNER = 1, GEAR_BATTERY = 2, GEAR_GLOVES = 4, GEAR_ALL = 7 };
struct GearItem { const char* name; int cost; const char* text; };
extern const GearItem kGearShop[4];          // the three permanent ones, then the charm
constexpr int kEarlyHat = 10, kNeedle = 6;   // the hat only the early access pack has; the first needle monster (free)
struct ShopItem { const char* name; int cost; };
extern const ShopItem kHatShop[kHats];        // 0 = no hat
extern const ShopItem kFurShop[kFurs];
extern const ShopItem kMonsterShop[kMonsters];
constexpr int kPaints = 6, kCapes = 6, kSuits = 3;
extern const ShopItem kPaintShop[kPaints];
extern const ShopItem kCapeShop[kCapes];      // 0 = none
extern const ShopItem kSuitShop[kSuits];
int monsterModel(int m);                      // MODEL_PLUSH, MODEL_HUSK or MODEL_NEEDLE
int monsterSkin(int m);

struct Contract { int loot, count, reward; const char* text; };
constexpr int kContracts = 10;
extern const Contract kContract[kContracts];

struct Save {
    int coins = 0;
    uint32_t hats = 1, furs = 1, monsters = 1;   // owned (bits)
    int hat = 0, fur = 0, monster = 0;           // worn
    float music = 0.7f, sfx = 1.0f;
    bool comfort = false;                        // no camera shake, shorter grabs
    std::string name = "APE";
    int deaths = 0, soldValue = 0, kills = 0, wins = 0, rounds = 0, bestHaul = 0;
    int buddy = 0, buddyOn = 0, buddySkin = 0;   // the monster plushie: owned, out with you, colour
    int early = 0, badge = 0;                    // the early access pack: claimed, badge worn
    int night = 1, best = 1;                     // the night being played, the furthest one reached
    int gear = 0, charms = 0;                    // GearBit; charms break instead of you
    int notes = 0;                               // torn pages read (bits)
    int contract = 0, progress = 0, contracts = 0;   // the order on the depot's board, how much of it is done, orders finished
    uint32_t paints = 1, capes = 1, suits = 1;   // the robot citizen's colours, the capes, the hero's armour: owned (bits)
    int hero = 0;                                // 1: the hero of the Incursion has been bought
    int polarity = 0, polarSkin = 0;             // 1: Polarity, the other hero, has been bought; his colours
    int paint = 0, cape = 0, suit = 0;           // and worn
    int regent = 0, regentSkin = 0;              // 1: a world has been rebuilt in the sandbox: Regent and the three cosmetics are yours
    int battleHat = 0, regentShirt = 0, ironMask = 0;   // and which of them are on
    int incursions = 0, incSaved = 0, incWon = 0, lastStands = 0, bestWave = 0;   // played; both worlds saved; the other one broken; won; furthest
    int horizonRuns = 0, horizonWins = 0;        // the race against the black hole
    float horizonBest[3] = {0, 0, 0};            // seconds, on each level (0: never made it)
    int petHole = 0, petHoleOn = 0;              // the prize for the hardest one
    int monkNo = 0;                              // Monk Games: your number (0: none yet)
    void clean();                                // repairs anything out of range
};
bool loadSave(const std::string& file, Save& s);
bool storeSave(const std::string& file, const Save& s);
