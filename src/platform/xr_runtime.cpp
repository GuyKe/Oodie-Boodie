#include "xr_runtime.h"

#include <glm/gtc/matrix_transform.hpp>
#include <cstring>

#include "common/log.h"
#include "render/xr_math.h"

namespace {
bool ok(XrResult r, const char* what) {
    if (XR_SUCCEEDED(r)) return true;
    LOGE("OpenXR: %s failed (%d)", what, (int)r);
    return false;
}
#define XR_TRY(call) \
    if (!ok((call), #call)) return false

glm::vec3 toGlm(const XrVector3f& v) { return {v.x, v.y, v.z}; }
glm::quat toGlm(const XrQuaternionf& q) { return {q.w, q.x, q.y, q.z}; }
constexpr float kNear = 0.05f, kFar = 200.0f;
}  // namespace

bool XrRuntime::init(const PlatformInfo& platform, VkContext* vk) {
    vk_ = vk;

#ifdef __ANDROID__
    {
        PFN_xrInitializeLoaderKHR initLoader = nullptr;
        xrGetInstanceProcAddr(XR_NULL_HANDLE, "xrInitializeLoaderKHR", (PFN_xrVoidFunction*)&initLoader);
        if (!initLoader) {
            LOGE("xrInitializeLoaderKHR not found");
            return false;
        }
        XrLoaderInitInfoAndroidKHR li{XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR};
        li.applicationVM = platform.javaVM;
        li.applicationContext = platform.activity;
        XR_TRY(initLoader((XrLoaderInitInfoBaseHeaderKHR*)&li));
    }
#else
    (void)platform;
#endif

    // ---- extensions ----
    uint32_t extCount = 0;
    xrEnumerateInstanceExtensionProperties(nullptr, 0, &extCount, nullptr);
    std::vector<XrExtensionProperties> exts(extCount, {XR_TYPE_EXTENSION_PROPERTIES});
    xrEnumerateInstanceExtensionProperties(nullptr, extCount, &extCount, exts.data());
    auto has = [&](const char* n) {
        for (auto& e : exts)
            if (std::strcmp(e.extensionName, n) == 0) return true;
        return false;
    };
    if (!has(XR_KHR_VULKAN_ENABLE2_EXTENSION_NAME)) {
        LOGE("Runtime lacks %s", XR_KHR_VULKAN_ENABLE2_EXTENSION_NAME);
        return false;
    }
    std::vector<const char*> enabled = {XR_KHR_VULKAN_ENABLE2_EXTENSION_NAME};
#ifdef __ANDROID__
    enabled.push_back(XR_KHR_ANDROID_CREATE_INSTANCE_EXTENSION_NAME);
#endif
    hasRefreshExt_ = has(XR_FB_DISPLAY_REFRESH_RATE_EXTENSION_NAME);
    if (hasRefreshExt_) enabled.push_back(XR_FB_DISPLAY_REFRESH_RATE_EXTENSION_NAME);

    XrInstanceCreateInfo ci{XR_TYPE_INSTANCE_CREATE_INFO};
    std::strncpy(ci.applicationInfo.applicationName, "Oodie-Boodie", XR_MAX_APPLICATION_NAME_SIZE - 1);
    ci.applicationInfo.applicationVersion = 1;
    std::strncpy(ci.applicationInfo.engineName, "none", XR_MAX_ENGINE_NAME_SIZE - 1);
    ci.applicationInfo.apiVersion = XR_CURRENT_API_VERSION;
    ci.enabledExtensionCount = (uint32_t)enabled.size();
    ci.enabledExtensionNames = enabled.data();
#ifdef __ANDROID__
    XrInstanceCreateInfoAndroidKHR aci{XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR};
    aci.applicationVM = platform.javaVM;
    aci.applicationActivity = platform.activity;
    ci.next = &aci;
#endif
    XR_TRY(xrCreateInstance(&ci, &instance_));

    XrInstanceProperties ip{XR_TYPE_INSTANCE_PROPERTIES};
    xrGetInstanceProperties(instance_, &ip);
    LOGI("OpenXR runtime: %s %u.%u.%u", ip.runtimeName, XR_VERSION_MAJOR(ip.runtimeVersion), XR_VERSION_MINOR(ip.runtimeVersion),
         XR_VERSION_PATCH(ip.runtimeVersion));

    XrSystemGetInfo sgi{XR_TYPE_SYSTEM_GET_INFO};
    sgi.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
    XR_TRY(xrGetSystem(instance_, &sgi, &system_));

    if (hasRefreshExt_) {
        xrGetInstanceProcAddr(instance_, "xrRequestDisplayRefreshRateFB", (PFN_xrVoidFunction*)&pfnRequestRefresh_);
        xrGetInstanceProcAddr(instance_, "xrEnumerateDisplayRefreshRatesFB", (PFN_xrVoidFunction*)&pfnEnumRefresh_);
    }

    if (!vk_->createWithOpenXR(instance_, system_)) return false;
    return createSession() && createSpaces() && createActions() && createSwapchain();
}

bool XrRuntime::createSession() {
    XrGraphicsBindingVulkan2KHR gb{XR_TYPE_GRAPHICS_BINDING_VULKAN2_KHR};
    gb.instance = vk_->instance;
    gb.physicalDevice = vk_->physical;
    gb.device = vk_->device;
    gb.queueFamilyIndex = vk_->queueFamily;
    gb.queueIndex = 0;
    XrSessionCreateInfo sci{XR_TYPE_SESSION_CREATE_INFO};
    sci.next = &gb;
    sci.systemId = system_;
    XR_TRY(xrCreateSession(instance_, &sci, &session_));
    return true;
}

bool XrRuntime::createSpaces() {
    // STAGE puts y=0 on the floor; fall back to LOCAL if the runtime has no stage.
    XrReferenceSpaceCreateInfo rsi{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
    rsi.poseInReferenceSpace = {{0, 0, 0, 1}, {0, 0, 0}};
    rsi.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_STAGE;
    if (XR_FAILED(xrCreateReferenceSpace(session_, &rsi, &appSpace_))) {
        LOGW("STAGE space unavailable, using LOCAL (floor offset will be wrong)");
        rsi.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
        XR_TRY(xrCreateReferenceSpace(session_, &rsi, &appSpace_));
    }
    return true;
}

bool XrRuntime::createActions() {
    xrStringToPath(instance_, "/user/hand/left", &handPaths_[HAND_LEFT]);
    xrStringToPath(instance_, "/user/hand/right", &handPaths_[HAND_RIGHT]);

    XrActionSetCreateInfo asi{XR_TYPE_ACTION_SET_CREATE_INFO};
    std::strcpy(asi.actionSetName, "gameplay");
    std::strcpy(asi.localizedActionSetName, "Gameplay");
    XR_TRY(xrCreateActionSet(instance_, &asi, &actionSet_));

    auto make = [&](XrActionType type, const char* name, const char* loc, XrAction& out) {
        XrActionCreateInfo ai{XR_TYPE_ACTION_CREATE_INFO};
        ai.actionType = type;
        std::strcpy(ai.actionName, name);
        std::strcpy(ai.localizedActionName, loc);
        ai.countSubactionPaths = 2;
        ai.subactionPaths = handPaths_;
        return ok(xrCreateAction(actionSet_, &ai, &out), name);
    };
    if (!make(XR_ACTION_TYPE_POSE_INPUT, "hand_pose", "Hand pose", poseAction_) ||
        !make(XR_ACTION_TYPE_FLOAT_INPUT, "trigger", "Trigger", triggerAction_) ||
        !make(XR_ACTION_TYPE_FLOAT_INPUT, "squeeze", "Squeeze", squeezeAction_) ||
        !make(XR_ACTION_TYPE_FLOAT_INPUT, "primary", "Primary button (A / X)", primaryAction_) ||
        !make(XR_ACTION_TYPE_FLOAT_INPUT, "secondary", "Secondary button (B / Y)", secondaryAction_) ||
        !make(XR_ACTION_TYPE_VECTOR2F_INPUT, "thumbstick", "Thumbstick", stickAction_) ||
        !make(XR_ACTION_TYPE_VIBRATION_OUTPUT, "haptic", "Haptic", hapticAction_))
        return false;

    auto path = [&](const char* s) {
        XrPath p;
        xrStringToPath(instance_, s, &p);
        return p;
    };
    auto suggest = [&](const char* profile, std::vector<XrActionSuggestedBinding> b) {
        XrInteractionProfileSuggestedBinding sb{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
        sb.interactionProfile = path(profile);
        sb.suggestedBindings = b.data();
        sb.countSuggestedBindings = (uint32_t)b.size();
        if (XR_FAILED(xrSuggestInteractionProfileBindings(instance_, &sb))) LOGW("Could not suggest bindings for %s", profile);
    };
    // Quest / Rift touch controllers
    suggest("/interaction_profiles/oculus/touch_controller",
            {{poseAction_, path("/user/hand/left/input/grip/pose")},
             {poseAction_, path("/user/hand/right/input/grip/pose")},
             {triggerAction_, path("/user/hand/left/input/trigger/value")},
             {triggerAction_, path("/user/hand/right/input/trigger/value")},
             {squeezeAction_, path("/user/hand/left/input/squeeze/value")},
             {squeezeAction_, path("/user/hand/right/input/squeeze/value")},
             {primaryAction_, path("/user/hand/left/input/x/click")},
             {primaryAction_, path("/user/hand/right/input/a/click")},
             {secondaryAction_, path("/user/hand/left/input/y/click")},
             {secondaryAction_, path("/user/hand/right/input/b/click")},
             {stickAction_, path("/user/hand/left/input/thumbstick")},
             {stickAction_, path("/user/hand/right/input/thumbstick")},
             {hapticAction_, path("/user/hand/left/output/haptic")},
             {hapticAction_, path("/user/hand/right/output/haptic")}});
    // Fallback for any runtime/controller (also what simulators usually expose)
    suggest("/interaction_profiles/khr/simple_controller",
            {{poseAction_, path("/user/hand/left/input/grip/pose")},
             {poseAction_, path("/user/hand/right/input/grip/pose")},
             {triggerAction_, path("/user/hand/left/input/select/click")},
             {triggerAction_, path("/user/hand/right/input/select/click")},
             {hapticAction_, path("/user/hand/left/output/haptic")},
             {hapticAction_, path("/user/hand/right/output/haptic")}});

    for (int h = 0; h < 2; ++h) {
        XrActionSpaceCreateInfo si{XR_TYPE_ACTION_SPACE_CREATE_INFO};
        si.action = poseAction_;
        si.subactionPath = handPaths_[h];
        si.poseInActionSpace = {{0, 0, 0, 1}, {0, 0, 0}};
        XR_TRY(xrCreateActionSpace(session_, &si, &handSpaces_[h]));
    }
    XrSessionActionSetsAttachInfo ai{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};
    ai.countActionSets = 1;
    ai.actionSets = &actionSet_;
    XR_TRY(xrAttachSessionActionSets(session_, &ai));
    return true;
}

bool XrRuntime::createSwapchain() {
    uint32_t n = 0;
    XR_TRY(xrEnumerateViewConfigurationViews(instance_, system_, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 0, &n, nullptr));
    if (n != 2) {
        LOGE("Expected 2 stereo views, runtime reports %u", n);
        return false;
    }
    XrViewConfigurationView vcv[2] = {{XR_TYPE_VIEW_CONFIGURATION_VIEW}, {XR_TYPE_VIEW_CONFIGURATION_VIEW}};
    XR_TRY(xrEnumerateViewConfigurationViews(instance_, system_, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 2, &n, vcv));
    if (vcv[0].recommendedImageRectWidth != vcv[1].recommendedImageRectWidth ||
        vcv[0].recommendedImageRectHeight != vcv[1].recommendedImageRectHeight) {
        LOGE("Per-eye resolutions differ; multiview needs equal sizes");
        return false;
    }
    extent_ = {vcv[0].recommendedImageRectWidth, vcv[0].recommendedImageRectHeight};

    uint32_t fc = 0;
    xrEnumerateSwapchainFormats(session_, 0, &fc, nullptr);
    std::vector<int64_t> formats(fc);
    xrEnumerateSwapchainFormats(session_, fc, &fc, formats.data());
    const int64_t preferred[] = {VK_FORMAT_R8G8B8A8_SRGB, VK_FORMAT_B8G8R8A8_SRGB};
    int64_t chosen = formats.empty() ? 0 : formats[0];
    for (int64_t p : preferred) {
        bool found = false;
        for (int64_t f : formats) found |= (f == p);
        if (found) {
            chosen = p;
            break;
        }
    }
    colorFormat_ = (VkFormat)chosen;

    XrSwapchainCreateInfo sc{XR_TYPE_SWAPCHAIN_CREATE_INFO};
    sc.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT;
    sc.format = chosen;
    sc.sampleCount = 1;
    sc.width = extent_.width;
    sc.height = extent_.height;
    sc.faceCount = 1;
    sc.arraySize = 2;  // one layer per eye -> multiview
    sc.mipCount = 1;
    XR_TRY(xrCreateSwapchain(session_, &sc, &swapchain_));

    uint32_t ic = 0;
    xrEnumerateSwapchainImages(swapchain_, 0, &ic, nullptr);
    std::vector<XrSwapchainImageVulkan2KHR> imgs(ic, {XR_TYPE_SWAPCHAIN_IMAGE_VULKAN2_KHR});
    XR_TRY(xrEnumerateSwapchainImages(swapchain_, ic, &ic, (XrSwapchainImageBaseHeader*)imgs.data()));
    for (auto& i : imgs) images_.push_back(i.image);
    LOGI("Swapchain: %ux%u per eye, %u images, VkFormat %d", extent_.width, extent_.height, ic, (int)colorFormat_);
    return true;
}

void XrRuntime::requestRefreshRate() {
    if (!pfnEnumRefresh_ || !pfnRequestRefresh_) return;
    uint32_t n = 0;
    pfnEnumRefresh_(session_, 0, &n, nullptr);
    std::vector<float> rates(n);
    pfnEnumRefresh_(session_, n, &n, rates.data());
    float best = 0;
    for (float r : rates) {
        LOGI("Display supports %.0f Hz", r);
        if (r > best && r <= 90.0f) best = r;  // N0 target: 90 Hz
    }
    if (best > 0 && XR_SUCCEEDED(pfnRequestRefresh_(session_, best))) LOGI("Requested %.0f Hz", best);
}

void XrRuntime::pollEvents() {
    XrEventDataBuffer ev{XR_TYPE_EVENT_DATA_BUFFER};
    while (xrPollEvent(instance_, &ev) == XR_SUCCESS) {
        if (ev.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
            auto* s = (XrEventDataSessionStateChanged*)&ev;
            state_ = s->state;
            LOGI("Session state -> %d", (int)state_);
            switch (state_) {
                case XR_SESSION_STATE_READY: {
                    XrSessionBeginInfo bi{XR_TYPE_SESSION_BEGIN_INFO};
                    bi.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
                    if (ok(xrBeginSession(session_, &bi), "xrBeginSession")) {
                        running_ = true;
                        requestRefreshRate();
                    }
                    break;
                }
                case XR_SESSION_STATE_STOPPING:
                    xrEndSession(session_);
                    running_ = false;
                    break;
                case XR_SESSION_STATE_EXITING:
                case XR_SESSION_STATE_LOSS_PENDING:
                    exit_ = true;
                    break;
                default:
                    break;
            }
        } else if (ev.type == XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING) {
            exit_ = true;
        }
        ev = {XR_TYPE_EVENT_DATA_BUFFER};
    }
}

bool XrRuntime::beginFrame(XrFrame& f) {
    XrFrameState fs{XR_TYPE_FRAME_STATE};
    if (!ok(xrWaitFrame(session_, nullptr, &fs), "xrWaitFrame")) return false;
    if (!ok(xrBeginFrame(session_, nullptr), "xrBeginFrame")) return false;
    f.displayTime = fs.predictedDisplayTime;
    f.displayPeriod = fs.predictedDisplayPeriod;
    f.shouldRender = fs.shouldRender == XR_TRUE;
    if (!f.shouldRender) return true;

    // ---- input ----
    XrActiveActionSet active{actionSet_, XR_NULL_PATH};
    XrActionsSyncInfo si{XR_TYPE_ACTIONS_SYNC_INFO};
    si.countActiveActionSets = 1;
    si.activeActionSets = &active;
    xrSyncActions(session_, &si);
    for (int h = 0; h < 2; ++h) {
        HandState& hs = f.hands[h];
        hs = HandState{};
        XrSpaceLocation loc{XR_TYPE_SPACE_LOCATION};
        const XrSpaceLocationFlags need = XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
        if (XR_SUCCEEDED(xrLocateSpace(handSpaces_[h], appSpace_, fs.predictedDisplayTime, &loc)) && (loc.locationFlags & need) == need) {
            hs.active = true;
            hs.pos = toGlm(loc.pose.position);
            hs.rot = toGlm(loc.pose.orientation);
        }
        auto readFloat = [&](XrAction a) {
            XrActionStateGetInfo gi{XR_TYPE_ACTION_STATE_GET_INFO};
            gi.action = a;
            gi.subactionPath = handPaths_[h];
            XrActionStateFloat st{XR_TYPE_ACTION_STATE_FLOAT};
            if (XR_SUCCEEDED(xrGetActionStateFloat(session_, &gi, &st)) && st.isActive) return st.currentState;
            return 0.0f;
        };
        hs.trigger = readFloat(triggerAction_);
        hs.squeeze = readFloat(squeezeAction_);
        hs.primary = readFloat(primaryAction_);
        hs.secondary = readFloat(secondaryAction_);
        {
            XrActionStateGetInfo gi{XR_TYPE_ACTION_STATE_GET_INFO};
            gi.action = stickAction_;
            gi.subactionPath = handPaths_[h];
            XrActionStateVector2f st{XR_TYPE_ACTION_STATE_VECTOR2F};
            if (XR_SUCCEEDED(xrGetActionStateVector2f(session_, &gi, &st)) && st.isActive) hs.stick = {st.currentState.x, st.currentState.y};
        }
    }

    // ---- views ----
    XrViewLocateInfo li{XR_TYPE_VIEW_LOCATE_INFO};
    li.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
    li.displayTime = fs.predictedDisplayTime;
    li.space = appSpace_;
    XrViewState vs{XR_TYPE_VIEW_STATE};
    views_[0] = views_[1] = {XR_TYPE_VIEW};
    uint32_t count = 0;
    const XrViewStateFlags need = XR_VIEW_STATE_POSITION_VALID_BIT | XR_VIEW_STATE_ORIENTATION_VALID_BIT;
    if (XR_FAILED(xrLocateViews(session_, &li, &vs, 2, &count, views_)) || (vs.viewStateFlags & need) != need || count != 2) {
        f.shouldRender = false;  // submit an empty frame
        return true;
    }
    for (int e = 0; e < 2; ++e) {
        const XrView& v = views_[e];
        f.eyes[e].view = viewFromPose(toGlm(v.pose.position), toGlm(v.pose.orientation));
        f.eyes[e].proj = projectionFromFov(v.fov.angleLeft, v.fov.angleRight, v.fov.angleUp, v.fov.angleDown, kNear, kFar);
    }
    f.head = 0.5f * (toGlm(views_[0].pose.position) + toGlm(views_[1].pose.position));
    return true;
}

bool XrRuntime::acquireImage(uint32_t& index) {
    XrSwapchainImageAcquireInfo ai{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
    if (!ok(xrAcquireSwapchainImage(swapchain_, &ai, &index), "xrAcquireSwapchainImage")) return false;
    XrSwapchainImageWaitInfo wi{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
    wi.timeout = XR_INFINITE_DURATION;
    return ok(xrWaitSwapchainImage(swapchain_, &wi), "xrWaitSwapchainImage");
}

void XrRuntime::releaseImage() {
    XrSwapchainImageReleaseInfo ri{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
    xrReleaseSwapchainImage(swapchain_, &ri);
}

void XrRuntime::endFrame(const XrFrame& f, bool submittedImage) {
    XrCompositionLayerProjectionView pv[2]{};
    XrCompositionLayerProjection layer{XR_TYPE_COMPOSITION_LAYER_PROJECTION};
    const XrCompositionLayerBaseHeader* layers[1] = {};
    uint32_t layerCount = 0;
    if (submittedImage) {
        for (int e = 0; e < 2; ++e) {
            pv[e].type = XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW;
            pv[e].pose = views_[e].pose;
            pv[e].fov = views_[e].fov;
            pv[e].subImage.swapchain = swapchain_;
            pv[e].subImage.imageRect = {{0, 0}, {(int32_t)extent_.width, (int32_t)extent_.height}};
            pv[e].subImage.imageArrayIndex = (uint32_t)e;
        }
        layer.space = appSpace_;
        layer.viewCount = 2;
        layer.views = pv;
        layers[0] = (const XrCompositionLayerBaseHeader*)&layer;
        layerCount = 1;
    }
    XrFrameEndInfo ei{XR_TYPE_FRAME_END_INFO};
    ei.displayTime = f.displayTime;
    ei.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
    ei.layerCount = layerCount;
    ei.layers = layers;
    ok(xrEndFrame(session_, &ei), "xrEndFrame");
}

void XrRuntime::vibrate(Hand h, float amplitude, float seconds) {
    XrHapticVibration vib{XR_TYPE_HAPTIC_VIBRATION};
    vib.amplitude = amplitude;
    vib.duration = (XrDuration)(seconds * 1e9);
    vib.frequency = XR_FREQUENCY_UNSPECIFIED;
    XrHapticActionInfo hi{XR_TYPE_HAPTIC_ACTION_INFO};
    hi.action = hapticAction_;
    hi.subactionPath = handPaths_[h];
    xrApplyHapticFeedback(session_, &hi, (XrHapticBaseHeader*)&vib);
}

void XrRuntime::shutdown() {
    if (!instance_) return;
    for (auto& s : handSpaces_)
        if (s) xrDestroySpace(s);
    if (appSpace_) xrDestroySpace(appSpace_);
    if (swapchain_) xrDestroySwapchain(swapchain_);
    if (actionSet_) xrDestroyActionSet(actionSet_);
    if (session_) xrDestroySession(session_);
    xrDestroyInstance(instance_);
    *this = XrRuntime();
}
