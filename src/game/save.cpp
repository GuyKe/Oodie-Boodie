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
    auto vol = [](float& v, float d) { v = v >= 0 && v <= 1 ? v : d; };
    vol(music, 0.7f);
    vol(sfx, 1.0f);
    contract %= kContracts;
    pcDone = std::clamp(pcDone, 0, 6);
    pcSpeed = std::clamp(pcSpeed, 0, 5);
    pcStrength = std::clamp(pcStrength, 0, 5);
    const int needs[5] = {0, 1, 2, 3, 4};
    pcPower = std::clamp(pcPower, 0, 4);
    if (needs[pcPower] > pcDone) pcPower = 0;
    progress = std::min(progress, kContract[contract].count - 1);
    std::string n;
    for (char c : name) if (((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) && n.size() < 10) n += c;
    name = n.empty() ? "APE" : n;
    for (int* v : {&deaths, &soldValue, &kills, &wins, &rounds, &bestHaul, &contract, &progress, &contracts, &notes, &buddy, &buddyOn, &buddySkin, &towerBest, &towerWins, &heistWins, &jungleBest, &jungleWins, &banditWins, &scribbleBest, &scribbleWins, &bongoBeat, &bongoWins, &bongoBest, &canopyBest, &canopyWins}) *v = std::max(0, *v);
    for (int i = 0; i < 16; ++i) { moreBest[i] = std::max(0, moreBest[i]); moreWins[i] = std::max(0, moreWins[i]); }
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
        else if (k == "more") { int g = -1, a = 0, w = 0; i >> g >> a >> w; if (g >= 0 && g < 16) { s.moreBest[g] = a; s.moreWins[g] = w; } }
        else if (k == "scribblebest") i >> s.scribbleBest; else if (k == "scribblewins") i >> s.scribbleWins; else if (k == "bongobeat") i >> s.bongoBeat; else if (k == "bongowins") i >> s.bongoWins; else if (k == "bongobest") i >> s.bongoBest; else if (k == "canopybest") i >> s.canopyBest; else if (k == "canopywins") i >> s.canopyWins;
        else if (k == "towerbest") i >> s.towerBest; else if (k == "towerwins") i >> s.towerWins; else if (k == "heistwins") i >> s.heistWins; else if (k == "junglebest") i >> s.jungleBest; else if (k == "junglewins") i >> s.jungleWins; else if (k == "banditwins") i >> s.banditWins; else if (k == "pcdone") i >> s.pcDone; else if (k == "pcspeed") i >> s.pcSpeed; else if (k == "pcstrength") i >> s.pcStrength; else if (k == "pcpower") i >> s.pcPower; else if (k == "contract") i >> s.contract; else if (k == "progress") i >> s.progress; else if (k == "contracts") i >> s.contracts;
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
          << "\nwins " << s.wins << "\nrounds " << s.rounds << "\nhaul " << s.bestHaul << "\ncontract " << s.contract << "\nprogress " << s.progress << "\ncontracts " << s.contracts << "\nnotes " << s.notes << "\nearly " << s.early << "\nbadge " << s.badge << "\nbuddy " << s.buddy << "\nbuddyon " << s.buddyOn << "\nbuddyskin " << s.buddySkin << "\nnight " << s.night << "\nbest " << s.best << "\ngear " << s.gear << "\ncharms " << s.charms << "\npcdone " << s.pcDone << "\npcspeed " << s.pcSpeed << "\npcstrength " << s.pcStrength << "\npcpower " << s.pcPower << "\ntowerbest " << s.towerBest << "\ntowerwins " << s.towerWins << "\nheistwins " << s.heistWins << "\njunglebest " << s.jungleBest << "\njunglewins " << s.jungleWins << "\nbanditwins " << s.banditWins
          << "\nscribblebest " << s.scribbleBest << "\nscribblewins " << s.scribbleWins << "\nbongobeat " << s.bongoBeat << "\nbongowins " << s.bongoWins << "\nbongobest " << s.bongoBest << "\ncanopybest " << s.canopyBest << "\ncanopywins " << s.canopyWins << "\n";
        for (int g = 0; g < 16; ++g) if (s.moreBest[g] || s.moreWins[g]) f << "more " << g << " " << s.moreBest[g] << " " << s.moreWins[g] << "\n";
        f.flush();
        if (!f) return false;
    }
    return std::rename(tmp.c_str(), file.c_str()) == 0;
}
