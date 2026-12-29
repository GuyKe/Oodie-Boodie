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

// a monkey that stands about: a rival on a stage, a defender on a stump, a face in the crowd
struct ApeLook {
    glm::vec3 pos{0};
    float yaw = 0, scale = 1, bob = 0, turn = 0;          // turn: the head, against the body
    int fur = 0, hat = 0;
    glm::vec3 tint{1};
    bool arm[2] = {};                                     // hands somewhere else than on the floor
    glm::vec3 hand[2]{};
};
glm::vec3 ape(SceneFrame& s, Builder& b, const Map& m, float t, const ApeLook& q);
void daylight(SceneFrame& s, const glm::vec3& mid, const glm::vec3& col, float power);   // one great lamp for whoever is not painted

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
    virtual int tune() const { return 5; }         // MUS_GAMES
    virtual void walls(Builder&) const {}          // what is in the way and can move (collision only); count wallsNow up when it does
    int wallsNow = 0;
    virtual bool band() const { return false; }    // it makes its own music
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

// ---------------------------------------------------------------------------------------------- Scribble Beast
struct Scribble : Mini {
    static constexpr float kCell = 2.2f, kWallH = 2.3f, kSize = 13 * kCell, kBoardW = 1.5f, kBoardH = 1.1f;
    static constexpr int kCells = 13, kInks = 5, kHits = 5, kHearts = 3, kRubbers = 3, kMaxSegs = 800;
    enum State { DRAW, BIRTH, RUN, WON, LOST };
    static bool wall(int cx, int cz);
    static glm::vec3 cell(int cx, int cz) { return {(cx + 0.5f) * kCell, 0, (cz + 0.5f) * kCell}; }
    static glm::vec3 board();                               // the middle of the paper; it faces +z
    static void build(Map& m);
    struct Seg { glm::vec2 a, b; uint8_t ink; bool alive; };
    std::vector<Seg> segs;                                  // on the paper while drawing; fitted to a body (height 1, feet at 0) afterwards
    std::vector<glm::vec2> hull;                            // the paper it was cut out of
    glm::vec2 pen[2]{}, last[2]{};
    bool down[2] = {}, was[2] = {};
    int ink = 0, state = DRAW, hits = 0, hearts = kHearts, level = 1;
    float share[kInks] = {};                                // how much of it is each colour
    float t = 0, scratch = 0, stun = 0, hurtT = 0, trick = 0, dance = 0, growl = 0;
    Walker beast;
    float beastY = 0, hop = 0, face = 0, grow = 1;
    struct Rubber { glm::vec3 pos, vel; int state, hand; float t; };   // 0 waiting, 1 held, 2 flying, 3 gone
    Rubber rubber[kRubbers]{};
    struct Bit { glm::vec3 pos, vel; float life; uint8_t ink; };
    std::vector<Bit> bits;
    bool has(int i) const { return share[i] > 0.25f; }
    float size() const { return has(2) ? 2.5f : 1.8f; }
    float speed() const { return 1.55f + 0.12f * level + 0.10f * hits + (has(1) ? 0.55f : 0.0f); }
    glm::vec3 onBeast(const glm::vec2& p) const;            // a point of the drawing, in the world
    void line(const glm::vec2& a, const glm::vec2& b);
    void finishDrawing(Ctx&);
    void rub(Ctx&, const glm::vec3& at);
    void putRubber(Ctx&, int i);
    void toBoard(Ctx&);
    void enter(Ctx&, const Map&) override;
    void update(Ctx&, const Map&) override;
    void draw(const Ctx&, const Map&, SceneFrame&, Builder&) override;
    void wrist(std::string&, std::string&) const override;
    std::string objective() const override;
    bool tense() const override { return state == RUN; }
};

