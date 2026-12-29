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
    int pcDone = 0, pcSpeed = 0, pcStrength = 0, pcPower = 0;   // Planets Collide: missions won, training, borrowed power
    int towerBest = 0, towerWins = 0, heistWins = 0, jungleBest = 0, jungleWins = 0, banditWins = 0;   // the monkey games
    int scribbleBest = 0, scribbleWins = 0, bongoBeat = 0, bongoWins = 0, bongoBest = 0, canopyBest = 0, canopyWins = 0;
    int moreBest[16] = {}, moreWins[16] = {};    // the sixteen games of party.h
    void clean();                                // repairs anything out of range
};
bool loadSave(const std::string& file, Save& s);
bool storeSave(const std::string& file, const Save& s);
