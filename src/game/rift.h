// The space platforms and the two games that start there.
//   NEXUS       a platform floating in space: portals, robots, and a second deck with the cosmetics
//   STAGE       the same platform again, with the screen, the votes and the countdown to the next incursion
//   INCURSION   two worlds, two teams, one collision course (riftwar.cpp)
//   SANDBOX     a small deck from which you watch incursions, start them and stop them (riftorbit.cpp)
//   EVENT HORIZON  a road of broken worlds, and a black hole that eats it behind you (horizon.cpp)
//   LAST STAND  a city, a hole in the sky and six star shards (riftsiege.cpp)
// The maps are in riftmaps.cpp, the looks of things in cosmos.cpp. The Game hands over hands and a head and takes back sounds, words, coins and pictures.
#pragma once
#include <string>
#include <vector>

#include "game/cosmos.h"
#include "game/husk.h"
#include "game/map.h"
#include "game/rig.h"
#include "game/save.h"
#include "game/ui.h"

namespace rift {
constexpr int kLooks = 4;                                 // earth, lava, ice, dark: a home for each (cosmos::Look)
constexpr float kDeck = 17, kDeckMid = 34, kWardrobe = 9; // radius of the main platform and the middle of its map; radius of the cosmetics deck
const glm::vec3 kWardrobeAt{69, 0, 34};
constexpr float kBase = 28, kCity = 56, kBaseMid = 60;    // on each world: the square with the silos, the city round it, the middle of the map
constexpr float kPlanetR = 120, kGap = 180;               // of both worlds, and the space between them when a match begins
constexpr int kVotes = 3, kTeam = 5, kSilos = 3, kCells = 14;

struct Pair { const char* name; const char* about; int a, b; };
extern const Pair kPairs[kVotes];
extern const char* const kWorldNames[kLooks];
const glm::vec3 kSkyDir = glm::normalize(glm::vec3(0, 0.75f, -1));   // where the other world comes from

void buildNexus(Map& m);
void buildStage(Map& m);
void buildWorld(Map& m, int look);
void buildCity(Map& m);
void buildOrbit(Map& m);
void buildHorizon(Map& m);
bool through(const Marker& k, float r, const glm::vec3& head);   // the head goes through a ring

struct Ctx {
    float dt = 1.0f / 90, time = 0;
    glm::vec3 head{0};
    glm::quat look{1, 0, 0, 0};
    HandIn hands[2];
    bool grab[2] = {}, pull[2] = {};            // the grip / the trigger closed this frame
    bool a = false, b = false;                  // A, and B or Y, went down this frame
    bool uiBusy = false;                        // the watch's screen is open
    Rng* rng = nullptr;
    Save* save = nullptr;
    Ui* ui = nullptr;
    Builder* panel = nullptr;                   // where panels are drawn during update()
    std::vector<GameEvent>* ev = nullptr;
    // what comes back
    std::string say, card, cardSub;
    float sayFor = 0, cardFor = 0, shake = 0;
    glm::vec3 cardCol{1};
    bool saveWanted = false;
    int go = -1;                                // travel to this zone
    glm::vec3 back{1e9f};                       // put the player's feet here