// ---------------------------------------------------------------------------------------------- Bongo Battle
struct Bongo : Mini {
    static constexpr float kSize = 26, kAhead = 2.0f, kGood = 0.16f, kPerfect = 0.075f;
    static constexpr int kLanes = 4;
    enum State { PICK, PLAY, OVER };
    static void build(Map& m);
    struct Note { float at; int lane, phrase, step; int state; };     // 0 coming, 1 hit, 2 missed
    std::vector<Note> notes;
    glm::vec3 kit{0};                                       // the middle of your drums
    bool in[2][kLanes] = {};
    float flash[kLanes] = {}, theirs[kLanes] = {}, miss = 0, beat = 0;
    int state = PICK, song = 0, combo = 0, best = 0, hit = 0, perfect = 0, missed = 0, segment = 0, theirNext = 0;
    float clock = 0, health = 0.5f, overT = 0;
    bool won = false;
    int stars = 0;
    std::string word;
    float wordT = 0;
    struct Spark { glm::vec3 pos, vel; float life; int lane; };
    std::vector<Spark> sparks;
    glm::vec3 drum(int lane) const;
    static glm::vec3 rival();
    static glm::vec3 rivalDrum(int lane);
    float length() const;                                   // of the song, in seconds
    int accuracy() const { return hit + missed ? hit * 100 / (hit + missed) : 100; }
    void start(Ctx&, int song);
    void strike(Ctx&, int lane, int hand);
    void burst(Ctx&, const glm::vec3& at, int lane, int n);
    void enter(Ctx&, const Map&) override;
    void update(Ctx&, const Map&) override;
    void draw(const Ctx&, const Map&, SceneFrame&, Builder&) override;
    void wrist(std::string&, std::string&) const override;
    std::string objective() const override;
    bool band() const override { return state != PICK; }
};

// ---------------------------------------------------------------------------------------------- Canopy Defense
struct Canopy : Mini {
    static constexpr float kSize = 14;
    static constexpr int kKinds = 4, kBugs = 5, kWaves = 10, kMaxTowers = 12, kTopLevel = 3, kLives = 20;
    enum State { BUILD, WAVE, WON, LOST };
    enum { THROWER, CANNON, DRUMMER, BEES };
    struct Kind { const char* name; const char* what; int cost; float range, damage, every; glm::vec3 col; };
    static const Kind kind[kKinds];
    struct BugKind { float hp, speed; int pay; float size; int cost; glm::vec3 col; };
    static const BugKind bugKind[kBugs];
    static glm::vec3 along(float d, glm::vec3* dir = nullptr);     // the trail, by distance walked
    static float trail();                                   // how long it is
    static float offTrail(const glm::vec3& p);              // how far a point is from it
    static glm::vec3 shelf(int k);
    static glm::vec3 basket();
    static glm::vec3 gong();
    static void build(Map& m);
    struct Tower { int kind, level; glm::vec3 pos; float cool, yaw, throwT; };
    struct Bug { int kind; float hp, full, d, slow, hitT; int id; };
    struct Shot { int kind, target; glm::vec3 from, at; float t, dur, damage; };
    struct Puff { glm::vec3 pos; float life, size; glm::vec3 col; };
    std::vector<Tower> towers;
    std::vector<Bug> bugs;
    std::vector<Shot> shots;
    std::vector<Puff> puffs;
    std::vector<int> queue;                                 // what is still to come this wave
    struct Held { bool on = false, fresh = false; Tower was{}; } held[2];
    int state = BUILD, wave = 0, money = 300, lives = kLives, nextId = 1;
    float wait = 40, spawnT = 0, overT = 0, slap[2] = {}, bite = 0;
    glm::vec3 spot(const Ctx& c, int h) const;              // where a held monkey would land
    int same(const Tower& t, const glm::vec3& p) const;     // the one it would join with
    bool fits(const glm::vec3& p) const;
    void startWave(Ctx&);
    void hurt(Ctx&, Bug& b, float damage);
    void reset();
    void enter(Ctx&, const Map&) override;
    void update(Ctx&, const Map&) override;
    void draw(const Ctx&, const Map&, SceneFrame&, Builder&) override;
    void wrist(std::string&, std::string&) const override;
    std::string objective() const override;
    bool tense() const override { return state == WAVE && (wave == 5 || wave == kWaves); }
};
}  // namespace arcade
