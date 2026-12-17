#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <vector>

#include "render/vk_context.h"
#include "render/xr_headers.h"

enum Hand { HAND_LEFT = 0, HAND_RIGHT = 1 };

struct HandState {
    bool active = false;  // pose is currently tracked
    glm::vec3 pos{0};     // grip pose, stage space (metres, y up, floor = 0)
    glm::quat rot{1, 0, 0, 0};
    float trigger = 0, squeeze = 0;
    float primary = 0;    // A (right) / X (left)
    float secondary = 0;  // B (right) / Y (left)
    glm::vec2 stick{0};   // thumbstick, -1..1 (x right, y forward)
};

struct EyeView {
    glm::mat4 view{1}, proj{1};
};

struct XrFrame {
    bool shouldRender = false;
    XrTime displayTime = 0;
    XrDuration displayPeriod = 0;
    EyeView eyes[2];
    glm::vec3 head{0};
    HandState hands[2];
};

struct PlatformInfo {
    void* javaVM = nullptr;    // Android only
    void* activity = nullptr;  // Android only (jobject)
    const char* dataPath = nullptr;  // writable app folder (Android internal data path); null = current directory
};

// Everything OpenXR: instance, session, spaces, stereo swapchain, controller input.
class XrRuntime {
public:
    bool init(const PlatformInfo& platform, VkContext* vk);
    void shutdown();

    void pollEvents();
    bool sessionRunning() const { return running_; }
    bool exitRequested() const { return exit_; }

    // Frame loop: beginFrame() blocks in xrWaitFrame (this paces the app to the display).
    bool beginFrame(XrFrame& out);
    bool acquireImage(uint32_t& index);
    void releaseImage();
    void endFrame(const XrFrame& f, bool submittedImage);

    void vibrate(Hand h, float amplitude, float seconds);

    VkFormat colorFormat() const { return colorFormat_; }
    VkExtent2D extent() const { return extent_; }
    const std::vector<VkImage>& images() const { return images_; }

private:
    bool createSession();
    bool createSpaces();
    bool createActions();
    bool createSwapchain();
    void requestRefreshRate();

    VkContext* vk_ = nullptr;
    XrInstance instance_ = XR_NULL_HANDLE;
    XrSystemId system_ = XR_NULL_SYSTEM_ID;
    XrSession session_ = XR_NULL_HANDLE;
    XrSpace appSpace_ = XR_NULL_HANDLE;
    XrSwapchain swapchain_ = XR_NULL_HANDLE;
    XrSessionState state_ = XR_SESSION_STATE_UNKNOWN;
    bool running_ = false, exit_ = false;

    VkFormat colorFormat_ = VK_FORMAT_UNDEFINED;
    VkExtent2D extent_{};
    std::vector<VkImage> images_;

    XrActionSet actionSet_ = XR_NULL_HANDLE;
    XrAction poseAction_ = XR_NULL_HANDLE, triggerAction_ = XR_NULL_HANDLE, squeezeAction_ = XR_NULL_HANDLE, primaryAction_ = XR_NULL_HANDLE,
             secondaryAction_ = XR_NULL_HANDLE, stickAction_ = XR_NULL_HANDLE, hapticAction_ = XR_NULL_HANDLE;
    XrPath handPaths_[2]{};
    XrSpace handSpaces_[2]{};

    XrView views_[2]{};
    bool hasRefreshExt_ = false;
    PFN_xrRequestDisplayRefreshRateFB pfnRequestRefresh_ = nullptr;
    PFN_xrEnumerateDisplayRefreshRatesFB pfnEnumRefresh_ = nullptr;
};
