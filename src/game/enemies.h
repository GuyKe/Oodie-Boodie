#pragma once
#include <glm/glm.hpp>
#include <string>
#include <vector>

#include "decor/decor.h"

// The monsters of the Deep and how they fight. Data only (plus the code that draws them): the battle engine in battle.cpp runs
// whatever is described here. All designs, names and lines are this game's own.
enum EnemyId { EN_MOSSLING, EN_WICKLING, EN_MORTAR, EN_DRIP, EN_LUMOTH, EN_LANTERNMOTHER, EN_HUSHLING, EN_THISTLE, EN_ECHOKING, EN_COUNT };

enum BulletKind { BK_ORB, BK_SPIKE, BK_SPORE, BK_FLAME, BK_DROP, BK_BRICK, BK_NOTE, BK_STAR };

// One thing that spawns bullets during an enemy's turn.
struct Emitter {
    enum Type {
        AIMED,   // one bullet at the player
        FAN,     // `count` bullets spread over `spread` radians around the line to the player
        RING,    // `count` bullets in all directions from the enemy (a gap of `spread` radians at a random angle, 0 = none)
        RAIN,    // fall from the ceiling at random spots around the player
        WALL,    // a wall across the room with a gap of `spread` metres at a random place, moving toward the player
        SPIRAL,  // a bullet each shot, turning by `spread` radians per shot, from the enemy
        SEEK,    // slow bullets that curve toward the player
        BAR,     // a tall bar of bullets sweeping across the room sideways (a gap of `spread` metres)
        LANES,   // bullets that fly along fixed lanes (a row at y = 0.3 and one at head height), `count` lanes
    } type = AIMED;
    float t0 = 0, t1 = 99, period = 1.0f;
    int count = 1;
    float speed = 2.0f, spread = 0.0f, radius = 0.09f, damage = 3.0f;
    int kind = BK_ORB, color = DC_GREEN;
};

struct AttackDef {
    float duration = 6.0f;
    std::vector<Emitter> emitters;
    std::string say;  // what the monster says as the attack begins ("" = nothing)
};

struct ActDef {
    std::string label;      // "HUM"
    std::string text;       // what you do / what happens
    std::string reply;      // what the monster says ("" = nothing)
    int mercy = 0;          // how much it moves the monster toward being spared (can be negative)
    bool once = true;       // a second go does nothing more
    bool angers = false;    // the monster's next attack is harsher
};

enum Look { LOOK_MOSSLING, LOOK_WICKLING, LOOK_MORTAR, LOOK_DRIP, LOOK_LUMOTH, LOOK_LANTERNMOTHER, LOOK_HUSHLING, LOOK_THISTLE, LOOK_ECHOKING };

struct EnemyDef {
    int id = 0;
    std::string name;            // "MOSSLING"
    int look = 0;
    int maxHp = 20;
    int atk = 4, def = 1;        // shown by CHECK
    bool boss = false;
    float height = 1.4f;         // how tall the monster stands (where its dialogue box goes, where the bar floats)
    float scale = 1.0f;
    int voiceSound = 0;          // SoundId for its dialogue blips
    float voicePitch = 1.0f;
    int music = 4;               // MusicId
    std::string intro;           // "* A MOSSLING rolls out of the wall."
    std::string check;           // CHECK text
    std::vector<std::string> flavor;   // idle lines between turns
    std::vector<ActDef> acts;
    std::vector<AttackDef> attacks;    // used in order; a boss switches list with its health (see phases)
    std::vector<AttackDef> attacks2, attacks3;  // boss phases at < 60% and < 30% health
    std::string spareLine, killLine, fleeLine;
    std::vector<std::string> taunts;   // lines spoken at the start of turns
    int reward = 1;              // embers dropped
};

const EnemyDef& enemyDef(int id);

struct CreatureState {
    float time = 0;
    float hurt = 0;       // 0..1 flash after taking damage
    float mood = 0;       // -1 angry .. 0 normal .. 1 happy
    float hpFrac = 1;
    float attack = 0;     // 0..1 how far into its attack it is (wind-up pose)
    float spared = 0;     // 0..1 fading away after mercy
    float defeated = 0;   // 0..1 crumbling after a kill
    bool talking = false;
};
// Draws the creature standing at `pos` facing `yaw` into the dynamic decor mesh.
void buildCreature(DecorBuilder& b, int look, const glm::vec3& pos, float yaw, const CreatureState& st);
