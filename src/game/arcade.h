// The monkey games behind the H.O.B.S. screen. Each one is a map and a set of rules of its own; the Game only hands them hands and a
// head, and takes back sounds, words and pictures.
#pragma once
#include <string>
#include <vector>

#include "game/husk.h"
#include "game/map.h"
#include "game/rig.h"
#include "game/save.h"

namespace arcade {
inline glm::vec3 dirOf(float yaw) { return {std::sin(yaw), 0, std::cos(yaw)}; }
struct Ctx {
    float dt = 1.0f / 90, time = 0;
    glm::vec3 head{0};
    glm::quat look{1, 0, 0, 0};
    HandIn hands[2];
    bool grab[2] = {};                  // the grip closed this frame
    bool fire = false;                  // the right trigger was pulled this frame
    Rng* rng = nullptr;
    Save* save = nullptr;
    std::vector<GameEvent>* ev = nullptr;
    // what the game wants said
    std::string say, card, cardSub;
    float sayFor = 0, cardFor = 0;
    glm::vec3 cardCol{1};
    bool saveWanted = false;

    glm::vec3 forward() const { return look * glm::vec3(0, 0, 1); }
    void tell(const std::string& s, float seconds = 3) { say = s; sayFor = seconds; }
    void banner(const std::string& a, const std::string& b, float seconds, const glm::vec3& col) { card = a; cardSub = b; cardFor = seconds; cardCol = col; }
    void sound(int id, float gain = 1, float pitch = 1) { ev->push_back({GameEvent::Sfx, id, {}, pitch, gain}); }
    void soundAt(int id, const glm::vec3& p, float gain = 1, float pitch = 1) { sfx(*ev, id, p, gain, pitch); }
    void buzz(int hand, float k) { ev->push_back({GameEvent::Haptic, hand, {}, k}); }
    void teleport(const glm::vec3& floor) { ev->push_back({GameEvent::Teleport, 0, floor, 1}); }
    void coins(int n) { save->coins += n; saveWanted = true; }
};

// somebody else's monkey: walks the map's ways on all fours
struct Monkey {
    Walker walk;
    Gait gait;
    RigPose pose;
    glm::vec3 eye{0};
    int fur = 0, hat = 0;
    float slow = 0;
    bool reach = false;   // the right arm is held out (carrying, pointing)
    glm::vec3 reachAt{0};
    void place(const glm::vec3& p, float yaw, int fur, int hat);
    void update(float dt, float speed, std::vector<GameEvent>* ev = nullptr);
    void draw(SceneFrame& s, Builder& b, const Map& m, float t, const glm::vec3& viewer) const;
};

void sign(Builder& b, const glm::vec3& viewer, const glm::vec3& at, const std::string& s, float height, const glm::vec3& col, float glow = 1.4f);
void banana(Builder& b, const glm::vec3& at, float size, const glm::vec3& col, float glow, float yaw = 0);
// painted daylight: every face of a box has its own brightness and needs no lamp
void block(Builder& b, const glm::vec3& c, const glm::vec3& h, const glm::vec3& col, uint8_t layer, float texScale, bool solid);
void ground(Builder& b, float x0, float z0, float x1, float z1, const glm::vec3& col, uint8_t layer, float scale);
void sky(Builder& b, const glm::vec3& eye, const glm::vec3& top, const glm::vec3& horizon, const glm::vec3& low, float starry);
void boundary(Builder& b, float x0, float z0, float x1, float z1, float h);   // walls nobody can see
void palm(Builder& b, const glm::vec3& at, float height, float lean, uint32_t seed);

struct Mini {
    virtual ~Mini() = default;
    virtual void enter(Ctx& c, const Map& m) = 0;
    virtual void update(Ctx& c, const Map& m) = 0;
    virtual void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) = 0;
    virtual void wrist(std::string& big, std::string& small) const = 0;
    virtual std::string objective() const = 0;
    virtual bool tense() const { return false; }   // the faster music
};

// ---------------------------------------------------------------------------------------------- Vine Tower
struct Tower : Mini {
    static constexpr int kSteps = 36, kStage = 9;
    static constexpr float kSize = 30, kRise = 0.6f;
    struct Step { glm::vec3 top; float half; int stage; bool checkpoint, thorns, spinner, nuts; };
    static Step step(int i);
    static glm::vec3 goal();
    static void build(Map& m);
    int checkpoint = -1;                 // the last banana flag touched
    float clock = 0, wonT = 0, stun = 0;
    bool running = false, won = false;
    struct Nut { glm::vec3 pos; float speed; };
    std::vector<Nut> nuts;
    float nutT = 0;
    float spin(int i, float t) const { return t * (0.9f + 0.25f * step(i).stage) * (i % 2 ? 1.0f : -1.0f) + i; }
    void reset();
    void back(Ctx& c, const char* why);
    void enter(Ctx&, const Map&) override;
    void update(Ctx&, const Map&) override;
    void draw(const Ctx&, const Map&, SceneFrame&, Builder&) override;
    void wrist(std::string&, std::string&) const override;
    std::string objective() const override;
};

