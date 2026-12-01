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

    vkDestroyInstance(instance, NULL);
    return 0;
}