    glm::vec3 gaze() const { return look * glm::vec3(0, 0, 1); }
    glm::vec3 aim(int h) const { return glm::normalize(hands[h].rot * glm::vec3(0, -0.35f, -1)); }
    void tell(const std::string& s, float seconds = 4) { say = s; sayFor = seconds; }
    void banner(const std::string& x, const std::string& y, float seconds, const glm::vec3& col) { card = x; cardSub = y; cardFor = seconds; cardCol = col; }
    void sound(int id, float gain = 1, float pitch = 1) { ev->push_back({GameEvent::Sfx, id, {}, pitch, gain}); }
    void soundAt(int id, const glm::vec3& p, float gain = 1, float pitch = 1) { sfx(*ev, id, p, gain, pitch); }
    void buzz(int hand, float k) { ev->push_back({GameEvent::Haptic, hand, {}, k}); }
};

struct Bot {                                    // a robot citizen nobody is steering
    std::string name;
    int paint = 0, cape = 0, hat = 0;
    Walker walk;
    Gait gait;
    RigPose pose;
    glm::vec3 eye{0}, lookAt{0};
    float wait = 0, sayT = 0, speed = 1.9f, down = 0;
    std::string words;
    int job = 0;                                // in a match: what it is on its way to do
    float purse = 0;
    void place(const glm::vec3& p, float yaw) { walk = Walker(); walk.pos = p; walk.yaw = yaw; walk.look = {std::sin(yaw), 0, std::cos(yaw)}; gait = Gait(); }
    void speak(const std::string& s, float seconds = 3.5f) { words = s; sayT = seconds; }
    void step(Ctx& c, const Map& m, const glm::vec3& look);   // walks its path and moves its body
};
void nameBots(std::vector<Bot>& bots, int n, Rng& r);
void drawBot(const Bot& a, const Ctx& c, SceneFrame& s, Builder& b, float nameDist = 10);

// ---------------------------------------------------------------------------------------------- the lobby
struct Nexus {
    std::vector<Bot> bots;
    float t = 0, chatT = 3, enterT = 0;
    void enter(Ctx& c, const Map& m);
    void update(Ctx& c, const Map& m);
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) const;
};
// ---------------------------------------------------------------------------------------------- the vote
struct Stage {
    static constexpr float kWait = 40;
    std::vector<Bot> bots;
    int vote[16] = {};                          // 0 = you; -1 none
    float left = kWait, t = 0, chatT = 2, flash = 0;
    int shown = 0, ending = 0, chosen = -1;     // the match that is still running: which pair, how it ends
    void enter(Ctx& c, const Map& m);
    void update(Ctx& c, const Map& m);
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) const;
    int votes(int k) const;
};
// ---------------------------------------------------------------------------------------------- the match
struct Flight {                                 // a hero in the air: A starts and stops it, the right hand steers
    bool on = false, cruise = false;
    glm::vec3 vel{0}, delta{0};
    float t = 0;
};
struct War {
    enum State { INTRO, FIGHT, END };
    enum How { NONE, STOPPED, WE_WON, WE_LOST, BOTH_LOST };
    static constexpr float kTime = 270;         // until they touch, if nobody does anything
    static constexpr float kShieldCost = 150, kGenCost = 120, kMissileCost = 60, kNovaCost = 200, kRepairCost = 180;
    static constexpr int kHeroPrice = 1500;     // in spacecoins, once: after that the armour is yours in every match
    static constexpr float kArmourWait = 45, kArmourMend = 40;   // seconds until armour you already own is ready, and until it is whole again
    static constexpr float kIntro = 12.5f, kFar = 258;           // the other world comes out of a portal in the sky, this much further away than it stops
    static constexpr float kEscape = 200;       // pushed this far apart they are free of each other
    struct Rocket { int team = 0; bool nova = false; glm::vec3 from{0}, to{0}, pos{0}, dir{0, 1, 0}; float t = 0, life = 8, size = 1.4f; bool mine = false; std::vector<glm::vec3> trail; float puff = 0; int doom = 0; float fire = 0; bool turned = false; };   // turned: Polarity has sent it home   // doom: 0 their guns have not seen it, 1 they will hit it, 2 they will miss
    struct Fx { glm::vec3 pos{0}; float t = 0, life = 1, size = 3; glm::vec3 col{1}; bool foe = false; };   // foe: it sits on the other world and moves with it
    struct Fire { glm::vec3 pos{0}; float t = 0; bool foe = false; };   // where a missile came down it burns for a while
    struct Shot { glm::vec3 a{0}, b{0}, col{1}; float t = 0, w = 0.1f; };
    enum GunKind { RIFLE, RAIL, ROCKETS, GUNS };
    struct Gun { int kind = RIFLE; glm::vec3 home{0}, pos{0}; float yaw = 0, cool = 0; int hand = -1; };   // on a roof, until somebody takes it
    static constexpr float kRocketCost = 15;    // energy, for one from the launcher
    struct Champion { int team = 1; glm::vec3 pos{0}, vel{0}, goal{0}, aimAt{0}; float hp = 100, t = 0, think = 0, fire = 0, stun = 0; int suit = 1; std::string name; bool pushing = false; };
    struct Side { float hp = 100, purse = 60, gens = 0, shield = 0; bool hero = false; float nextHero = 1e9f, nextShot = 9, price = 60; std::vector<int> crew; };

