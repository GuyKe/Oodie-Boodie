#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "ape/types.h"
#include "decor/decor.h"

// The apes of this game are legless: a head, a fur-covered torso that hangs between two long arms, and fists. Everything is drawn
// procedurally from smooth shapes so that it can be taken apart (heads, arms, torso halves) for the gore.
struct ApeLook {
    int fur = DC_FUR_BROWN;    // body colour
    int face = DC_FLESH;       // bare skin of the face and fists
    int wrap = -1;             // a headband / wrap colour (-1 none)
    int eye = DC_WHITE;        // eye colour (glowing when `glowEyes`)
    bool glowEyes = false;
    bool helmet = false;       // mutated apes wear a battered helmet
    int helmetColor = DC_METAL_DK;
};

// Fur colours the player can choose in the hub.
constexpr int kFurCount = 8;
int furColor(int index);
const char* furName(int index);
ApeLook playerLook(int furIndex, int wrapIndex);
constexpr int kWrapCount = 6;
int wrapColor(int index);   // -1 for "none"
const char* wrapName(int index);

struct ApeFigure {
    glm::vec3 pos{0};          // centre of the chest
    float yaw = 0;             // 0 = facing +Z
    float pitch = 0;           // leans forward (radians)
    float scale = 1;
    glm::vec3 hand[2] = {{0, 0, 0}, {0, 0, 0}};   // world position of the fists (0 = left)
    bool useHands = false;     // false: the arms hang loose
    glm::vec3 lookAt{0};
    bool hasLook = false;
    ApeLook look;
    bool hasHead = true, hasArm[2] = {true, true}, hasLower = true;   // limbs still attached
    float mouth = 0;           // 0 closed .. 1 screaming
    float flash = 0;           // 0..1: a white-hot flash (stunned / hit)
};

// Draws the figure's solid parts. `eye` is only used for tiny details that face the viewer.
void drawApe(DecorBuilder& b, const ApeFigure& f, const glm::vec3& eye);
// World positions on a figure, for the AI and for effects.
glm::vec3 apeHeadPos(const ApeFigure& f);
glm::vec3 apeShoulder(const ApeFigure& f, int side);
glm::vec3 apeWaist(const ApeFigure& f);
// Places the fists of a walking ape: alternating strides planted on the floor (groundY). phase advances with distance travelled.
void apeGait(ApeFigure& f, float groundY, float speed, float& phase, float dt);
// Two-bone arm from `shoulder` to `hand`; returns the elbow (bends down and out).
glm::vec3 armElbow(const glm::vec3& shoulder, const glm::vec3& hand, float upper, float lower, const glm::vec3& pole);

// ---- the pieces a body falls into ----
enum GibKind { G_HEAD, G_ARM, G_TORSO_TOP, G_TORSO_LOW, G_CHUNK, G_BONE };
// Draws a gib around the origin in its own frame (the DecorBuilder's transform places it). size scales it.
void drawGib(DecorBuilder& b, int kind, const ApeLook& look, float size, float wet, int parts = 0, const glm::mat4& place = glm::mat4(1.0f));
enum { PART_HEAD = 1, PART_ARM_L = 2, PART_ARM_R = 4 };   // what a G_TORSO_TOP still has attached
