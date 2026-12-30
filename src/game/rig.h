#pragma once
#include <functional>

#include "game/types.h"
#include "render/mesh.h"
#include "render/renderer.h"

// Poses the three characters (they share one skeleton layout: torso, head, two long arms, four fingers each; the Husk has a tail, the Plush a jaw).
// Models face +z at rest, 1 unit = 1 m, and yaw turns +z towards +x.
enum PartMask { PART_HEAD = 1, PART_ARM_L = 2, PART_ARM_R = 4, PART_LOWER = 8, PART_UPPER = 16, PART_ALL = 31 };   // LOWER = hips and below; UPPER = the rest of the torso

struct RigInput {
    glm::vec3 eye{0};             // where the eyes are
    glm::quat headRot{1, 0, 0, 0};   // turns +z to the look direction
    float yaw = 0;                // of the body
    float lean = 0;               // the torso tips forward (radians)
    glm::vec3 hand[2]{};          // wrists
    glm::mat3 handBasis[2]{glm::mat3(1), glm::mat3(1)};   // columns: x = thumb side, y = back of the hand, z = fingers
    float curl[2] = {0.15f, 0.15f};
    float jaw = 0;                // 0..1
    glm::vec3 tail{0};            // world offset the tail swings by
    float scale = 1;
};

struct RigPose {
    glm::mat4 world[kMaxJoints];     // bone frames in world space (translation * rotation * scale)
};

class Rig {
public:
    static const Rig& get(int model);
    void pose(const RigInput& in, RigPose& out) const;
    // skinning matrices. `keep` = parts that are drawn; everything else shrinks into the wound
    void skin(const RigPose& p, CharDraw& d, int keep = PART_ALL, const glm::mat4& move = glm::mat4(1)) const;
    // the first-person body: no head
    int bones() const { return (int)m_.bones.size(); }
    glm::vec3 point(const RigPose& p, int bone) const { return glm::vec3(p.world[bone][3]); }
    glm::vec3 wound(const RigPose& p, int part) const;     // where that part joins the body
    int hand(int h) const { return hand_[h]; }
    int head() const { return head_; }
    int chest() const { return chest_; }
    int hips() const { return hips_; }
    float eyeHeight() const { return eye_.y; }
    void droop(RigPose& p, const glm::vec3& down, float k) const;                  // a head nobody holds up any more
    void pull(RigPose& p, int part, const glm::vec3& d) const;                     // moves one part away from the body: the skin between them stretches
    glm::vec3 headTop(const RigPose& p) const;             // hats sit here (use world[head()] for the rotation)
    glm::vec3 tip(const RigPose& p, int h) const;           // where that arm touches: the hand, or the point of the needle
    float needle() const { return glm::length(tip_); }
    glm::mat4 badgeFrame(const RigPose& p) const;          // on the left of the chest, +z out
    glm::mat4 hatFrame(const RigPose& p) const;            // origin on the crown, +y up, +z forward
    // Clothes: the outline of the torso (or the head) in rings from bottom to top, measured on the model itself, in its rest pose.
    // Ring i, point j lies at angle j / segs of a turn from the front (+z) towards +x. Draw it in shellFrame().
    struct Shell { int rings = 0, segs = 0; std::vector<glm::vec3> mid; std::vector<float> r; };
    Shell shell(bool head, float y0, float y1, int rings, int segs) const;   // y measured from the bone: chest or head
    glm::mat4 shellFrame(const RigPose& p, bool head) const { return p.world[head ? head_ : chest_]; }

private:
    bool needle_ = false;
    glm::vec3 tip_{0};
    float front_ = 0;
    explicit Rig(int model);
    SkinModel m_;
    int model_ = 0;
    int hips_ = 0, spine_ = 1, chest_ = 2, neck_ = 3, head_ = 4, eyes_ = 5, jaw_ = -1, tail_[3] = {-1, -1, -1};
    int shoulder_[2]{}, upper_[2]{}, fore_[2]{}, hand_[2]{}, finger_[2][4][2]{};
    int part_[kMaxJoints]{};      // PartMask of every bone
    glm::vec3 eye_{0};
    float crown_ = 1;
    glm::mat3 handRest_[2]{};     // the hand's axes in the rest pose, same convention as RigInput::handBasis
};

// Walks a body around on its knuckles: hands plant, stay put, and swing to where they will be needed next.
struct Gait {
    glm::vec3 plant[2]{}, from[2]{}, to[2]{};
    float swing[2] = {-1, -1};    // 0..1 while the hand is in the air
    bool init = false;
    int last = 0;
    bool stepped = false;         // a hand came down during the last update
    glm::vec3 stepPos{0};
    glm::vec3 vel{0}, prev{0};
    float bob = 0, t = 0;

    // floorAt: height of the ground under a point
    void update(float dt, const glm::vec3& pos, float yaw, float scale, const std::function<float(const glm::vec3&)>& floorAt);
    // fills everything a walking body needs; look = direction of the eyes
    void apply(RigInput& in, const glm::vec3& pos, float yaw, const glm::vec3& look, float eyeH, float scale) const;
};

glm::quat lookRot(const glm::vec3& fwd, const glm::vec3& up = glm::vec3(0, 1, 0));   // turns +z to fwd
glm::mat3 basisFT(const glm::vec3& fingers, const glm::vec3& thumbSide, int hand);     // handBasis from two directions
glm::mat3 basisFromGrip(const glm::quat& controller, int hand);                       // an OpenXR grip pose
