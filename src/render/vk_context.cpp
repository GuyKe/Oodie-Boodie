#include "vk_context.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "common/log.h"

namespace {
constexpr uint32_t kWantedApi = VK_API_VERSION_1_1;  // multiview is core in 1.1

bool wantValidation() {
    const char* v = std::getenv("OODIE_VALIDATION");
    return v && v[0] == '1';
}

bool layerAvailable(const char* name) {
    uint32_t n = 0;
    vkEnumerateInstanceLayerProperties(&n, nullptr);
    std::vector<VkLayerProperties> props(n);
    vkEnumerateInstanceLayerProperties(&n, props.data());
    for (auto& p : props)
        if (std::strcmp(p.layerName, name) == 0) return true;
    return false;
}
}  // namespace

bool VkContext::supportsMultiview(VkPhysicalDevice pd) {
    VkPhysicalDeviceMultiviewFeatures mv{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTIVIEW_FEATURES};
    VkPhysicalDeviceFeatures2 f2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &mv};
    vkGetPhysicalDeviceFeatures2(pd, &f2);
    return mv.multiview == VK_TRUE;
}

bool VkContext::pickQueueAndFinish(bool createDeviceHere) {
    uint32_t n = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &n, nullptr);
    std::vector<VkQueueFamilyProperties> fams(n);
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &n, fams.data());
    bool found = false;
    for (uint32_t i = 0; i < n; ++i) {
        if (fams[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
            queueFamily = i;
            found = true;
            break;
        }
    }
    if (!found) {
        LOGE("No graphics queue family");
        return false;
    }
    vkGetPhysicalDeviceMemoryProperties(physical, &memProps);

    if (!supportsMultiview(physical)) {
        LOGE("GPU does not support Vulkan multiview");
        return false;
    }
    (void)createDeviceHere;
    return true;
}

bool VkContext::createWithOpenXR(XrInstance xr, XrSystemId system) {
    PFN_xrGetVulkanGraphicsRequirements2KHR getReq = nullptr;
    PFN_xrCreateVulkanInstanceKHR createInst = nullptr;
    PFN_xrGetVulkanGraphicsDevice2KHR getDevice = nullptr;
    PFN_xrCreateVulkanDeviceKHR createDev = nullptr;
    xrGetInstanceProcAddr(xr, "xrGetVulkanGraphicsRequirements2KHR", (PFN_xrVoidFunction*)&getReq);
    xrGetInstanceProcAddr(xr, "xrCreateVulkanInstanceKHR", (PFN_xrVoidFunction*)&createInst);
    xrGetInstanceProcAddr(xr, "xrGetVulkanGraphicsDevice2KHR", (PFN_xrVoidFunction*)&getDevice);
    xrGetInstanceProcAddr(xr, "xrCreateVulkanDeviceKHR", (PFN_xrVoidFunction*)&createDev);
    if (!getReq || !createInst || !getDevice || !createDev) {
        LOGE("XR_KHR_vulkan_enable2 entry points missing");
        return false;
    }

    XrGraphicsRequirementsVulkan2KHR req{XR_TYPE_GRAPHICS_REQUIREMENTS_VULKAN2_KHR};
    if (XR_FAILED(getReq(xr, system, &req))) {
        LOGE("xrGetVulkanGraphicsRequirements2KHR failed");
        return false;
    }
    uint32_t apiVersion = std::max<uint32_t>(kWantedApi, VK_MAKE_API_VERSION(0, XR_VERSION_MAJOR(req.minApiVersionSupported),
                                                                              XR_VERSION_MINOR(req.minApiVersionSupported), 0));
    if (apiVersion > VK_MAKE_API_VERSION(0, XR_VERSION_MAJOR(req.maxApiVersionSupported),
                                         XR_VERSION_MINOR(req.maxApiVersionSupported), 0xFFF)) {
        LOGE("Runtime Vulkan version range does not include 1.1+");
        return false;
    }

    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "Oodie-Boodie";
    app.applicationVersion = 1;
    app.pEngineName = "none";
    app.apiVersion = apiVersion;

    std::vector<const char*> layers;
    if (wantValidation() && layerAvailable("VK_LAYER_KHRONOS_validation")) {
        layers.push_back("VK_LAYER_KHRONOS_validation");
        LOGI("Vulkan validation layer enabled");
    }

    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ici.pApplicationInfo = &app;
    ici.enabledLayerCount = (uint32_t)layers.size();
    ici.ppEnabledLayerNames = layers.data();

    XrVulkanInstanceCreateInfoKHR xici{XR_TYPE_VULKAN_INSTANCE_CREATE_INFO_KHR};
    xici.systemId = system;
    xici.pfnGetInstanceProcAddr = &vkGetInstanceProcAddr;
    xici.vulkanCreateInfo = &ici;
    VkResult vkr = VK_SUCCESS;
    if (XR_FAILED(createInst(xr, &xici, &instance, &vkr)) || vkr != VK_SUCCESS) {
        LOGE("xrCreateVulkanInstanceKHR failed (VkResult %d)", (int)vkr);
        return false;
    }

    XrVulkanGraphicsDeviceGetInfoKHR gdi{XR_TYPE_VULKAN_GRAPHICS_DEVICE_GET_INFO_KHR};
    gdi.systemId = system;
    gdi.vulkanInstance = instance;
    if (XR_FAILED(getDevice(xr, &gdi, &physical))) {
        LOGE("xrGetVulkanGraphicsDevice2KHR failed");
        return false;
    }
    if (!pickQueueAndFinish(true)) return false;

    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(physical, &props);
    LOGI("Vulkan device: %s (API %u.%u)", props.deviceName, VK_VERSION_MAJOR(props.apiVersion),
         VK_VERSION_MINOR(props.apiVersion));

    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    qci.queueFamilyIndex = queueFamily;
    qci.queueCount = 1;
    qci.pQueuePriorities = &prio;

    VkPhysicalDeviceMultiviewFeatures mv{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTIVIEW_FEATURES};
    mv.multiview = VK_TRUE;
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &mv};
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &qci;

    XrVulkanDeviceCreateInfoKHR xdci{XR_TYPE_VULKAN_DEVICE_CREATE_INFO_KHR};
    xdci.systemId = system;
    xdci.pfnGetInstanceProcAddr = &vkGetInstanceProcAddr;
    xdci.vulkanPhysicalDevice = physical;
    xdci.vulkanCreateInfo = &dci;
    if (XR_FAILED(createDev(xr, &xdci, &device, &vkr)) || vkr != VK_SUCCESS) {
        LOGE("xrCreateVulkanDeviceKHR failed (VkResult %d)", (int)vkr);
        return false;
    }
    vkGetDeviceQueue(device, queueFamily, 0, &queue);
    return true;
}