    int pair = 0, home = 0, foe = 0;            // looks of the two worlds
    State state = INTRO;
    How how = NONE;
    float t = 0, endT = 0, gap = kGap, closing = 0, base = 0, flash = 0, red = 0, whenT = 0;
    Side side[2];                               // 0 is yours
    std::vector<Bot> bots;                      // your four
    std::vector<Rocket> rockets;
    std::vector<Fx> fx;
    std::vector<Fire> fires;
    std::vector<Shot> tracers;
    std::vector<Gun> guns;
    std::vector<Champion> heroes;               // the ones you are not
    struct Cell { glm::vec3 pos{0}; float off = 0; };
    std::vector<Cell> cells;
    float silo[kSilos] = {}, foeSilo[kSilos] = {};   // seconds until the next one is on the rails, here and over there
    int fired[2] = {};                          // missiles that went up, on each side
    // you
    bool hero = false;
    enum Kind { ARMOUR, POLARITY, REGENT };
    int kind = ARMOUR;                          // which hero
    float teleCool = 0;                         // Regent: until he can throw a missile again
    bool pull = false;                          // Regent: his grips draw the worlds together instead of apart
    static constexpr float kTeleWait = 60;
    int marked = -1;                            // the rocket Polarity is pointing at
    static constexpr int kPolarPrice = 3000;    // spacecoins, once
    static constexpr float kControlCost = 100, kBombCost = 1300;   // energy
    struct Bomb { int state = 0, hand = -1; glm::vec3 pos{0}, vel{0}, from{0}, last{0}; float t = 0; };   // state: 0 none, 1 over the button, 2 in his hand, 3 on its way
    Bomb bomb;
    static glm::vec3 buttonAt() { return {kBaseMid, 0.55f, kBaseMid}; }
    float energy = 80, heroHp = 100, novaCool = 0, pushing = 0, beamT = 0, turretT = 0, rumble = 0, sound = 0, hurtT = 0;
    glm::vec3 beamEnd{0};
    int beaming = 0, turret = -1, gens = 0;     // beaming: 1 the other world, 2 a hero, 3 nothing
    float dealt = 0, pushed = 0;
    int shots = 0, stopped = 0, earned = 0;
    float flak = 0.30f;                            // how often their guns get one of our missiles (a nova: half as often)
    int theyStopped = 0;
    bool told[8] = {};
    float armour = kArmourWait;                 // seconds until the hero can be put on
    int cue = 0;                                // of the opening
    Flight fly;

    void begin(int pairIndex, int homeLook, int foeLook) { *this = War(); pair = pairIndex; home = homeLook; foe = foeLook; }
    void enter(Ctx& c, const Map& m);
    void update(Ctx& c, const Map& m);
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) const;
    glm::vec3 homePos() const { return {kBaseMid, -kPlanetR - 0.4f, kBaseMid}; }
    glm::vec3 foePos() const { return homePos() + kSkyDir * (2 * kPlanetR + gap); }
    glm::vec3 foeBase() const { const glm::vec3 c = foePos(); return c + glm::normalize(glm::vec3(kBaseMid, 0, kBaseMid) - c) * kPlanetR; }
    glm::vec3 foeGunAt(int i) const;             // the guns they shoot at ours with
    glm::vec3 foeSiloAt(int i) const;           // on the ground of the other world
    float portal() const;                       // how far open the hole in the sky is, 0..1
    float left() const;                         // seconds until they touch at this speed (999: they will not)
    bool launch(Ctx& c, const Map& m, int team, int from, bool nova, bool mine);
    void hurt(Ctx& c, int team, float k);
    void finish(Ctx& c, How h);
    bool buy(Ctx& c, float cost, const glm::vec3& at);
    void becomeHero(Ctx& c, int as = ARMOUR);
    void becomeHero0(int as = ARMOUR) { hero = true; kind = as; heroHp = 100; }        // for pictures
    void hurt0(int team) { broke = team; }                   // for pictures and tests: that world breaks on the next frame
    int broke = -1;
    float padT = 0;
    static glm::vec3 padThrow(const glm::vec3& head, const glm::vec3& roof);   // the speed that carries a head onto a roof
