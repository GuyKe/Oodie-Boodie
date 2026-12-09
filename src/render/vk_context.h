#pragma once
#include <vulkan/vulkan.h>

#include <cstdint>

#include "xr_headers.h"

// Owns the Vulkan instance/device. In XR mode they are created *through* OpenXR so the
// runtime can add the extensions it needs and pick the physical device the headset is on.
struct VkContext {
    struct Buffer {
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        void* mapped = nullptr;
        VkDeviceSize size = 0;
    };

    VkInstance instance = VK_NULL_HANDLE;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    uint32_t queueFamily = 0;
    VkPhysicalDeviceMemoryProperties memProps{};
    bool ownsInstance = true;

    bool createWithOpenXR(XrInstance xr, XrSystemId system);
    bool createStandalone();  // no headset: used by --render-test
    void destroy();

    uint32_t findMemoryType(uint32_t typeBits, VkMemoryPropertyFlags flags) const;
    bool createHostBuffer(VkDeviceSize size, VkBufferUsageFlags usage, Buffer& out) const;
    void destroyBuffer(Buffer& b) const;

private:
    bool pickQueueAndFinish(bool createDeviceHere);
    static bool supportsMultiview(VkPhysicalDevice pd);
};
