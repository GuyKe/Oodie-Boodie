#pragma once
#include <glm/glm.hpp>
#include <string>
#include <vector>

#include "decor/decor.h"
#include "locomotion/collision_world.h"
#include "profile.h"
#include "render/renderer.h"

// The spawn tunnel: update board, how-to-play board, a mirror, a computer for setting your name, a cosmetics
// area and a game-mode area. Static scenery goes into a DecorBuilder once; everything that changes with
// interaction (screen text, keys, glowing pads, name plates) lives in a small dynamic mesh.
class Hub {
public:
    // Walls are measured from the collision world so boards sit flush with the real cave surface.
    // The hub is laid out in its own frame (spawn at local (1.5, 0, 0), lobby running along local +z) and placed so
    // that the local spawn lands on `spawnFloor` with local +z pointing along yaw (radians about +y).
    void build(const CollisionWorld& world, const glm::vec3& spawnFloor, float yaw, DecorBuilder& out);

    void setProfile(const Profile& p) { profile_ = p; dirty_ = true; }
    const Profile& profile() const { return profile_; }

    // Poke interaction: call once per frame with the hands' world positions. Returns a bitmask of hands to buzz.
    int update(float dt, const glm::vec3 hands[2], const bool active[2]);
    // True (and fills `out`) if the dynamic mesh changed since the last call.
    bool takeDynamicMesh(DecorMesh& out);
    bool takeSaveRequest() { bool r = saveRequested_; saveRequested_ = false; return r; }

    // The equipped cosmetic, positioned on a head whose top is at `headTop`, facing yaw `yaw` (model faces +Z).
    void buildHats(const glm::vec3& headTop, float yaw, DecorMesh& out) const;
    const MirrorSetup& mirror() const { return mirror_; }

    // Testing hooks
    bool computerOn() const { return computerOn_; }
    int pokeAt(const glm::vec3& p);   // id of the target at p, or -1 (what a hand there would press)
    void press(int id);               // act as if a hand pressed target `id`
    int powerTarget() const { return kPower; }
    int keyTarget(char c) const;      // id of the key labelled c ('<' = delete, '\n' = OK), or -1
    int pedestalTarget(int cosmetic) const;
    int modeTarget(int mode) const;
    glm::vec3 targetCenter(int id) const;  // world space

    static void addCosmetic(DecorBuilder& b, int cosmetic, const glm::mat4& frame, float scale);

private:
    static constexpr int kPower = 0, kKeyBase = 100, kPedBase = 200, kModeBase = 300;
    struct Target {
        int id;
        glm::vec3 center, half;
        bool sphere = false;  // use half.x as a radius
    };
    bool inside(const Target& t, const glm::vec3& p) const;
    bool targetActive(const Target& t) const;
    void rebuildDynamic();

    Profile profile_;
    bool dirty_ = true, saveRequested_ = false;
    DecorMesh dyn_;

    // interaction state
    bool computerOn_ = false;
    std::string typed_;          // the name being typed (starts as the current name)
    bool typedInit_ = false;
    float savedFlash_ = 0, pressFlash_ = 0, caretClock_ = 0;
    bool caretOn_ = true;
    int pressedTarget_ = -1;
    int viewMode_ = MODE_FREEPLAY;
    int current_[2] = {-1, -1};
    float cooldown_[2] = {0, 0};

    // layout (set by build)
    float y0_ = 0, xe_ = 5, xw_ = -2.4f, zc_[3] = {0.1f, 4.1f, 8.1f};
    glm::vec3 spawn_{0};
    std::vector<Target> targets_;
    struct KeyDef { char ch; int special; };  // special: 0 letter/digit, 1 delete, 2 ok
    std::vector<KeyDef> keyDefs_;
    glm::vec3 screenCenter_{0}, mirrorPlate_{0}, modeBoard_{0}, pedestalBase_{0};
    MirrorSetup mirror_;  // world space
    glm::mat4 place_{1.0f}, placeInv_{1.0f};  // local -> world and back
};
