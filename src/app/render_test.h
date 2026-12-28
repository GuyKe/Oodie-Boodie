#pragma once
#include "game/map.h"
#include "render/renderer.h"
#include "render/vk_context.h"

// Off-screen pictures of the game (no headset): used to look at the maps and by the render checks.
struct ShotStage {
    VkContext vk;
    Renderer r;
    VkExtent2D ext;
    VkImage image = VK_NULL_HANDLE;
    VkDeviceMemory mem = VK_NULL_HANDLE;
    ShotStage(int w, int h);
    ~ShotStage();
    bool init();
    void camera(SceneFrame& s, const glm::vec3& eye, const glm::vec3& at, float halfFov);
    bool shoot(const SceneFrame& s, const char* path);
};
void buildMap(Map& m, int zone);            // 0 facility, 1 lobby, 2-4 arenas
int runBake(int argc, char** argv);
int runRenderMap(int argc, char** argv);
int runRenderScene(int argc, char** argv);
