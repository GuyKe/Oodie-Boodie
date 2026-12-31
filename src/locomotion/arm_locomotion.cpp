// C++ port of the hand-anchored "arm locomotion" algorithm from the supplied GorillaLocomotion
// reference package (Player.cs / Surface.cs): sphere-cast hand collision, hand-anchored body movement,
// velocity-history launch on release, unstick rule. Control flow and constants follow the reference;
// Unity's Rigidbody is replaced by moveBody() below.
#include "arm_locomotion.h"

#include <algorithm>
#include <cmath>

namespace {
using glm::vec3;
vec3 safeNormalize(const vec3& v) {
    float l = glm::length(v);
    return l > 1e-9f ? v / l : vec3(0);
}
vec3 projectOnPlane(const vec3& v, const vec3& n) { return v - glm::dot(v, n) * n; }
}  // namespace

// Unity-style SphereCast(origin, radius, direction(any length), maxDistance). radius 0 == Raycast.
bool ArmLocomotion::cast(const vec3& origin, float radius, const vec3& vec, float maxDist, CastHit& hit) const {
    float l = glm::length(vec);
    if (l < 1e-9f) return false;
    return world_->sphereCast(origin, radius, vec / l, maxDist, hit);
}

vec3 ArmLocomotion::curHand(int h) const {
    vec3 head = headWorld();
    vec3 p = rig_ + handLocal_[h];
    vec3 d = p - head;
    float len = glm::length(d);
    return len < p_.maxArmLength ? p : head + d / len * p_.maxArmLength;
}

void ArmLocomotion::reset(const vec3& headLocal, const vec3 handLocal[2], const vec3& origin) {
    headLocal_ = headLocal;
    handLocal_[0] = handLocal[0];
    handLocal_[1] = handLocal[1];
    // Rest the body sphere on the ground (origin.y) under the head.
    rig_ = origin + vec3(0, p_.restHeight - headLocal.y, 0);
    for (int h = 0; h < 2; ++h) {
        lastHand_[h] = curHand(h);
        wasTouching_[h] = false;
    }
    lastHead_ = headWorld();
    lastRig_ = rig_;
    keepHandsAboveFloor();
    vel_ = avgVel_ = vec3(0);
    history_.assign((size_t)std::max(1, p_.velocityHistorySize), vec3(0));
    histIdx_ = 0;
}

bool ArmLocomotion::collisionsCast(const vec3& start, float r, const vec3& move, float precision, vec3& finalPos, CastHit& hit) {
    CastHit inner;
    float len = glm::length(move);
    if (cast(start, r * precision, move, len + r * (1 - precision), hit)) {
        // we want to end up exactly one (full) radius off the surface we hit
        finalPos = hit.point + hit.normal * r;
        vec3 toFinal = finalPos - start;
        float tl = glm::length(toFinal);
        if (cast(start, r * precision * precision, toFinal, tl + r * (1 - precision * precision), inner)) {
            finalPos = start + safeNormalize(toFinal) * std::max(0.0f, hit.distance - r * (1.0f - precision * precision));
            hit = inner;
        } else if (cast(start, 0.0f, toFinal, tl + r * precision * precision * 0.999f, inner)) {
            finalPos = start;  // something odd happened with the sphere cast; do not clip through geometry
            hit = inner;
            return true;
        }
        return true;
    } else if (cast(start, 0.0f, move, len + r * precision * 0.999f, hit)) {  // anti-clipping ray
        finalPos = start;
        return true;
    }
    finalPos = vec3(0);
    return false;
}

bool ArmLocomotion::iterativeCast(const vec3& start, float r, const vec3& move, float precision, vec3& end, bool singleHand) {
    CastHit hit;
    if (collisionsCast(start, r * precision, move, precision, end, hit)) {
        // Slide a little along the surface so two-handed grabs do not stick 100%, and a braced hand slides a bit.
        vec3 first = end;
        float slipSurface = world_->surfaceSlip(hit.box);
        float slip = slipSurface >= 0.0f ? slipSurface : (!singleHand ? p_.defaultSlideFactor : 0.001f);
        vec3 slide = projectOnPlane(start + move - first, hit.normal) * slip;
        if (collisionsCast(end, r, slide, precision * precision, end, hit)) return true;
        if (collisionsCast(slide + first, r, start + move - (slide + first), precision * precision * precision, end, hit)) return true;
        end = first;  // the slide got us around a corner; back off and skip it
        return true;
    }
    // Sanity check with a smaller sphere: catches the "already touching, so the first cast missed" case.
    if (collisionsCast(start, r * precision * 0.66f, safeNormalize(move) * (glm::length(move) + r * precision * 0.34f), precision * 0.66f, end, hit)) {
        end = start;
        return true;
    }
    end = vec3(0);
    return false;
}