// ---------------------------------------------------------------------------------------------- Banana Heist
struct Heist : Mini {
    static constexpr float kSize = 30, kGoal = 10000;
    static constexpr int kBases = 4, kPedestals = 6, kKinds = 5;
    struct Kind { const char* name; int cost, rate; glm::vec3 col; };
    static const Kind kind[kKinds];
    static glm::vec3 base(int b);                     // 0 is yours
    static glm::vec3 pedestal(int b, int k);
    static void build(Map& m);
    struct Idol { int kind, base, slot, carrier; glm::vec3 pos; bool alive; };   // base -1: on the belt; carrier: -1 nobody, 0 you, 1.. rivals
    struct Rival { Monkey body; float bananas = 0, think = 0, stun = 0; int job = 0, target = -1; };
    std::vector<Idol> idols;
    Rival rival[kBases - 1];
    float bananas = 100, spawnT = 0, shield = 0, shieldWait = 0, overT = 0;
    int hand = -1, held = -1;                          // which hand carries what
    int winner = -1;
    int income(int b) const;
    int freeSlot(int b) const;
    void reset(Ctx&);
    void drop(Ctx&, int idol);                        // back where it came from
    void settle(int idol, int b);
    void enter(Ctx&, const Map&) override;
    void update(Ctx&, const Map&) override;
    void draw(const Ctx&, const Map&, SceneFrame&, Builder&) override;
    void wrist(std::string&, std::string&) const override;
    std::string objective() const override;
    bool tense() const override;
};

// ---------------------------------------------------------------------------------------------- Jungle Nights
struct Jungle : Mini {
    static constexpr float kSize = 44, kDay = 45, kNight = 65;
    static constexpr int kNights = 5, kHearts = 3, kLogs = 14, kFruit = 6, kBabies = 2;
    static glm::vec3 fire();
    static glm::vec3 tree(int i);
    static constexpr int kTrees = 46;
    static void build(Map& m);
    struct Thing { glm::vec3 pos; float back; int hand; };    // back > 0: gone, grows again
    Thing logs[kLogs]{}, fruit[kFruit]{};
    struct Baby { glm::vec3 pos; bool saved; int hand; };
    Baby babies[kBabies]{};
    Monkey lost[kBabies];
    int night = 1, hearts = kHearts, state = 0;          // 0 day, 1 night, 2 won, 3 lost
    float left = kDay, fuel = 60, hurtT = 0, overT = 0, growlT = 0;
    Walker beast;
    Gait beastGait;
    RigPose beastPose;
    bool hunting = false;
    float away = 0;                                   // the beast has slunk off
    float light() const { return fuel > 0 ? 2.5f + fuel * 0.065f : 0.0f; }
    void reset(Ctx&, const Map&);
    void enter(Ctx&, const Map&) override;
    void update(Ctx&, const Map&) override;
    void draw(const Ctx&, const Map&, SceneFrame&, Builder&) override;
    void wrist(std::string&, std::string&) const override;
    std::string objective() const override;
    bool tense() const override { return state == 1 && hunting; }
};

// ---------------------------------------------------------------------------------------------- Banana Bandit
struct Bandit : Mini {
    static constexpr float kSize = 28, kRound = 120;
    static constexpr int kMonkeys = 8, kCoins = 16, kSlingCoins = 8;
    enum Role { VILLAGER, BANDIT, RANGER };
    enum State { READY, PLAY, OVER };
    static void build(Map& m);
    struct One { Monkey body; int role = VILLAGER; bool out = false, sling = false, knows = false; float cool = 0, think = 0, waited = 0; glm::vec3 fell{0}; };
    One who[kMonkeys];                                 // 0 is you (its body is not drawn or moved)
    glm::vec3 coin[kCoins]{};
    float coinBack[kCoins]{};
    int state = READY, coins = 0, bandit = 1, winner = 0;
    float left = 6, cool = 0, nameT = 0;
    bool slingDown = false;
    int fumbled = -1;                                  // who just dropped it, and may not have it back for a while
    float fumbleT = 0;
    glm::vec3 slingAt{0};
    struct Shot { glm::vec3 a, b; float life; };
    std::vector<Shot> shots;
    void deal(Ctx&, const Map&, int you = -1);
    void outOf(Ctx&, int i, const char* how);
    void finish(Ctx&, int winner, const char* how);
    int shoot(Ctx&, const Map&, int from, const glm::vec3& origin, const glm::vec3& dir);   // who it hit, or -1
    void enter(Ctx&, const Map&) override;
    void update(Ctx&, const Map&) override;
    void draw(const Ctx&, const Map&, SceneFrame&, Builder&) override;
    void wrist(std::string&, std::string&) const override;
    std::string objective() const override;
    bool tense() const override { return state == PLAY; }
};
}  // namespace arcade
