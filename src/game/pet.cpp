#include "game/pet.h"

#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

#include "audio/audio.h"
#include "game/gore.h"

using glm::vec3;
static const vec3 Y(0, 1, 0);

namespace {
CharDraw posed(const glm::mat4& m, const vec3& centre, int skin, float size) {
    CharDraw c;
    c.scale = size;   // or its shrunken normals are taken for torn skin
    c.model = MODEL_PLUSHIE;
    c.skin = skin;
    for (glm::mat4& j : c.joints) j = m;
    c.center = centre;
    c.radius = 0.45f;
    c.glow = 0;
    c.fuzz = 0.35f;
    return c;
}
}  // namespace

CharDraw plushieAt(const vec3& feet, float yaw, int skin, float size) {
    const glm::mat4 m = glm::scale(glm::rotate(glm::translate(glm::mat4(1), feet), yaw, Y), vec3(size));
    return posed(m, feet + Y * (size * 0.5f), skin, size);
}

CharDraw Pet::draw(int skin) const {
    // it turns and squashes about its middle
    glm::mat4 m = glm::translate(glm::mat4(1), pos) * glm::mat4_cast(held >= 0 ? rot_ : glm::angleAxis(yaw, Y));
    m = glm::scale(m, vec3(1 + squash * 0.5f, 1 - squash, 1 + squash * 0.5f) * kPetSize);
    return posed(glm::translate(m, vec3(0, -0.45f, 0)), pos, skin, kPetSize);
}

void Pet::place(const vec3& owner) {
    pos = vec3(owner.x + 0.55f, std::max(owner.y, kPetRadius + 0.05f), owner.z + 0.35f);
    vel = vec3(0);
    held = -1;
    lost_ = 0;
    wait_ = 0.3f;
}

bool Pet::grab(int hand, const HandIn& in) {
    if (held >= 0 || glm::length(in.pos - pos) > kPetRadius + 0.14f) return false;
    held = hand;
    rot_ = glm::angleAxis(yaw, Y);
    return true;
}

void Pet::update(float dt, const CollisionWorld& w, const vec3& owner, const HandIn hands[2], bool still, std::vector<GameEvent>& ev) {
    squash += (0 - squash) * std::min(1.0f, dt * 9);
    if (held >= 0) {
        const HandIn& h = hands[held];
        if (h.active && h.squeeze > 0.4f) {
            pos = h.pos + h.rot * vec3(0, 0, -0.08f);
            rot_ = h.rot * glm::angleAxis(3.14159f, Y);
            vel = h.vel;
            return;
        }
        held = -1;   // let go: it flies the way the hand was going
        vel = h.vel * 1.2f;
        yaw = std::atan2(owner.x - pos.x, owner.z - pos.z);
        wait_ = 0.9f;
        grounded_ = false;
    }
    bool rest = false;
    const float hit = ballStep(dt, w, pos, vel, kPetRadius, 0.45f, rest);
    if (hit > 0.6f || rest) {
        if (hit > 1.0f) { squash = std::min(0.35f, hit * 0.09f); ev.push_back({GameEvent::Sfx, SND_DROP, pos, 0.55f + hit * 0.04f, std::min(0.35f, hit * 0.08f)}); }
        grounded_ = true;
    }
    const vec3 to(owner.x - pos.x, 0, owner.z - pos.z);
    const float d = glm::length(to);
    // stuck behind something or fallen out of the world: it turns up beside you again
    lost_ = d > 4 || pos.y < -1 ? lost_ + dt : 0;
    if (d > 11 || lost_ > 3 || pos.y < -1) { place(owner); return; }
    if (still || !grounded_ || (wait_ -= dt) > 0) return;
    // the next hop: toward its owner when far, around them when near
    const float a = r_.range(0, 6.2831853f);
    const float out = r_.range(0.55f, 1.1f);
    const vec3 aim = d > 1.6f ? to * ((d - 0.7f) / d) : to + vec3(std::sin(a), 0, std::cos(a)) * out;
    const float up = r_.range(1.7f, 2.7f), air = 2 * up / 9.8f;
    vec3 go = aim / air;
    const float speed = glm::length(go), most = d > 3 ? 4.5f : 2.2f;
    if (speed > most) go *= most / speed;
    vel = go + Y * up;
    pos.y += 0.02f;
    squash = -0.2f;
    grounded_ = false;
    wait_ = d > 1.6f ? 0.05f : r_.range(0.25f, 0.9f);
    if (speed > 0.1f) yaw = std::atan2(go.x, go.z);
}
