#include <stdio.h>
#include <vulkan/vulkan.h>

int main(void) {
    VkInstanceCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
    };
    
    VkInstance instance;

    VkResult result = vkCreateInstance(&info, NULL, &instance);

    if(result != VK_SUCCESS){
        printf("Failed: %d\n", result);
        return 1;
    }

    printf("Instance created\n");

    uint32_t count = 0;
    vkEnumeratePhysicalDevices(instance, &count, NULL);
    printf("Found %u device(s)\n", count);

    if(count == 0) {
        printf("No devices\n");
        vkDestroyInstance(instance, NULL);
        return 1;
    }

    VkPhysicalDevice devices[8];
    if(count > 8) count = 8;
    vkEnumeratePhysicalDevices(instance, &count, devices);

    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(devices[0], &props);

    printf("Name: %s\n", props.deviceName);
    printf("Type: %d\n", props.deviceType);


    

    vkDestroyInstance(instance, NULL);
    return 0;
}
