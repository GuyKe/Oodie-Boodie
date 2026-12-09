#pragma once
// Single place that pulls in OpenXR with the right platform/graphics macros.
// XR_USE_GRAPHICS_API_VULKAN (and XR_USE_PLATFORM_ANDROID on Quest) come from CMake.
#include <vulkan/vulkan.h>

#ifdef __ANDROID__
#include <jni.h>
#endif

#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
