#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <vector>

#include "render/avatar_draw.h"
#include "render/gltf_model.h"

// Poses the rigged gorilla from the player's head and hands.
//  - The body hangs under the head, facing the way the head faces.
//  - Each arm is a two-bone IK chain that always reaches the hand target. When the target is farther than the
//    arm's natural length the two bones stretch along their own length (the player's arms are longer than a
//    real gorilla's), by building each arm joint's matrix directly so the mesh never shears.
class GorillaAvatar {
public:
    struct Params {
        float scale = 0.6f;       // uniform model scale (the model is 1.9 m tall; the player's head rests ~0.35 m up)
        float backOffset = 0.08f; // shift the body behind the head so the chest sits just under the camera
        float maxStretch = 5.0f;  // arms can lengthen at most this much
    };
    struct PoseInfo {
        float stretch[2] = {1, 1};
        bool reached[2] = {true, true};
        glm::vec3 handWorld[2];   // where the posed hand joint actually is
        glm::vec3 elbowWorld[2];
    };

    GorillaAvatar() = default;
    bool init(const GltfSkinnedModel* model) { return init(model, Params()); }
    bool init(const GltfSkinnedModel* model, const Params& p);
    Params& params() { return p_; }

    // forward: direction the head faces (only its horizontal part is used). Hand 0 = left, 1 = right.
    // handRot (optional, 2 entries): controller grip orientations in world space. The hand turns with them and the
    // forearm takes half of the twist so the wrist does not wring the skin.
    void pose(const glm::vec3& headWorld, const glm::vec3& forward, const glm::vec3 handsWorld[2], AvatarDraw& out,
              PoseInfo* info = nullptr, const glm::quat* handRot = nullptr) const;

private:
    glm::mat4 restWorld(int node) const;

    const GltfSkinnedModel* m_ = nullptr;
    Params p_;
    int head_ = -1, upper_[2] = {-1, -1}, lower_[2] = {-1, -1}, hand_[2] = {-1, -1};
    std::vector<glm::mat4> rest_;  // rest-pose world matrix per node
};
