// MONK GAMES: a great dormitory full of numbered monkeys, waiting for the first game to begin. The map is in monkhall.cpp, what
// lives in it in monk.cpp; the Game hands it hands and a head and takes back sounds, words and pictures.
#pragma once
#include <string>
#include <vector>

#include "game/husk.h"
#include "game/map.h"
#include "game/rig.h"
#include "game/save.h"

namespace monk {
constexpr float kW = 44, kZ0 = 6, kZ1 = 50, kH = 13.5f, kMid = kW / 2;   // the hall; the gate tunnel lies in front of z = kZ0
constexpr int kBeds = 720;                      // counted by a test
const glm::vec3 kBall{kMid, 8.3f, 25.0f};
constexpr float kBallR = 2.0f;

void build(Map& m);
// 0 banana, 1 leaf, 2 paw: the three signs of the house, as outlines
void emblem(Builder& b, int which, const glm::vec3& c, const glm::vec3& right, const glm::vec3& up, float size, float thick, const Mat& m);

struct Ctx {
    float dt = 1.0f / 90, time = 0;
    glm::vec3 head{0};
    glm::quat look{1, 0, 0, 0};
    HandIn hands[2];
    bool grab[2] = {};                          // the grip closed this frame
    Rng* rng = nullptr;
    Save* save = nullptr;
    std::vector<GameEvent>* ev = nullptr;
    // what comes back
    std::string say, card, cardSub;
    float sayFor = 0, cardFor = 0;
    glm::vec3 cardCol{1};
    bool saveWanted = false, leave = false;

    void tell(const std::string& s, float seconds = 4) { say = s; sayFor = seconds; }
    void banner(const std::string& a, const std::string& b, float seconds, const glm::vec3& col) { card = a; cardSub = b; cardFor = seconds; cardCol = col; }
    void sound(int id, float gain = 1, float pitch = 1) { ev->push_back({GameEvent::Sfx, id, {}, pitch, gain}); }
    void soundAt(int id, const glm::vec3& p, float gain = 1, float pitch = 1) { sfx(*ev, id, p, gain, pitch); }
    void buzz(int hand, float k) { ev->push_back({GameEvent::Haptic, hand, {}, k}); }
};

struct Hall {
    enum Kind { PLAYER, SITTER, KEEPER };
    struct Ape {
        int kind = PLAYER, number = 0, fur = 0, sign = 0;
        glm::vec3 pos{0};                       // of a sitter: the bed it sits on
        float yaw = 0, wait = 0, dazed = 0, cross = 0, aim = 0, sayT = 0, hush = 0;   // cross: seconds it wants to throw one back
        int pillow = -1, want = -1;
        std::string words;
        Walker walk;
        Gait gait;
        RigPose pose;
        glm::vec3 eye{0};
        float scale() const { return kind == KEEPER ? 1.35f : 1.0f; }
    };
    struct Pillow { glm::vec3 pos{0}, vel{0}; glm::quat rot{1, 0, 0, 0}; int held = -1; int by = -1; float air = 0; };   // held: 0, 1 your hands, 10 + ape; by: who threw it (-2 you)
    struct Feather { glm::vec3 pos, vel; float life, spin; glm::vec3 col; };
    struct Gold { glm::vec3 pos; bool got = false; float fly = 0; glm::vec3 from{0}; };

    std::vector<Ape> apes;
    std::vector<Pillow> pillows;
    std::vector<Feather> feathers;
    std::vector<Gold> gold;
    std::vector<glm::vec3> pile;                // where the bananas lie in the great glass ball, lowest first
    float bank = 0, lights = 1, dark = 0, t = 0, deskT = 0, gateT = 0, bump = 0, chatT = 0;
    int hits = 0, found = 0;
    bool deskArmed = true, allFound = false;

    void enter(Ctx& c, const Map& m);
    void update(Ctx& c, const Map& m);
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) const;
    void wrist(const Save& s, std::string& big, std::string& small) const;

private:
    void updateApe(Ctx& c, const Map& m, int i);
    void updatePillows(Ctx& c, const Map& m);
    void burst(Ctx& c, const glm::vec3& at, int n, const glm::vec3& col, float speed);
    void speak(Ape& a, const std::string& s, float seconds = 3) const { a.words = s; a.sayT = seconds; }
    void poseApe(Ape& a, float dt, const glm::vec3& look, std::vector<GameEvent>* ev);
};
std::string digits(int n);                      // 007
}  // namespace monk
