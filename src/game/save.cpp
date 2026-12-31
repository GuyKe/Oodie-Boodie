#include "game/save.h"

#include <cstdio>
#include <fstream>
#include <sstream>

#include "game/things.h"
#include "render/renderer.h"

const char* const kPlushieNames[kPlushieSkins] = {"CRIMSON", "BLACK", "TEAL", "MOULD"};
const ShopItem kHatShop[kHats] = {{"NO HAT", 0}, {"HARD HAT", 40}, {"PARTY CONE", 60}, {"HEADPHONES", 90}, {"CHEF HAT", 120}, {"TOP HAT", 180}, {"MINER LAMP", 220}, {"HALO", 350}, {"CROWN", 600}, {"PLUSH EARS", 260}, {"EARLY CAP", 0}, {"BONE MASK", 0}};
const GearItem kGearShop[4] = {{"MOTION TRACKER", 300, "on your wrist: whatever moves within 20 metres"}, {"BIG BATTERY", 250, "the head lamp lasts twice as long"}, {"SOFT GLOVES", 450, "your hands make a third less noise"}, {"LUCKY CHARM", 120, "breaks instead of you. once."}};
const ShopItem kFurShop[kFurs] = {{"BROWN", 0}, {"CHARCOAL", 80}, {"BLUE", 150}};
const ShopItem kMonsterShop[kMonsters] = {{"PLUSH", 0}, {"BLACK PLUSH", 250}, {"MOULD PLUSH", 400}, {"THE HUSK", 600}, {"MOSS HUSK", 750}, {"ASH HUSK", 900}, {"NEEDLE", 0}, {"ASH NEEDLE", 700}, {"RUST NEEDLE", 850}};
const ShopItem kPaintShop[kPaints] = {{"AMBER", 0}, {"CRIMSON", 120}, {"COBALT", 120}, {"JADE", 180}, {"GHOST", 300}, {"MIDNIGHT", 450}};
const ShopItem kCapeShop[kCapes] = {{"NO CAPE", 0}, {"SCARLET", 150}, {"ROYAL BLUE", 150}, {"EMERALD", 200}, {"SUN CLOTH", 350}, {"STARFIELD", 600}};
const ShopItem kSuitShop[kSuits] = {{"AZURE", 0}, {"VOID", 400}, {"SOLAR", 650}};
const Contract kContract[kContracts] = {{L_ROCK, 4, 40, "The garden needs rocks. Do not ask."}, {L_BATTERY, 3, 70, "The lamps eat batteries."}, {L_GOLD, 2, 120, "Gold for the director."}, {L_BONE, 4, 90, "Bones. The lab pays, we do not look."}, {L_JAR, 3, 130, "Jars. Keep the lids ON."},
    {L_RUBY, 2, 160, "Something red for the display."}, {L_TOY, 4, 110, "Toys for the children of staff."}, {L_EMERALD, 2, 180, "Green stones, no questions."}, {L_DIAMOND, 1, 200, "One diamond. A clean one."}, {L_HEART, 1, 500, "It still beats. Bring it to us."}};
int monsterModel(int m) { return m < 3 ? MODEL_PLUSH : m < kNeedle ? MODEL_HUSK : MODEL_NEEDLE; }
int monsterSkin(int m) { return ((m % 3) + 3) % 3; }

