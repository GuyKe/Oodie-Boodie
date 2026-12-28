#pragma once
#include "game/husk.h"
#include "game/save.h"
#include "game/things.h"

// Be the Monster. Slot 0 is the player, the other seats are bots.
constexpr int kSeats = 8;
enum RipKind { RIP_ARM_L, RIP_ARM_R, RIP_HEAD, RIP_HALF, RIP_IMPALE };

struct Ape {
    std::string name;
    int fur = 0, hat = 0;
    bool monster = false, alive = true;
    int parts = PART_ALL;
    Walker walk;
    Gait gait;
    RigInput in;
    RigPose pose;
    float stamina = 1, think = 0, cry = 0, stun = 0, blood = 0;
    bool fleeing = false;
    int vote = -1, kills = 0;
    float down = 0;               // a sandbox dummy: how long it has been dead
    // being held
    int holder = -1;
    glm::vec3 eye{0};
    float heldT = 0;
    glm::vec3 pull{0};            // how far the grip has already moved a part of it
    int pullPart = 0;
    float bleedT = 0, wet = 0;    // since it was wounded; blood on its palms
    glm::vec3 trail{0};
    float eyeY() const { return pose.world[4][3].y; }
};

struct PlayerView {              // what the match needs to know about the person in the headset
    glm::vec3 head{0};
    glm::quat look{1, 0, 0, 0};
    const HandIn* hands = nullptr;
    const RigPose* body = nullptr;
    const RigInput* limbs = nullptr;
};

class Match {
public:
    enum State { LOBBY, PICK, HIDE, ROUND, RESULT };
    State state = LOBBY;
    float timer = 0;
    int map = 0, monster = -1, round = 0;
    int beast = MODEL_PLUSH, beastSkin = 0;          // which monster this round's monster is
    float chance() const { return std::min(1.0f, 0.34f * (sinceMonster_ + 1)); }   // that the player is picked next: more every time they are not
    bool active = false;                           // the player is in this mode
    std::vector<Ape> apes;
    int spin = 0;                                  // name shown while the monster is being picked
    std::string result;
    int earned = 0;

    void enter(const Map& lobby, const Save& s, Rng& r);                       // walks into the lobby
    void leave() { active = sandbox = false; apes.clear(); }
    // the sandbox: you are a monster, the others are dummies that are stood up again
    bool sandbox = false, dummiesWalk = true;
    int sandPick = 0;                              // which monster (any of them, for nothing)
    void startSandbox(const Map& m, int pick, Gore& gore, Rng& r);
    void wear(int pick, Gore& gore);
    // returns true when the whole party has to move to another map (see wantZone)
    bool update(float dt, const Map& m, Gore& gore, Rng& r, const PlayerView& p, Save& save, std::vector<GameEvent>& ev);
    int wantZone() const { return state == LOBBY || state == PICK ? 1 : 2 + map; }
    void arrive(const Map& m, Rng& r, glm::vec3& spawn, float& yaw);            // after the move: puts everybody somewhere
    int alive() const;
    int votes(int k) const { int n = 0; for (const Ape& a : apes) n += a.vote == k; return n; }
    bool playerMonster() const { return active && monster == 0 && state >= HIDE && state <= ROUND; }
    bool playerAlive() const { return !active || apes.empty() || apes[0].alive; }
    int playerParts() const { return !active || apes.empty() ? (int)PART_ALL : apes[0].parts; }
    void noise(const glm::vec3& p, float loud);
    void setMonster(int seat);                     // tests
    void rip(int victim, RipKind k, const glm::vec3& pull, Gore& gore, Rng& r, std::vector<GameEvent>& ev, int by, int hand = -1, bool eaten = false);
    void smash(int victim, const glm::vec3& p, const glm::vec3& n, Gore& gore, const CollisionWorld& w, Rng& r, std::vector<GameEvent>& ev, int by);   // thrown against something so hard that nothing holds

    void impale(int victim, const glm::vec3& dir, Gore& gore, Rng& r, std::vector<GameEvent>& ev, int by, int holder);   // run through: the body stays on the needle

    // the player is being held (by a bot monster)
    bool holding = false;
    glm::vec3 hold{0};
    float black = 0, red = 0;
    static constexpr float kPickTime = 5.0f, kHideTime = 14.0f, kRoundTime = 180.0f, kResultTime = 9.0f, kVoteTime = 25.0f;
    static constexpr float kPlushScale = 1.35f;

    struct Grab { int seat = -1, part = 0; float start = 0, t = 0; };           // the player's own hands as the monster
    Grab grabs[2];

private:
    void moveBot(int i, float dt, const Map& m, Rng& r, std::vector<GameEvent>& ev);
    void moveMonster(float dt, const Map& m, Gore& gore, Rng& r, const PlayerView& p, std::vector<GameEvent>& ev);
    void playerHands(float dt, const Map& m, Gore& gore, Rng& r, const PlayerView& p, std::vector<GameEvent>& ev);
    void wounded(int i, float dt, Gore& gore, Rng& r);
    void poseHeld(int i, float dt, const glm::vec3& eye, float yaw);
    void finish(const std::string& s, bool monsterWon, Save& save, std::vector<GameEvent>& ev);
    bool sees(const Map& m, int a, int b) const;
    glm::vec3 headOf(int i) const { return apes[i].eye; }
    void standUp(int i, const Map& m, Rng& r);
    void dummies(float dt, const Map& m, Gore& gore, Rng& r, std::vector<GameEvent>& ev);
    void release(Gore& gore, const glm::vec3& vel);   // whatever is on a needle comes off
    uint32_t spike_ = 0;                             // the body on the player's needle
    float spikeT_ = 0;
    int target_ = -1, victim_ = -1, sinceMonster_ = 0, lastSec_ = -1;
    RipKind plan_ = RIP_HEAD;
    float killT_ = 0, lost_ = 0, hint_ = 0, step_ = 0;
    bool ripped_ = false, bite_ = false;
    glm::vec3 lastSeen_{0}, killFace_{0, 0, 1}, killEye_{0}, prevHand_[2]{}, camFrom_{0}, heldEye_{0};
};
