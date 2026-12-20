#pragma once
#include "ape/body.h"
#include "ape/nav.h"
#include "decor/decor.h"

// Shared helpers of the modes that use AI apes.
struct BotApe {
    ApeFigure fig;
    NavWalker nav;
    float phase = 0, speed = 0, hp = 100, stun = 0, panic = 0;
    bool alive = true;
    int id = 0;
    glm::vec3 vel{0};         // flying (thrown) or being pushed
    bool airborne = false;
    // walks toward target along the graph; returns the speed it actually moved at
    float walk(const NavGraph& g, const CollisionWorld* w, const glm::vec3& target, float maxSpeed, float dt, float groundY);
    void place(const glm::vec3& floorPos, float yaw) { fig.pos = floorPos + glm::vec3(0, 0.62f * fig.scale, 0); nav.pos = floorPos; fig.yaw = yaw; }
    bool arrived(const glm::vec3& t, float r = 0.5f) const { return xzDist(nav.pos, t) < r; }
    glm::vec3 floorPos() const { return nav.pos; }
    void sync(float yaw) { fig.pos = nav.pos + glm::vec3(0, 0.62f * fig.scale, 0); fig.yaw = yaw; }
};

// a grid of nodes over the floor at height y, skipping spots inside walls and props; returns how many were added
int buildGridNav(NavGraph& g, const CollisionWorld& w, const glm::vec3& lo, const glm::vec3& hi, float step, float y, int tag = 0);

// the colours the AI apes wear
ApeLook botLook(int index);

// line of sight between two points (eye height)
bool canSee(const CollisionWorld* w, const glm::vec3& a, const glm::vec3& b);

// A small particle burst helper for impacts (sparks/dust) drawn directly into the dynamic mesh
void drawSpark(DecorBuilder& b, const glm::vec3& p, float size, int color);