private:
    void updateRockets(Ctx& c, const Map& m);
    void updateCrew(Ctx& c, const Map& m);
    void updateFoes(Ctx& c, const Map& m);
    void updateHeroes(Ctx& c, const Map& m);
    void updateGuns(Ctx& c, const Map& m);
    void track(Ctx& c);                         // smoke behind the missiles, fires, shots: what only has to age
    void updateFlight(Ctx& c, const Map& m);
    void updatePowers(Ctx& c, const Map& m);
    void updatePolarity(Ctx& c);
    void updateRegent(Ctx& c);
    void updateBomb(Ctx& c);
    void wornOut(Ctx& c);
    void panels(Ctx& c, const Map& m);
    void boom(Ctx& c, const glm::vec3& p, float size, const glm::vec3& col, bool foe, float loud = 1);
    void shatter(Ctx& c, int team);
    void down(Ctx& c, Rocket& r, float loud);   // shot out of the sky
};
// ---------------------------------------------------------------------------------------------- the sandbox: incursions to look at
struct Orbit {
    static constexpr float kR = 44, kFarGap = 135, kDeckR = 13, kMid = 30;   // of the worlds; between them; of your deck and the middle of its map
    struct World { bool on = false; int look = 0, which = 0; glm::vec3 pos{0}, vel{0}, hit{0, 1, 0}; float hp = 100, spin = 0, age = -1, out = 1; };   // age >= 0: it is breaking; out: how far it is through its portal
    struct Shot { glm::vec3 from{0}, to{0}, pos{0}, dir{0, 1, 0}; int by = 0; float t = 0, life = 4, harm = 4; std::vector<glm::vec3> trail; float puff = 0; };
    struct Fx { glm::vec3 pos{0}; float t = 0, life = 1, size = 3; glm::vec3 col{1}; };
    World w[3];                                 // the pair, and the one that comes for you
    int pick[2] = {0, 1};
    float gap = kFarGap, rate = 0, speed = 1, crash = -1, t = 0, doneT = 0, flash = 0, sound = 0, next[2] = {1, 2}, shield = 0;
    bool missiles = false, heroes = false, meteors = false;
    std::vector<Shot> shots;
    std::vector<Fx> fx;
    // you, if you like: 1 the hero, 2 Polarity, 3 Regent (tried on the pads; only out here)
    int hero = 0, onPad = -1;
    bool pulling = false;                       // Regent: his grips draw the worlds together
    float throwCool = 0;
    // the forge: 1 the crust is adrift, 2 you are on the world you made, 3 it is whole
    static constexpr int kPlates = 8, kCracks = 50;
    static constexpr float kCoreR = 7, kNewX = 145;
    struct Plate { glm::vec3 pos{0}, rest{0}; float spin = 0; bool home = false; };
    Plate plates[kPlates];
    float gold[kCracks] = {}, forgeT = 0, holdDist = 0;
    int forge = 0, held = -1, holdHand = 0, aimed = -1;
    static glm::vec3 coreAt();
    static glm::vec3 newWorld();
    static glm::vec3 plateHome(int k);
    static void crack(int i, glm::vec3& a, glm::vec3& b);
    static glm::vec3 pourAt(const glm::vec3& hand, const glm::vec3& aim);
    float poured() const;
    void startForge(Ctx& c);
    Flight fly;
    int beaming = -1;                           // which world your beam is on; 3: none
    glm::vec3 beamEnd{0};
    float pushing = 0, hum = 0;
    // after a match that you lost: the same end, seen from out here
    int replay = 0;                             // War::How
    int earned = 0;

