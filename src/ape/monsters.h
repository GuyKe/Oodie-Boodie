#pragma once
#include <glm/glm.hpp>

#include "ape/body.h"
#include "decor/decor.h"

// The things that hunt you. All drawn procedurally, so jaws can open and limbs can move.
enum MonsterKind {
    M_HOLLOW,      // tall, grey, eyeless; its mouth splits wide when it hears you
    M_STILLBORN,   // a stone infant statue that only moves while nobody looks
    M_CRAWLER,     // a many-legged thing with a doll's face that hangs from ceilings and vents
    M_RIPPER,      // the hulking brute you can play: huge claws, a jaw full of teeth
    M_MAKO,        // a long-jawed water beast
    M_WARDEN,      // a tall guard in a mask who watches over the games
    M_LINGERER,    // a grin and two eyes in the dark
    M_DOLL,        // a giant doll whose head turns
    M_COUNT
};
const char* monsterName(int kind);
float monsterHeight(int kind);

// pos = the point on the floor under the creature. aux meanings: see monsters.cpp.
void drawMonster(DecorBuilder& b, int kind, const glm::vec3& pos, float yaw, float t, float aux1 = 0, float aux2 = 0);
// a monster's face filling the screen (the last thing you see)
void drawJumpscare(DecorBuilder& b, int kind, const glm::vec3& eye, const glm::vec3& fwd, float t);
// big claws for the player-monster: a fist/claw at a hand pose, joined to the shoulder by a thick forearm
void drawClaw(DecorBuilder& b, const glm::vec3& shoulder, const glm::vec3& hand, const glm::quat& rot, float open, int skin);