bool VkContext::createStandalone() {
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "Oodie-Boodie";
    app.apiVersion = kWantedApi;
    std::vector<const char*> layers;
    if (wantValidation() && layerAvailable("VK_LAYER_KHRONOS_validation")) {
        layers.push_back("VK_LAYER_KHRONOS_validation");
        LOGI("Vulkan validation layer enabled");
    }
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ici.pApplicationInfo = &app;
    ici.enabledLayerCount = (uint32_t)layers.size();
    ici.ppEnabledLayerNames = layers.data();
    if (vkCreateInstance(&ici, nullptr, &instance) != VK_SUCCESS) {
        LOGE("vkCreateInstance failed");
        return false;
    }
    uint32_t n = 0;
    vkEnumeratePhysicalDevices(instance, &n, nullptr);
    if (n == 0) {
        LOGE("No Vulkan devices");
        return false;
    }
    std::vector<VkPhysicalDevice> pds(n);
    vkEnumeratePhysicalDevices(instance, &n, pds.data());
    physical = pds[0];
    if (!pickQueueAndFinish(true)) return false;

    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(physical, &props);
    LOGI("Vulkan device (standalone): %s", props.deviceName);

    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    qci.queueFamilyIndex = queueFamily;
    qci.queueCount = 1;
    qci.pQueuePriorities = &prio;
    VkPhysicalDeviceMultiviewFeatures mv{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTIVIEW_FEATURES};
    mv.multiview = VK_TRUE;
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &mv};
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &qci;
    if (vkCreateDevice(physical, &dci, nullptr, &device) != VK_SUCCESS) {
        LOGE("vkCreateDevice failed");
        return false;
    }
    vkGetDeviceQueue(device, queueFamily, 0, &queue);
    return true;
}

void VkContext::destroy() {
    if (device) {
        vkDeviceWaitIdle(device);
        vkDestroyDevice(device, nullptr);
        device = VK_NULL_HANDLE;
    }
    if (instance) {
        vkDestroyInstance(instance, nullptr);
        instance = VK_NULL_HANDLE;
    }
}

uint32_t VkContext::findMemoryType(uint32_t typeBits, VkMemoryPropertyFlags flags) const {
    for (uint32_t i = 0; i < memProps.memoryTypeCount; ++i)
        if ((typeBits & (1u << i)) && (memProps.memoryTypes[i].propertyFlags & flags) == flags) return i;
    return UINT32_MAX;
}

bool VkContext::createHostBuffer(VkDeviceSize size, VkBufferUsageFlags usage, Buffer& out) const {
    VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bi.size = size;
    bi.usage = usage;
    bi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (vkCreateBuffer(device, &bi, nullptr, &out.buffer) != VK_SUCCESS) return false;
    VkMemoryRequirements mr;
    vkGetBufferMemoryRequirements(device, out.buffer, &mr);
    uint32_t type = findMemoryType(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    if (type == UINT32_MAX) return false;
    VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    mai.allocationSize = mr.size;
    mai.memoryTypeIndex = type;
    if (vkAllocateMemory(device, &mai, nullptr, &out.memory) != VK_SUCCESS) return false;
    vkBindBufferMemory(device, out.buffer, out.memory, 0);
    if (vkMapMemory(device, out.memory, 0, VK_WHOLE_SIZE, 0, &out.mapped) != VK_SUCCESS) return false;
    out.size = size;
    return true;
}

void VkContext::destroyBuffer(Buffer& b) const {
    if (b.mapped) vkUnmapMemory(device, b.memory);
    if (b.buffer) vkDestroyBuffer(device, b.buffer, nullptr);
    if (b.memory) vkFreeMemory(device, b.memory, nullptr);
    b = {};
}
