#pragma once
#include <memory>
#include "game/ambient.h"
#include "game/arcade.h"
#include "game/party.h"
#include "game/fright.h"
#include "game/husk.h"
#include "game/stalker.h"
#include "game/map.h"
#include "game/pet.h"
#include "game/planets.h"
#include "game/match.h"
#include "game/save.h"
#include "game/things.h"
#include "game/ui.h"

enum Zone { Z_FACILITY, Z_LOBBY, Z_ARENA0, Z_ARENA1, Z_ARENA2, Z_SANDBOX, Z_HUB, Z_PLANETS, Z_TOWER, Z_HEIST, Z_JUNGLE, Z_BANDIT, Z_SCRIBBLE, Z_BONGO, Z_CANOPY, Z_MORE0, Z_COUNT = Z_MORE0 + 16 };   // Z_MORE0..: the sixteen of party.h
inline bool arcadeZone(int z) { return z >= Z_TOWER && z < Z_COUNT; }

// The whole game above the engine. It never touches Vulkan calls, OpenXR or the sound device: it gets hands and a head, and
// hands back events, a picture description and collision meshes.
class Game {
public:
    struct Input {
        float dt = 1.0f / 90;
        glm::vec3 head{0};
        glm::quat look{1, 0, 0, 0};      // turns +z to where the eyes point
        HandIn hands[2];
        bool touch[2] = {false, false};  // the hand rests on a surface
        bool lamp = false;               // button held: head lamp
        bool a = false;                  // A on the right controller: fly
    };
    static constexpr int kPack = 8, kFuses = 3;
    static constexpr float kTitleTime = 14;
    enum Phase { N_REST, N_FIND, N_ESCAPE };   // of the night

    void init(const Save& s, uint32_t seed, bool startInHub = false);   // the app starts in the H.O.B.S. room
    void update(const Input& in);
    // the picture: s.viewProj, s.eye and s.time must be set
    void picture(SceneFrame& s, MeshData& dynamic);

    // for the app
    std::vector<GameEvent> takeEvents() { std::vector<GameEvent> e; e.swap(ev_); return e; }
    bool takeStatic(std::vector<glm::vec3>& p, std::vector<uint32_t>& i);
    bool takeDoors(std::vector<glm::vec3>& p, std::vector<uint32_t>& i);
    bool takeSave() { const bool s = saveWanted_; saveWanted_ = false; return s; }
    bool held(glm::vec3& head) const;                        // something has the player: the head belongs there
    bool handMissing(int h) const { return !(match_.playerParts() & (h ? PART_ARM_R : PART_ARM_L)); }
    float restHeight() const;                                // tall in the safe rooms, low everywhere else
    float shake() const { return save_.comfort ? 0 : shake_; }
    int zone() const { return zone_; }
    const Map& map() const { return maps_[zone_]; }
    const Map& map(int z) const { return maps_[z]; }
    Save& save() { return save_; }

