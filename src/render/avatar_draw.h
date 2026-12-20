#pragma once
#include <array>
#include <glm/glm.hpp>

constexpr int kMaxJoints = 32;

// Everything the renderer needs to draw the posed character.
struct AvatarDraw {
    bool visible = false;
    bool drawHead = false;  // hidden in first person: the camera is inside the head
    glm::mat4 model{1.0f};
    glm::vec4 fur{1.0f};    // multiplies the fur material's colour (the player's fur colour)
    std::array<glm::mat4, kMaxJoints> joints;  // skin matrices (joint world * inverse bind), model space
    AvatarDraw() { joints.fill(glm::mat4(1.0f)); }
};