void ArmLocomotion::storeVelocities(float dt) {
    histIdx_ = (histIdx_ + 1) % (int)history_.size();
    vec3 oldest = history_[histIdx_];
    vec3 current = (rig_ - lastRig_) / dt;
    avgVel_ += (current - oldest) / (float)history_.size();
    history_[histIdx_] = current;
    lastRig_ = rig_;
}

void ArmLocomotion::update(float dt, const vec3& headLocal, const vec3 handLocal[2], bool movementEnabled) {
    headLocal_ = headLocal;
    handLocal_[0] = handLocal[0];
    handLocal_[1] = handLocal[1];
    if (flying_) {
        for (int h = 0; h < 2; ++h) { lastHand_[h] = handFree(h); wasTouching_[h] = false; }
        lastHead_ = headWorld();
        lastRig_ = rig_;
        return;
    }
    if (free_) {
        for (int h = 0; h < 2; ++h) {
            lastHand_[h] = handFree(h);
            wasTouching_[h] = false;
        }
        // Free mode (menus, the arena): the player stands at their real height on the floor under them. The body no longer sinks to
        // the arm-locomotion rest height, so the hands and the view line up with what the player really does.
        vel_ = vec3(0);
        {
            CastHit fh;
            // start from the head (always above the floor): a start near the floor plane can begin inside it and miss
            const vec3 from(rig_.x, std::max(rig_.y + 0.9f, rig_.y + headLocal_.y), rig_.z);
            if (world_->sphereCast(from, 0.08f, vec3(0, -1, 0), 14.0f, fh)) rig_.y += (fh.point.y - rig_.y) * std::min(1.0f, 15.0f * dt);
        }
        depenetrateBody();
        lastHead_ = headWorld();
        lastRig_ = rig_;
        return;
    }
    const float g2 = 2.0f * p_.gravity * dt * dt;  // small downward bias keeps a resting hand detecting the ground
    bool colliding[2] = {false, false};
    vec3 first[2] = {vec3(0), vec3(0)}, finalPos;

    // 1) hand collision against where each hand was last frame
    for (int h = 0; h < 2; ++h) {
        vec3 traveled = curHand(h) - lastHand_[h] + vec3(0, -g2, 0);
        if (iterativeCast(lastHand_[h], p_.minimumRaycastDistance, traveled, p_.defaultPrecision, finalPos, true)) {
            // a touching hand pins to the point it touched; the body moves by the opposite of the hand's real motion
            first[h] = wasTouching_[h] ? lastHand_[h] - curHand(h) : finalPos - curHand(h);
            vel_ = vec3(0);
            colliding[h] = true;
        }
    }

    // 2) average when both hands grab, otherwise add
    vec3 move;
    if ((colliding[0] || wasTouching_[0]) && (colliding[1] || wasTouching_[1])) move = (first[0] + first[1]) / 2.0f;
    else move = first[0] + first[1];

    // 3) the head must not be pushed through geometry
    vec3 head = headWorld();
    if (iterativeCast(lastHead_, p_.headRadius, head + move - lastHead_, p_.defaultPrecision, finalPos, false)) {
        move = finalPos - lastHead_;
        CastHit h;
        vec3 dir = head - lastHead_ + move;
        if (cast(lastHead_, 0.0f, dir, glm::length(dir) + p_.headRadius * p_.defaultPrecision * 0.999f, h)) move = lastHead_ - head;
    }
    if (move != vec3(0)) rig_ += move;
    lastHead_ = headWorld();

    // 4) final hand positions (against the moved rig)
    for (int h = 0; h < 2; ++h) {
        vec3 traveled = curHand(h) - lastHand_[h];
        bool both = (colliding[0] || wasTouching_[0]) && (colliding[1] || wasTouching_[1]);
        if (iterativeCast(lastHand_[h], p_.minimumRaycastDistance, traveled, p_.defaultPrecision, finalPos, !both)) {
            lastHand_[h] = finalPos;
            colliding[h] = true;
        } else {
            lastHand_[h] = curHand(h);
        }
    }

    storeVelocities(dt);

    // 5) launch: while a hand is on a surface, remember the body velocity so release flings you
    if ((colliding[0] || colliding[1]) && movementEnabled) {
        float speed = glm::length(avgVel_);
        if (speed > p_.velocityLimit) {
            if (speed * p_.jumpMultiplier > p_.maxJumpSpeed) vel_ = safeNormalize(avgVel_) * p_.maxJumpSpeed;
            else vel_ = p_.jumpMultiplier * avgVel_;
        }
    }

    // 6) unstick: a hand pinned far from the real hand with a clear line from the head lets go
    for (int h = 0; h < 2; ++h) {
        if (!colliding[h]) continue;
        vec3 cur = curHand(h), headPos = headWorld();
        CastHit hit;
        if (glm::length(cur - lastHand_[h]) > p_.unStickDistance &&
            !cast(headPos, p_.minimumRaycastDistance * p_.defaultPrecision, cur - headPos, glm::length(cur - headPos) - p_.minimumRaycastDistance, hit)) {
            lastHand_[h] = cur;
            colliding[h] = false;
        }
    }

    wasTouching_[0] = colliding[0];
    wasTouching_[1] = colliding[1];

    // 7) the rigidbody part: only free-flight moves the rig. While a hand is anchored the hand logic above
    //    owns the motion (the reference cancels any physics drift with the anchor correction every frame).
    if (!colliding[0] && !colliding[1]) {
        vel_.y -= p_.gravity * dt;
        moveBody(vel_ * dt, dt);
    }
    // A crouching player drags the head/body spheres into the ground. Sphere casts ignore anything they
    // already overlap, so push the rig back out (what a physics engine's depenetration would do).
    depenetrateBody();
    keepHandsAboveFloor();
}

