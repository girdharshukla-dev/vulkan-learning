#include <stdio.h>
#include <vulkan/vulkan.h>
#include <stdint.h>

int main(void) {
    VkInstanceCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
    };

    VkInstance instance;

    VkResult result = vkCreateInstance(&info, NULL, &instance);

    if (result != VK_SUCCESS) {
        printf("Failed: %d\n", result);
        return 1;
    }

    printf("Instance created\n");

    uint32_t count = 0;
    vkEnumeratePhysicalDevices(instance, &count, NULL);
    printf("Found %u device(s)\n", count);

    if (count == 0) {
        printf("No devices\n");
        vkDestroyInstance(instance, NULL);
        return 1;
    }

    VkPhysicalDevice devices[8];
    if (count > 8)
        count = 8;
    vkEnumeratePhysicalDevices(instance, &count, devices);

    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(devices[0], &props);

    printf("Name: %s\n", props.deviceName);
    printf("Type: %d\n", props.deviceType);

    VkPhysicalDevice phy_device = devices[0];
    uint32_t family_count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(phy_device, &family_count, NULL);
    printf("Found %u queue family(ies)\n", family_count);

    VkQueueFamilyProperties families[8];
    if (family_count > 8)
        family_count = 8;
    vkGetPhysicalDeviceQueueFamilyProperties(phy_device, &family_count,
                                             families);

    int compute_queue_family = -1;
    for (uint32_t i = 0; i < family_count; i++) {
        printf("Family %u: flags = %u, queue_count = %u\n", i,
               families[i].queueFlags, families[i].queueCount);

        if (compute_queue_family == -1 &&
            (families[i].queueFlags & VK_QUEUE_COMPUTE_BIT)) {
            compute_queue_family = (int)i;
        }
    }

    if (compute_queue_family == -1) {
        printf("No compute queue family found\n");
        vkDestroyInstance(instance, NULL);
        return 1;
    }

    printf("Using compute queue family %d\n", compute_queue_family);


    float priority = 1.0f;
    VkDeviceQueueCreateInfo queue_info = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = (uint32_t)compute_queue_family,
        .queueCount = 1,
        .pQueuePriorities = &priority
    };

    VkDeviceCreateInfo device_info = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &queue_info
    };

    VkDevice device;
    result = vkCreateDevice(phy_device, &device_info, NULL, &device);
    if(result != VK_SUCCESS) {
        printf("vkCreateDevice failed: %d\n", result);
        vkDestroyInstance(instance, NULL);
        return 1;
    }
    printf("Device created\n");

    VkQueue queue;
    vkGetDeviceQueue(device, (int32_t)compute_queue_family, 0, &queue);
    printf("Got queue\n");


    vkDestroyDevice(device, NULL);
    vkDestroyInstance(instance, NULL);
    return 0;
}