    // for the tests and pictures
    Husk& husk() { return husk_; }
    Match& match() { return match_; }
    Items& items() { return items_; }
    Gore& gore() { return gore_; }
    Ambient& ambient() { return ambient_; }
    Fright& fright() { return fright_; }
    Stalker& stalker() { return stalker_; }
    Phase phase() const { return phase_; }
    int fuses() const { return fuses_; }
    float fear() const { return fear_; }
    void setFear(float f) { fear_ = f; }
    float charge() const { return charge_; }
    void setCharge(float c) { charge_ = c; }
    void setNight(int n);                                    // starts that night from the beginning
    // the watch and its screen (hobs.cpp)
    enum HobsPage { HOBS_GAMES, HOBS_GAME, HOBS_AVATAR, HOBS_SETTINGS, HOBS_STATS };
    bool hobsOpen() const { return hobs_.open; }
    bool hobsBooting() const { return hobs_.open && hobs_.t < hobs_.boot; }
    int hobsPage() const { return hobs_.page; }
    int hobsLeaf() const { return hobs_.leaf; }
    int hobsGame() const { return hobs_.game; }
    bool watchUsable() const { return zone_ == Z_HUB || arcadeZone(zone_) || (zone_ == Z_PLANETS && !pc_.flying) || (zone_ == Z_FACILITY && !danger() && !caught()); }
    glm::vec3 watchPos() const;                              // on the back of the left wrist
    glm::vec3 hobsPoint(float u, float v, float lift = 0) const;   // on the curved screen: u along it, v up; lift towards the player
    std::string objective() const;
    // the monkey games (tower.cpp, heist.cpp, jungle.cpp, bandit.cpp)
    arcade::Tower& tower() { return tower_; }
    arcade::Heist& heist() { return heist_; }
    arcade::Jungle& jungle() { return jungle_; }
    arcade::Bandit& bandit() { return bandit_; }
    arcade::Mini* mini(int z) { return z == Z_TOWER ? (arcade::Mini*)&tower_ : z == Z_HEIST ? (arcade::Mini*)&heist_ : z == Z_JUNGLE ? (arcade::Mini*)&jungle_ : z == Z_BANDIT ? (arcade::Mini*)&bandit_ : z == Z_SCRIBBLE ? (arcade::Mini*)&scribble_ : z == Z_BONGO ? (arcade::Mini*)&bongo_ : z == Z_CANOPY ? (arcade::Mini*)&canopy_ : z >= Z_MORE0 && z < Z_COUNT ? (arcade::Mini*)more_[z - Z_MORE0].get() : nullptr; }
    arcade::Scribble& scribble() { return scribble_; }
    arcade::Bongo& bongo() { return bongo_; }
    arcade::Canopy& canopy() { return canopy_; }
    arcade::More& more(int k) { return *more_[k]; }
    std::unique_ptr<arcade::More> more_[arcade::kMore];
    // Planets Collide (planetsplay.cpp)
    struct Pc {
        enum State { NONE, RUN, WON, LOST };
        struct Rock { glm::vec3 pos, vel; float size, spin, life; };
        int state = NONE, mission = 0, sel = 0, broken = -1, beam = -1, pushed = 0;
        bool flying = false, bare = false;                   // bare: no signs in the sky (the menu picture)
        bool cruise = false, wasA = false;                   // going where the right hand points, until A is clicked again
        float flyT = 0;
        planets::Pair pair;
        glm::vec3 vel{0}, delta{0}, rel[2]{}, hitAt{0}, beamEnd{0};
        float wait = 0, left = 0, miss = 0, when = 0, safeT = 0, endT = 0, frozen = 0, cool = 0, punchT = 0, hitT = 0, flash = 0, pushing = 0, predictT = 0, rumbleT = 0, windT = 0;
        std::vector<Rock> debris;
    };
    Pc& pc() { return pc_; }
    bool flying() const { return pc_.flying; }
    glm::vec3 flight() const { return pc_.delta; }           // how far this frame's flying moved you: the app moves the rig by it
    void planetsStart(int mission);
    float titleLeft() const { return titleT_; }
    float echo() const { return zone_ == Z_FACILITY ? 0.25f + 0.65f * gloom_ : zone_ >= Z_ARENA0 && zone_ <= Z_ARENA2 ? 0.7f : 0.25f; }
    void forceEscape() { fuses_ = kFuses; powerOn(); }       // tests, pictures
    Pet& pet() { return pet_; }
    int myMonster() const { return match_.sandbox ? match_.sandPick : save_.monster; }
    bool wearingMonster() const;   // picked as it, or trying it on in its room in the lobby
    bool petOut() const { return save_.buddyOn && zone_ == Z_FACILITY; }   // the regular game only
    const glm::vec3& noteAt(int i) const { return noteAt_[i]; }
    int reading() const { return noteT_ > 0 ? note_ : -1; }
    std::vector<int>& pack() { return pack_; }
    int handItem(int h) const { return hand_[h]; }
    void travel(int zone);                                   // fades out, moves, fades in
    bool travelling() const { return travel_ >= 0; }
    bool danger() const { return zone_ == Z_FACILITY && room_ >= 0 && !maps_[0].rooms[room_].safe; }
    bool caught() const { return husk_.state == Husk::SCARE || stalker_.scare; }
    void feedNoise(const glm::vec3& p, float loud);
    void setHusk(bool on) { huskOn_ = on; }
    float noiseLevel() const { return noise_; }
    int sellPack();

private:
    void hands(float dt);
    void hobsUpdate(float dt, HandIn ui[2]);                 // watch tap, pointing; takes the trigger away from panels behind the screen
    void hobsPanels(Builder& b);
    void hobsPicture(SceneFrame& s, Builder& b);
    void hobsOpenNow();
    void hobsClose();
    void watch(Builder& b);
    void arcadeUpdate(float dt);
    arcade::Ctx arcadeCtx(float dt);
    void arcadeApply(arcade::Ctx& c);
    arcade::Tower tower_;
    arcade::Heist heist_;
    arcade::Jungle jungle_;
    arcade::Bandit bandit_;
    arcade::Scribble scribble_;
    arcade::Bongo bongo_;
    arcade::Canopy canopy_;
    bool arcadeGrip_[2] = {}, arcadeTrigger_ = false;
    int arcadeWalls_ = 0;
    void planetsEnter();
    void planetsUpdate(float dt);                            // flying comes first: it moves the head and hands
    void planetsPanels();
    void planetsPicture(SceneFrame& s, Builder& b);
    void planetsBreak(int which);
    void planetsWin(const char* how);
    void planetsFail();
    Pc pc_;
    void hubPicture(SceneFrame& s, Builder& b);             // what moves in the H.O.B.S. room (hublive.cpp)
    void doors(float dt);
    void panels();
    void arrive();
    void die(glm::vec3 at, glm::vec3 normal, const char* who);   // copies: the monsters are reset on the way
    // shift.cpp: the nights, fear, the lamp's battery, gear
    void shift(float dt);
    void shiftPanels(Builder& b);
    void shiftPicture(SceneFrame& s, Builder& b);
    void shiftLights(SceneFrame& s);
    void shiftHud(Builder& b);
    void difficulty();
    void placeFuses();
    void powerOn();
    void survive();
    void tracker(float dt);
    bool charmSaves(const glm::vec3& from);                  // a lucky charm breaks: the player gets away
    float mainsLevel() const;                                // how much the lamps give
    void card(const std::string& a, const std::string& b, float seconds, const glm::vec3& col);
    void placeHeart();
    void placeNotes();
    bool readNote(const glm::vec3& hand);
    void drawNotes(Builder& b, const std::vector<uint8_t>& vis, float t);
    void body();
    void bloodyHands(float dt);
    void lens(float amount);                                 // blood on the glass
    void ownBody(const glm::vec3& at, const glm::vec3& normal);   // what is left of the player
    void say(const std::string& s, float seconds = 3.5f) { say_ = s; sayT_ = seconds; }
    void sell(int type, const glm::vec3& p);
    void buy(uint32_t& owned, int& worn, int k, const ShopItem& it, const glm::vec3& p);
    void statues(std::vector<CharDraw>& out, Builder& b, float t);
    void hud(Builder& b, float t);
    int packValue() const { int v = 0; for (int t : pack_) v += kLoot[t].value; return v; }