void Save::clean() {
    coins = std::clamp(coins, 0, 9999999);
    hats = (hats & ((1u << kHats) - 1)) | 1u;
    furs = (furs & ((1u << kFurs) - 1)) | 1u;
    monsters = (monsters & ((1u << kMonsters) - 1)) | 1u | 1u << kNeedle;
    early = std::clamp(early, 0, 1);
    badge = early ? std::clamp(badge, 0, 1) : 0;
    if (!early) hats &= ~(1u << kEarlyHat);
    best = std::clamp(best, 1, 99);
    night = std::clamp(night, 1, best);
    gear &= GEAR_ALL;
    charms = std::clamp(charms, 0, kMaxCharms);
    if (best > kNights) hats |= 1u << kMaskHat; else hats &= ~(1u << kMaskHat);
    auto fix = [](int& v, int n, uint32_t owned) { if (v < 0 || v >= n || !(owned >> v & 1u)) v = 0; };
    fix(hat, kHats, hats);
    fix(fur, kFurs, furs);
    fix(monster, kMonsters, monsters);
    paints = (paints & ((1u << kPaints) - 1)) | 1u;
    capes = (capes & ((1u << kCapes) - 1)) | 1u;
    suits = (suits & ((1u << kSuits) - 1)) | 1u;
    fix(paint, kPaints, paints);
    fix(cape, kCapes, capes);
    fix(suit, kSuits, suits);
    hero = hero > 0;
    polarity = polarity > 0;
    regent = regent > 0;
    regentSkin = regentSkin >= 0 && regentSkin < 3 ? regentSkin : 0;
    battleHat = regent && battleHat > 0;
    regentShirt = regent && regentShirt > 0;
    ironMask = regent && ironMask > 0;
    petHole = petHole > 0;
    petHoleOn = petHole && petHoleOn > 0;
    for (float& x : horizonBest) if (!(x > 0 && x < 36000)) x = 0;
    polarSkin = polarSkin >= 0 && polarSkin < 3 ? polarSkin : 0;
    auto vol = [](float& v, float d) { v = v >= 0 && v <= 1 ? v : d; };
    vol(music, 0.7f);
    vol(sfx, 1.0f);
    contract %= kContracts;
    if (monkNo < 0 || monkNo > 720) monkNo = 0;
    progress = std::min(progress, kContract[contract].count - 1);
    std::string n;
    for (char c : name) if (((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) && n.size() < 10) n += c;
    name = n.empty() ? "APE" : n;
    for (int* v : {&deaths, &soldValue, &kills, &wins, &rounds, &bestHaul, &contract, &progress, &contracts, &notes, &buddy, &buddyOn, &buddySkin, &incursions, &incSaved, &incWon, &lastStands, &bestWave}) *v = std::max(0, *v);
    buddy = std::min(buddy, 1);
    buddyOn = buddy ? std::min(buddyOn, 1) : 0;
    buddySkin = std::min(buddySkin, kPlushieSkins - 1);
}
bool loadSave(const std::string& file, Save& s) {
    std::ifstream f(file);
    std::string line;
    if (!f || !std::getline(f, line) || line != "FACILITY1") return false;
    while (std::getline(f, line)) {
        std::istringstream i(line);
        std::string k;
        i >> k;
        if (k == "coins") i >> s.coins; else if (k == "hats") i >> s.hats; else if (k == "furs") i >> s.furs; else if (k == "monsters") i >> s.monsters;
        else if (k == "hat") i >> s.hat; else if (k == "fur") i >> s.fur; else if (k == "monster") i >> s.monster; else if (k == "music") i >> s.music;
        else if (k == "sfx") i >> s.sfx; else if (k == "comfort") i >> s.comfort; else if (k == "name") i >> s.name; else if (k == "deaths") i >> s.deaths;
        else if (k == "sold") i >> s.soldValue; else if (k == "kills") i >> s.kills; else if (k == "wins") i >> s.wins; else if (k == "rounds") i >> s.rounds; else if (k == "haul") i >> s.bestHaul; else if (k == "notes") i >> s.notes; else if (k == "early") i >> s.early; else if (k == "badge") i >> s.badge; else if (k == "buddy") i >> s.buddy; else if (k == "buddyon") i >> s.buddyOn; else if (k == "buddyskin") i >> s.buddySkin;
        else if (k == "night") i >> s.night; else if (k == "best") i >> s.best; else if (k == "gear") i >> s.gear; else if (k == "charms") i >> s.charms;
        else if (k == "paints") i >> s.paints; else if (k == "capes") i >> s.capes; else if (k == "suits") i >> s.suits; else if (k == "hero") i >> s.hero; else if (k == "polarity") i >> s.polarity; else if (k == "polarskin") i >> s.polarSkin; else if (k == "regent") i >> s.regent; else if (k == "regentskin") i >> s.regentSkin; else if (k == "battlehat") i >> s.battleHat; else if (k == "regentshirt") i >> s.regentShirt; else if (k == "ironmask") i >> s.ironMask; else if (k == "horizonruns") i >> s.horizonRuns; else if (k == "horizonwins") i >> s.horizonWins; else if (k == "horizonbest") i >> s.horizonBest[0] >> s.horizonBest[1] >> s.horizonBest[2]; else if (k == "pethole") i >> s.petHole; else if (k == "petholeon") i >> s.petHoleOn; else if (k == "paint") i >> s.paint; else if (k == "cape") i >> s.cape; else if (k == "suit") i >> s.suit;
        else if (k == "incursions") i >> s.incursions; else if (k == "incsaved") i >> s.incSaved; else if (k == "incwon") i >> s.incWon; else if (k == "laststands") i >> s.lastStands; else if (k == "bestwave") i >> s.bestWave;
        else if (k == "monkno") i >> s.monkNo; else if (k == "contract") i >> s.contract; else if (k == "progress") i >> s.progress; else if (k == "contracts") i >> s.contracts;
    }
    s.clean();
    return true;
}
bool storeSave(const std::string& file, const Save& s) {
    const std::string tmp = file + ".tmp";   // a crash while writing must not cost anyone their coins
    {
        std::ofstream f(tmp, std::ios::trunc);
        f << "FACILITY1\ncoins " << s.coins << "\nhats " << s.hats << "\nfurs " << s.furs << "\nmonsters " << s.monsters << "\nhat " << s.hat << "\nfur " << s.fur << "\nmonster " << s.monster
          << "\nmusic " << s.music << "\nsfx " << s.sfx << "\ncomfort " << s.comfort << "\nname " << s.name << "\ndeaths " << s.deaths << "\nsold " << s.soldValue << "\nkills " << s.kills
          << "\nwins " << s.wins << "\nrounds " << s.rounds << "\nhaul " << s.bestHaul << "\npaints " << s.paints << "\ncapes " << s.capes << "\nsuits " << s.suits << "\nhero " << s.hero << "\npolarity " << s.polarity << "\npolarskin " << s.polarSkin << "\nregent " << s.regent << "\nregentskin " << s.regentSkin << "\nbattlehat " << s.battleHat << "\nregentshirt " << s.regentShirt << "\nironmask " << s.ironMask << "\nhorizonruns " << s.horizonRuns << "\nhorizonwins " << s.horizonWins << "\nhorizonbest " << s.horizonBest[0] << " " << s.horizonBest[1] << " " << s.horizonBest[2] << "\npethole " << s.petHole << "\npetholeon " << s.petHoleOn << "\npaint " << s.paint << "\ncape " << s.cape << "\nsuit " << s.suit
          << "\nincursions " << s.incursions << "\nincsaved " << s.incSaved << "\nincwon " << s.incWon << "\nlaststands " << s.lastStands << "\nbestwave " << s.bestWave << "\nmonkno " << s.monkNo << "\ncontract " << s.contract << "\nprogress " << s.progress << "\ncontracts " << s.contracts << "\nnotes " << s.notes << "\nearly " << s.early << "\nbadge " << s.badge << "\nbuddy " << s.buddy << "\nbuddyon " << s.buddyOn << "\nbuddyskin " << s.buddySkin << "\nnight " << s.night << "\nbest " << s.best << "\ngear " << s.gear << "\ncharms " << s.charms << "\n";
        f.flush();
        if (!f) return false;
    }
    return std::rename(tmp.c_str(), file.c_str()) == 0;
}