    void lost(int how, int home, int foe, int coins) { *this = Orbit(); replay = how; pick[0] = home; pick[1] = foe; earned = coins; }
    void enter(Ctx& c, const Map& m);
    void update(Ctx& c, const Map& m);
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) const;
    glm::vec3 mid() const { return {kMid, 48, kMid - 176}; }
    glm::vec3 axis() const { return glm::normalize(glm::vec3(1, 0.16f, 0.22f)); }
    void spawn(Ctx& c);                         // two worlds, each out of its own portal
    void sendOne(Ctx& c);                       // one, straight at you
    void apart(Ctx& c);
    void breakOne(Ctx& c, int k, const glm::vec3& hit);
    void clear();
private:
    void panel(Ctx& c, const Map& m);
    void updateTrial(Ctx& c, const Map& m);
    void updateForge(Ctx& c, const Map& m);
    void drawForge(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) const;
    void updateFlight(Ctx& c, const Map& m);
    void boom(Ctx& c, const glm::vec3& p, float size, const glm::vec3& col);
};
// ---------------------------------------------------------------------------------------------- the second game
struct Siege {
    enum State { READY, WAVE, REST, BOSS, FIST, SNAP, WON, LOST };
    enum Kind { DRONE, HUNTER, BRUTE, TYRANT };
    static constexpr int kWaves = 5;
    struct Foe { int kind = DRONE; glm::vec3 pos{0}, vel{0}, goal{0}; float hp = 1, maxHp = 1, think = 0, fire = 2, flash = 0, seed = 0, windup = 0; bool dead = false; RigPose pose; };
    struct Bolt { glm::vec3 pos{0}, vel{0}; int by = 0; float life = 3, size = 0.09f, hurt = 1; glm::vec3 col{1}; };   // by: -1 theirs, 0 you, 1.. robots
    struct Dust { glm::vec3 pos{0}, vel{0}, col{1}; float life = 1, size = 0.05f; };
    State state = READY;
    int wave = 0, spawned = 0, toSpawn = 0, shards = 0, kills = 0, earned = 0, downs = 0;
    float t = 0, stateT = 0, spawnT = 0, core = 100, hp = 100, charge[2] = {}, hurtT = 0, flash = 0, downT = 0, fistT = 0;
    std::vector<Bot> bots;
    std::vector<Foe> foes;
    std::vector<Bolt> bolts;
    std::vector<Dust> dust;
    std::vector<War::Fx> fx;
    glm::vec3 drop{0};                          // where the next shard lies or falls
    float dropFrom = 0;
    bool dropped = false;
    void enter(Ctx& c, const Map& m);
    void update(Ctx& c, const Map& m);
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) const;
    void next(Ctx& c, State s);
    void spawn(Ctx& c, int kind);
    void hit(Ctx& c, Foe& f, float k, const glm::vec3& at, int by);
private:
    void updateFoes(Ctx& c, const Map& m);
    void updateBolts(Ctx& c, const Map& m);
    void updateBots(Ctx& c, const Map& m);
    void dusty(Ctx& c, const glm::vec3& p, int n, const glm::vec3& col, float speed, float life = 1.2f);
};

// ---------------------------------------------------------------------------------------------- the race against the black hole
struct Horizon {
    enum State { READY, COUNT, RUN, CAUGHT, WON };
    enum Kind { DECK, ROAD, ROOF, STONE, ICE };
    static constexpr int kLevels = 3, kRivals = 5, kPerDash = 4;
    static constexpr float kHoleR = 11, kTear = 3.4f, kStoneFall = 1.7f;
    static const char* const kLevelNames[kLevels];
    struct Slab {                               // a piece of the course: its top is a rectangle
        int kind = ROAD;
        glm::vec3 c{0};                         // the middle of the top
        float turn = 0, hx = 2, hz = 2;         // which way it leads (0: -z), half its width and length
        bool pad = false;                       // a plate at its end throws you to the next one
        glm::vec3 ahead() const, in() const, out() const;
        float farEnd() const;                   // the smallest z of it: when the hole is there, it is gone
    };
    static const std::vector<Slab>& course();   // slab i is room i of the map
    static int biomeOf(int slab);               // 0 city, 1 fire, 2 ice
    struct Node { glm::vec3 p; float s; int slab; bool air, pad; };   // air: from here to the next one it is a jump
    static const std::vector<Node>& track();
    static float length();
    static glm::vec3 pointAt(float s, float lane, bool* air, int* slab);
    static const std::vector<glm::vec3>& sparkSpots();
    static glm::vec3 throwTo(const glm::vec3& head, const glm::vec3& to);

