#pragma once
#include <glm/glm.hpp>
#include <vector>

#include "collision_world.h"

// Tunables. Defaults are the values shipped in the reference prefab.
struct LocoParams {
    int velocityHistorySize = 8;
    float maxArmLength = 1.5f;
    float unStickDistance = 1.0f;
    float velocityLimit = 0.4f;     // below this speed a push does not launch you
    float maxJumpSpeed = 6.5f;
    float jumpMultiplier = 1.1f;
    float minimumRaycastDistance = 0.05f;  // hand sphere radius
    float defaultSlideFactor = 0.03f;
    float defaultPrecision = 0.995f;
    float headRadius = 0.15f;
    float gravity = 9.8f;
    // Body used to collide the rig while airborne (the reference used a Unity rigidbody + capsule).
    float restHeight = 0.35f;       // how high the head sits above the ground at rest: lower = closer to the floor
    float bodyRadius = 0.15f;
    float bodyOffset() const { return restHeight - bodyRadius; }  // body sphere centre below the head
    float bodyFrictionRate = 10.0f; // horizontal damping per second while the body touches something
};

// Hand-anchored arm locomotion. Tracked poses come in "local" (stage) space; the rig offset is what
// moves you through the world: world = rig + local.
class ArmLocomotion {
public:
    ArmLocomotion(const CollisionWorld* world, LocoParams p = {}) : world_(world), p_(p) {}

    // Place the rig so the body rests on the ground under the head; call once with the first tracked pose.
    // origin: the world-space floor point to start standing on (x/z of the head, y of the ground).
    void reset(const glm::vec3& headLocal, const glm::vec3 handLocal[2], const glm::vec3& origin = glm::vec3(0));
    void update(float dt, const glm::vec3& headLocal, const glm::vec3 handLocal[2], bool movementEnabled = true);

    const glm::vec3& rig() const { return rig_; }
    glm::vec3 headWorld() const { return rig_ + headLocal_; }
    const glm::vec3& handWorld(int h) const { return lastHand_[h]; }  // where the hand "is" (stuck on surfaces)
    bool handTouching(int h) const { return wasTouching_[h]; }
    const glm::vec3& velocity() const { return vel_; }
    LocoParams& params() { return p_; }
    // Free hands: the hands are not pinned to surfaces and do not move the body (used for menus, battles and puzzles you
    // touch with your hands). The body still falls to the floor and is kept out of walls; walk() moves it (thumbstick).
    void setFreeHands(bool f);
    bool freeHands() const { return free_; }
    void walk(const glm::vec3& delta, float dt) { moveBody(delta, dt); }
    // Flying: neither the hands, gravity nor walls have any say; the game moves the rig with shift().
    void setFlying(bool f);
    bool flying() const { return flying_; }
    // Throws the body (a grappling hook): hands let go of whatever they touch and gravity takes over.
    void launch(const glm::vec3& v) { vel_ = v; for (int h = 0; h < 2; ++h) { wasTouching_[h] = false; lastHand_[h] = curHand(h); } keepHandsAboveFloor(); }
    // Moves the whole rig (and whatever the hands are stuck to) by d: the ground itself moved (a vehicle).
    void shift(const glm::vec3& d) { rig_ += d; lastRig_ += d; lastHead_ += d; for (int h = 0; h < 2; ++h) lastHand_[h] += d; }
    glm::vec3 handFree(int h) const { return rig_ + handLocal_[h]; }  // where the real hand is, ignoring any pin

private:
    bool iterativeCast(const glm::vec3& start, float radius, const glm::vec3& move, float precision, glm::vec3& end, bool singleHand);
    bool collisionsCast(const glm::vec3& start, float radius, const glm::vec3& move, float precision, glm::vec3& finalPos, CastHit& hit);
    bool cast(const glm::vec3& origin, float radius, const glm::vec3& vec, float maxDist, CastHit& hit) const;
    glm::vec3 curHand(int h) const;
    void storeVelocities(float dt);
    void moveBody(glm::vec3 delta, float dt);
    void depenetrateBody();
    void keepHandsAboveFloor();   // a hand on the far side of a floor would be held there, and the player with it

    const CollisionWorld* world_;
    LocoParams p_;
    glm::vec3 rig_{0}, headLocal_{0}, handLocal_[2]{};
    glm::vec3 lastHand_[2]{}, lastHead_{0}, vel_{0};
    bool wasTouching_[2] = {false, false};
    bool free_ = false, flying_ = false;
    std::vector<glm::vec3> history_;
    int histIdx_ = 0;
    glm::vec3 avgVel_{0}, lastRig_{0};
};
