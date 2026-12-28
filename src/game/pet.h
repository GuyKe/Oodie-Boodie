#pragma once
#include "game/husk.h"   // CharDraw, the sound events

// The monster plushie bought in the wardrobe: it hops after its owner, and can be picked up and thrown.
constexpr float kPetSize = 0.28f, kPetRadius = 0.11f;   // height and the ball it bounces as (m)
class Pet {
public:
    glm::vec3 pos{0}, vel{0};
    float yaw = 0, squash = 0;
    int held = -1;                                  // hand, or -1
    void place(const glm::vec3& owner);             // put down beside them
    // still: nothing to hop for (something has the owner)
    void update(float dt, const CollisionWorld& w, const glm::vec3& owner, const HandIn hands[2], bool still, std::vector<GameEvent>& ev);
    bool grab(int hand, const HandIn& in);          // a hand closed on it
    CharDraw draw(int skin) const;
    glm::vec3 middle() const { return pos; }
private:
    Rng r_{77};
    glm::quat rot_{1, 0, 0, 0};
    float wait_ = 0.5f, lost_ = 0;
    bool grounded_ = false;
};
CharDraw plushieAt(const glm::vec3& feet, float yaw, int skin, float size);   // standing still (the one on show)
