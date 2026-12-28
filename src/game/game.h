#pragma once
#include "game/ambient.h"
#include "game/fright.h"
#include "game/husk.h"
#include "game/map.h"
#include "game/pet.h"
#include "game/match.h"
#include "game/save.h"
#include "game/things.h"
#include "game/ui.h"

enum Zone { Z_FACILITY, Z_LOBBY, Z_ARENA0, Z_ARENA1, Z_ARENA2, Z_SANDBOX, Z_COUNT };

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
    };
    static constexpr int kPack = 8;

    void init(const Save& s, uint32_t seed);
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
    bool caught() const { return husk_.state == Husk::SCARE; }
    void feedNoise(const glm::vec3& p, float loud);
    void setHusk(bool on) { huskOn_ = on; }
    float noiseLevel() const { return noise_; }
    int sellPack();

private:
    void hands(float dt);
    void doors(float dt);
    void panels();
    void arrive();
    void die();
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