    struct Runner { float lane = 0, s = 0, pace = 2, drive = 0.5f, trip = 9, downT = 0, fall = 0, goneT = 0; glm::vec3 vel{0}; bool air = false, gone = false, home = false; };
    struct Stone { glm::vec3 to{0}, dir{0, 1, 0}; uint32_t seed = 1; float t = 0; };
    struct Bit { glm::vec3 pos{0}, vel{0}, col{1}; float life = 1, size = 0.05f; };
    struct Piece { int slab = 0; float t = 0; };   // torn off, on its way in

    State state = READY;
    int level = 0;
    float t = 0, stateT = 0, clock = 0, front = 1e9f;   // front: everything with a larger z than this is gone
    float at = 0, furthest = 0;                 // along the track, in metres
    int on = 0, biome = 0;                      // the piece you were on last
    int sparks = 0, charge = 0, dashes = 0, falls = 0, beeps = 0, place = 0, homes = 0, earned = 0, runs = 0, lastLevel = 0;
    float dashT = 0, padT = 0, stoneT = 4, rumble = 0, hum = 0, flash = 0, red = 0, holeSize = 1, lastTime = 0, lastFar = 0;
    bool best = false, told = false, lastWon = false;
    Flight fly;                                 // once it has you
    std::vector<Bot> bots;
    std::vector<Runner> runners;
    std::vector<Stone> stones;
    std::vector<Bit> bits;
    std::vector<Piece> pieces;
    std::vector<uint8_t> torn, got;             // per piece; per spark
    void enter(Ctx& c, const Map& m);
    void update(Ctx& c, const Map& m);
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) const;
    void start(Ctx& c);
    glm::vec3 holeAt() const;
    float lead(const glm::vec3& head) const;    // metres between you and the end
    void hideTorn(std::vector<uint8_t>& visible) const;
private:
    void ready(Ctx& c);
    void finish(Ctx& c, State how);
    void panel(Ctx& c, const Map& m);
    void updateRunners(Ctx& c, const Map& m);
    void updateStones(Ctx& c);
    void dust(Ctx& c, const glm::vec3& p, int n, const glm::vec3& col, float speed, float life);
};
void drawHole(Builder& b, const glm::vec3& eye, const glm::vec3& p, float R, float t, const glm::vec3& up, float power, int fine);   // fine 0: tiny .. 2: the one that eats worlds

struct Rift {                                   // everything together, as the Game keeps it
    Nexus nexus;
    Stage stage;
    War war;
    Siege siege;
    Orbit orbit;
    Horizon horizon;
    bool reward = false;                         // a world was made: tell them in the lobby
    int fieldFor(Rng& r, int pair, int& foeLook) const;   // which world of the pair you get
};
void whiteout(Builder& b, const glm::vec3& eye, const glm::vec3& f, const glm::vec3& u, const glm::vec3& col, float alpha);   // the whole view goes bright
void sign(Builder& b, const glm::vec3& viewer, const glm::vec3& at, const std::string& s, float height, const glm::vec3& col, float glow);   // turned to the viewer
std::string clockOf(float seconds);             // 1:05
void robotLook(const Save& s, int& skin);       // the player's colour
void drawBattleHat(Builder& b);                 // at the top of the head
void drawRegentShirt(Builder& b);               // at the chest
void drawIronMask(Builder& b);                  // at the top of the head
}  // namespace rift