    Map* maps_ = nullptr;
    Save save_;
    Rng rng_{1};
    Input in_;
    std::vector<GameEvent> ev_;
    Items items_;
    Gore gore_;
    Ambient ambient_;
    Fright fright_;
    Pet pet_;
    bool denGrip_[2] = {};
    glm::vec3 noteAt_[kNoteCount]{};
    int note_ = 0;
    float noteT_ = 0;
    struct Splat { float x, y, size, age; int layer; };
    std::vector<Splat> lens_;
    float bloody_[2] = {0, 0}, pulse_ = 0;
    int kills_ = 0;
    RigInput meIn_;
    Husk husk_;
    Stalker stalker_;
    Phase phase_ = N_REST;
    int fuses_ = 0, nightDeaths_ = 0, blips_ = 0;
    float lever_ = 0, nightT_ = 0, gloom_ = 0, fear_ = 0, charge_ = 1, breathT_ = 0, warnT_ = 0, hum_ = 0, leverSaid_ = 0, siren_ = 0, tell_ = 0, blipT_ = 0;
    float cardT_ = 0, cardFor_ = 1, titleT_ = kTitleTime;
    bool panicSaid_ = false;
    std::string card_, cardSub_;
    glm::vec3 cardCol_{1}, blip_[4]{};
    struct Hobs {
        bool open = false, booted = false, everOpened = false, armed = true, turned = false;   // turned: they know there are more pages
        int leaf = 0;
        int page = HOBS_GAMES, game = 0;
        float t = 0, boot = 3.0f, yaw = 0, hintT = 2.0f;
        glm::vec3 axis{0};                    // the screen is part of a cylinder round this upright line
        bool was[2] = {}, click[2] = {}, hit[2] = {};
        float u[2] = {}, v[2] = {}, depth[2] = {};   // where each hand points; depth: of the fingertip from the axis
        glm::vec3 tip[2]{};
        int hover[2] = {-1, -1}, last[2] = {-1, -1}, id = 0;
    } hobs_;
    bool hobsCard(Builder& b, float u, float v, int game);
    float hobsHalfWidth() const;
    bool hobsButton(Builder& b, float u, float v, float w, float h, const std::string& label, const glm::vec3& col, bool enabled = true, bool lit = false);
    void hobsRect(Builder& b, float u, float v, float w, float h, int layer, const glm::vec3& col, float alpha, float lift, float glow = 0, glm::vec4 uv = glm::vec4(0, 0, 1, 1), int flags = 2) const;
    void hobsText(Builder& b, float u, float v, float h, const std::string& s, const glm::vec3& col, int align = 0, float glow = 0.7f, float lift = 0.012f) const;
    Match match_;
    Ui ui_;
    MeshData uiMesh_;
    std::vector<int> pack_;
    int hand_[2] = {-1, -1};
    bool wasGrip_[2] = {}, wasTouch_[2] = {}, wasLamp_ = false, lamp_ = true, huskOn_ = true;
    glm::vec3 prevHand_[2]{}, lastVel_[2]{};
    glm::quat holdRot_[2]{};
    int zone_ = 0, room_ = 0, travel_ = -1, music_ = -2;
    float fade_ = 0, flicker_ = 1, shake_ = 0, noise_ = 0, beat_ = 0, time_ = 0, sayT_ = 0, refill_ = 0, coinFx_ = 0, wasImpact_ = 0;
    std::string say_, coinText_;
    glm::vec3 coinPos_{0};
    bool staticDirty_ = true, doorsDirty_ = true, saveWanted_ = false, first_ = true;
    int tab_ = 0, lastDoorKey_ = -1;
    RigPose me_;
    float meYaw_ = 0;
    bool meInit_ = false;
};