void ArmLocomotion::setFlying(bool f) {
    if (f == flying_) return;
    flying_ = f;
    vel_ = avgVel_ = vec3(0);
    std::fill(history_.begin(), history_.end(), vec3(0));
    for (int h = 0; h < 2; ++h) { lastHand_[h] = handFree(h); wasTouching_[h] = false; }
    lastHead_ = headWorld();
    lastRig_ = rig_;
}

void ArmLocomotion::keepHandsAboveFloor() {
    for (int h = 0; h < 2; ++h) {
        const vec3 head = headWorld(), d = lastHand_[h] - head;
        const float len = glm::length(d);
        CastHit hit;
        if (len < 1e-4f || !world_->raycast(head, d / len, len, hit) || hit.normal.y < 0.7f) continue;
        lastHand_[h] = hit.point + hit.normal * p_.minimumRaycastDistance;
        wasTouching_[h] = false;
    }
}

void ArmLocomotion::setFreeHands(bool f) {
    if (f == free_) return;
    free_ = f;
    for (int h = 0; h < 2; ++h) {
        lastHand_[h] = curHand(h);
        wasTouching_[h] = false;
    }
    vel_ = avgVel_ = vec3(0);
    history_.assign(history_.size(), vec3(0));
    lastRig_ = rig_;
}

void ArmLocomotion::depenetrateBody() {
    for (int iter = 0; iter < 4; ++iter) {
        vec3 headPos = headWorld(), push(0);
        bool any = false;
        vec3 p;
        if (world_->depenetrate(headPos, p_.headRadius, p)) { push = p; any = true; }
        if (world_->depenetrate(headPos + vec3(0, -p_.bodyOffset(), 0), p_.bodyRadius, p) && glm::length(p) > glm::length(push)) { push = p; any = true; }
        if (!any) return;
        rig_ += push + safeNormalize(push) * 0.001f;
        float into = glm::dot(vel_, safeNormalize(push));
        if (into < 0) vel_ -= into * safeNormalize(push);
    }
}

// Sweep head + body spheres through the world, sliding along surfaces (replaces Unity's rigidbody).
void ArmLocomotion::moveBody(vec3 delta, float dt) {
    const float skin = 0.001f;
    for (int iter = 0; iter < 3; ++iter) {
        float dist = glm::length(delta);
        if (dist < 1e-7f) return;
        vec3 dir = delta / dist;
        vec3 headPos = headWorld();
        struct Probe { vec3 off; float r; } probes[2] = {{vec3(0), p_.headRadius}, {vec3(0, -p_.bodyOffset(), 0), p_.bodyRadius}};
        bool hit = false;
        CastHit best;
        for (auto& pr : probes) {
            CastHit h;
            if (world_->sphereCast(headPos + pr.off, pr.r, dir, dist + skin, h) && (!hit || h.distance < best.distance)) {
                best = h;
                hit = true;
            }
        }
        if (!hit) {
            rig_ += delta;
            return;
        }
        float travel = std::max(0.0f, best.distance - skin);
        rig_ += dir * travel;
        vec3 remaining = dir * (dist - travel);
        remaining -= glm::dot(remaining, best.normal) * best.normal;
        float into = glm::dot(vel_, best.normal);
        if (into < 0) vel_ -= into * best.normal;
        float damp = std::exp(-p_.bodyFrictionRate * dt);  // surface friction on the horizontal component
        vel_.x *= damp;
        vel_.z *= damp;
        delta = remaining;
    }
}
