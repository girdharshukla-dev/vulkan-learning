#include <fcntl.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <vulkan/vulkan.h>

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
        .pQueuePriorities = &priority};

    VkDeviceCreateInfo device_info = {.sType =
                                          VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                                      .queueCreateInfoCount = 1,
                                      .pQueueCreateInfos = &queue_info};

    VkDevice device;
    result = vkCreateDevice(phy_device, &device_info, NULL, &device);
    if (result != VK_SUCCESS) {
        printf("vkCreateDevice failed: %d\n", result);
        vkDestroyInstance(instance, NULL);
        return 1;
    }
    printf("Device created\n");

    VkQueue queue;
    vkGetDeviceQueue(device, (uint32_t)compute_queue_family, 0, &queue);
    printf("Got queue\n");

    VkBufferCreateInfo buffer_info = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = 1024 * sizeof(float),
        .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE};

    VkBuffer buffer;
    result = vkCreateBuffer(device, &buffer_info, NULL, &buffer);
    if (result != VK_SUCCESS) {
        printf("vkCreateBuffer failed: %d\n", result);
        vkDestroyDevice(device, NULL);
        vkDestroyInstance(instance, NULL);
        return 1;
    }
    printf("Buffer created\n");

    VkMemoryRequirements reqs;
    vkGetBufferMemoryRequirements(device, buffer, &reqs);
    printf("Required size: %llu\n", (unsigned long long)reqs.size);
    printf("Alignment: %llu\n", (unsigned long long)reqs.alignment);
    printf("Memory type bits: 0x%x\n", reqs.memoryTypeBits);

    VkPhysicalDeviceMemoryProperties mem_props;
    vkGetPhysicalDeviceMemoryProperties(phy_device, &mem_props);
    printf("Memory types count: %u\n", mem_props.memoryTypeCount);

    VkMemoryPropertyFlags wanted = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                   VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;

    int mem_type = -1;
    for (uint32_t i = 0; i < mem_props.memoryTypeCount; i++) {
        int allowed = (reqs.memoryTypeBits & (1u << i)) != 0;
        int has_flags =
            (mem_props.memoryTypes[i].propertyFlags & wanted) == wanted;

        printf("Type %u: flags = %u, allowed = %d\n", i,
               mem_props.memoryTypes[i].propertyFlags, allowed);
        if (mem_type == -1 && allowed && has_flags) {
            mem_type = (int)i;
        }
    }

    if (mem_type == -1) {
        printf("no suitable memory found\n");
        vkDestroyBuffer(device, buffer, NULL);
        vkDestroyDevice(device, NULL);
        vkDestroyInstance(instance, NULL);
        return 1;
    }
    printf("Using memory type: %d\n", mem_type);

    // allocating the memory
    VkMemoryAllocateInfo allocate_info = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = reqs.size,
        .memoryTypeIndex = (uint32_t)mem_type,
    };

    VkDeviceMemory memory;
    result = vkAllocateMemory(device, &allocate_info, NULL, &memory);
    if (result != VK_SUCCESS) {
        printf("vkAllocateMemory failed, %d\n", result);
        vkDestroyBuffer(device, buffer, NULL);
        vkDestroyDevice(device, NULL);
        vkDestroyInstance(instance, NULL);
        return 1;
    }
    printf("Memory allocated\n");

    result = vkBindBufferMemory(device, buffer, memory, 0);
    if (result != VK_SUCCESS) {
        printf("vkBindBufferMemory failed, %d\n", result);
        vkDestroyBuffer(device, buffer, NULL);
        vkDestroyDevice(device, NULL);
        vkDestroyInstance(instance, NULL);
        return 1;
    }
    printf("Memory bound\n");

    void *ptr;
    result = vkMapMemory(device, memory, 0, VK_WHOLE_SIZE, 0, &ptr);
    if (result != VK_SUCCESS) {
        printf("vkMapMemory failed, %d\n", result);
        vkDestroyBuffer(device, buffer, NULL);
        vkFreeMemory(device, memory, NULL);
        vkDestroyDevice(device, NULL);
        vkDestroyInstance(instance, NULL);
        return 1;
    }
    printf("Memory mapped\n");

    float *data = (float *)ptr;
    for (int i = 0; i < 1024; i++) {
        data[i] = (float)i;
    }

    printf("Starting 5 values: ");
    for (int i = 0; i < 5; i++) {
        printf("%.1f  ", data[i]);
    }
    printf("\n");

    int fd = open("build/shader.spv", O_RDONLY);
    if (fd < 0) {
        printf("Could not open shader.spv\n");
        vkUnmapMemory(device, memory);
        vkDestroyBuffer(device, buffer, NULL);
        vkFreeMemory(device, memory, NULL);
        vkDestroyDevice(device, NULL);
        vkDestroyInstance(instance, NULL);
        return 1;
    }

    struct stat st;
    fstat(fd, &st);
    size_t file_size = (size_t)st.st_size;

    char *spirv = malloc(file_size);
    ssize_t n = read(fd, spirv, file_size);
    close(fd);

    if (n != (ssize_t)file_size) {
        printf("Failure in reading full spirv file\n");
        free(spirv);
        vkUnmapMemory(device, memory);
        vkDestroyBuffer(device, buffer, NULL);
        vkFreeMemory(device, memory, NULL);
        vkDestroyDevice(device, NULL);
        vkDestroyInstance(instance, NULL);
        return 1;
    }
    printf("Read shader: %zu bytes\n", file_size);

    VkShaderModuleCreateInfo shader_info = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = file_size,
        .pCode = (const uint32_t *)spirv,
    };

    VkShaderModule shader_module;
    result = vkCreateShaderModule(device, &shader_info, NULL, &shader_module);
    if (result != VK_SUCCESS) {
        printf("vkCreateShaderModule failed: %d\n", result);
        free(spirv);
        vkUnmapMemory(device, memory);
        vkDestroyBuffer(device, buffer, NULL);
        vkFreeMemory(device, memory, NULL);
        vkDestroyDevice(device, NULL);
        vkDestroyInstance(instance, NULL);
        return 1;
    }
    free(spirv);
    printf("Shader module created\n");

    VkDescriptorSetLayoutBinding binding = {
        .binding = 0,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
    };

    VkDescriptorSetLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 1,
        .pBindings = &binding,
    };

    VkDescriptorSetLayout set_layout;
    result =
        vkCreateDescriptorSetLayout(device, &layout_info, NULL, &set_layout);
    if (result != VK_SUCCESS) {
        printf("vkCreateDescriptorSetLayout failed\n");
        vkDestroyShaderModule(device, shader_module, NULL);
        vkUnmapMemory(device, memory);
        vkDestroyBuffer(device, buffer, NULL);
        vkFreeMemory(device, memory, NULL);
        vkDestroyDevice(device, NULL);
        vkDestroyInstance(instance, NULL);
        return 1;
    }
    printf("Descriptor layout set\n");

    VkDescriptorPoolSize pool_size = {
        .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        .descriptorCount = 1,
    };

    VkDescriptorPoolCreateInfo pool_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 1,
        .poolSizeCount = 1,
        .pPoolSizes = &pool_size,
    };

    VkDescriptorPool pool;
    result = vkCreateDescriptorPool(device, &pool_info, NULL, &pool);
    if (result != VK_SUCCESS) {
        printf("vkCreateDescriptorPool failed: %d\n", result);
        vkDestroyDescriptorSetLayout(device, set_layout, NULL);
        vkDestroyShaderModule(device, shader_module, NULL);
        vkUnmapMemory(device, memory);
        vkDestroyBuffer(device, buffer, NULL);
        vkFreeMemory(device, memory, NULL);
        vkDestroyDevice(device, NULL);
        vkDestroyInstance(instance, NULL);
        return 1;
    }
    printf("Descriptor pool created\n");

    VkDescriptorSetAllocateInfo set_alloc_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = pool,
        .descriptorSetCount = 1,
        .pSetLayouts = &set_layout,
    };

    VkDescriptorSet descriptor_set;
    result = vkAllocateDescriptorSets(device, &set_alloc_info, &descriptor_set);
    if (result != VK_SUCCESS) {
        printf("vkAllocateDescriptorSets failed: %d\n", result);
        vkDestroyDescriptorPool(device, pool, NULL);
        vkDestroyDescriptorSetLayout(device, set_layout, NULL);
        vkDestroyShaderModule(device, shader_module, NULL);
        vkUnmapMemory(device, memory);
        vkDestroyBuffer(device, buffer, NULL);
        vkFreeMemory(device, memory, NULL);
        vkDestroyDevice(device, NULL);
        vkDestroyInstance(instance, NULL);
        return 1;
    }
    printf("Descriptor set allocated\n");

    VkDescriptorBufferInfo buffer_desc = {
        .buffer = buffer,
        .offset = 0,
        .range = VK_WHOLE_SIZE,
    };

    VkWriteDescriptorSet write = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstSet = descriptor_set,
        .dstBinding = 0,
        .dstArrayElement = 0,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        .pBufferInfo = &buffer_desc,
    };

    vkUpdateDescriptorSets(device, 1, &write, 0, NULL);
    printf("Descriptor set updated\n");

    VkPipelineLayoutCreateInfo pl_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1,
        .pSetLayouts = &set_layout,
    };

    VkPipelineLayout pipeline_layout;
    result = vkCreatePipelineLayout(device, &pl_info, NULL, &pipeline_layout);
    if (result != VK_SUCCESS) {
        printf("vkCreatePipelineLayout failed, %d\n", result);
        vkDestroyDescriptorPool(device, pool, NULL);
        vkDestroyDescriptorSetLayout(device, set_layout, NULL);
        vkDestroyShaderModule(device, shader_module, NULL);
        vkUnmapMemory(device, memory);
        vkDestroyBuffer(device, buffer, NULL);
        vkFreeMemory(device, memory, NULL);
        vkDestroyDevice(device, NULL);
        vkDestroyInstance(instance, NULL);
        return 1;
    }
    printf("Pipeline layout created\n");

    VkComputePipelineCreateInfo create_pipe_info = {
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                  .stage = VK_SHADER_STAGE_COMPUTE_BIT,
                  .module = shader_module,
                  .pName = "main"},
        .layout = pipeline_layout,
    };

    VkPipeline pipeline;
    result = vkCreateComputePipelines(device, VK_NULL_HANDLE, 1,
                                      &create_pipe_info, NULL, &pipeline);
    if (result != VK_SUCCESS) {
        printf("vkCreateComputePipelines failed, %d\n", result);
        vkDestroyPipeline(device, pipeline, NULL);
        vkDestroyPipelineLayout(device, pipeline_layout, NULL);
        vkDestroyDescriptorPool(device, pool, NULL);
        vkDestroyDescriptorSetLayout(device, set_layout, NULL);
        vkDestroyShaderModule(device, shader_module, NULL);
        vkUnmapMemory(device, memory);
        vkDestroyBuffer(device, buffer, NULL);
        vkFreeMemory(device, memory, NULL);
        vkDestroyDevice(device, NULL);
        vkDestroyInstance(instance, NULL);
        return 1;
    }
    printf("Compute pipeline created\n");

    VkCommandPoolCreateInfo cmd_pool_info = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .queueFamilyIndex = (uint32_t)compute_queue_family};

    VkCommandPool cmd_pool;
    result = vkCreateCommandPool(device, &cmd_pool_info, NULL, &cmd_pool);
    if (result != VK_SUCCESS) {
        printf("vkCreateCommandPool failed, %d\n", result);
        vkDestroyPipeline(device, pipeline, NULL);
        vkDestroyPipelineLayout(device, pipeline_layout, NULL);
        vkDestroyDescriptorPool(device, pool, NULL);
        vkDestroyDescriptorSetLayout(device, set_layout, NULL);
        vkDestroyShaderModule(device, shader_module, NULL);
        vkUnmapMemory(device, memory);
        vkDestroyBuffer(device, buffer, NULL);
        vkFreeMemory(device, memory, NULL);
        vkDestroyDevice(device, NULL);
        vkDestroyInstance(instance, NULL);
        return 1;
    }
    printf("Command pool created\n");

    VkCommandBufferAllocateInfo cmd_alloc_info = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = cmd_pool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1,
    };

    VkCommandBuffer cmd;
    result = vkAllocateCommandBuffers(device, &cmd_alloc_info, &cmd);
    if (result != VK_SUCCESS) {
        printf("vkAllocateCommandBuffer failed: %d\n", result);
        vkDestroyCommandPool(device, cmd_pool, NULL);
        vkDestroyPipeline(device, pipeline, NULL);
        vkDestroyPipelineLayout(device, pipeline_layout, NULL);
        vkDestroyDescriptorPool(device, pool, NULL);
        vkDestroyDescriptorSetLayout(device, set_layout, NULL);
        vkDestroyShaderModule(device, shader_module, NULL);
        vkUnmapMemory(device, memory);
        vkDestroyBuffer(device, buffer, NULL);
        vkFreeMemory(device, memory, NULL);
        vkDestroyDevice(device, NULL);
        vkDestroyInstance(instance, NULL);
        return 1;
    }
    printf("Command buffer allocated\n");

    VkCommandBufferBeginInfo begin_info = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };
    vkBeginCommandBuffer(cmd, &begin_info);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE,
                            pipeline_layout, 0, 1, &descriptor_set, 0, NULL);
    vkCmdDispatch(cmd, 16, 1, 1);

    VkMemoryBarrier barrier = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_HOST_READ_BIT,
    };
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &barrier, 0, NULL, 0,
                         NULL);

    result = vkEndCommandBuffer(cmd);
    if (result != VK_SUCCESS) {
        printf("vkEndCommandBuffer failed, %d\n", result);
        vkDestroyCommandPool(device, cmd_pool, NULL);
        vkDestroyPipeline(device, pipeline, NULL);
        vkDestroyPipelineLayout(device, pipeline_layout, NULL);
        vkDestroyDescriptorPool(device, pool, NULL);
        vkDestroyDescriptorSetLayout(device, set_layout, NULL);
        vkDestroyShaderModule(device, shader_module, NULL);
        vkUnmapMemory(device, memory);
        vkDestroyBuffer(device, buffer, NULL);
        vkFreeMemory(device, memory, NULL);
        vkDestroyDevice(device, NULL);
        vkDestroyInstance(instance, NULL);
        return 1;
    }
    printf("Commands recorded\n");

    VkFenceCreateInfo fence_info = {
        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
    };

    VkFence fence;
    result = vkCreateFence(device, &fence_info, NULL, &fence);
    if (result != VK_SUCCESS) {
        printf("vkCreateFence failed, %d\n", result);
        vkDestroyCommandPool(device, cmd_pool, NULL);
        vkDestroyPipeline(device, pipeline, NULL);
        vkDestroyPipelineLayout(device, pipeline_layout, NULL);
        vkDestroyDescriptorPool(device, pool, NULL);
        vkDestroyDescriptorSetLayout(device, set_layout, NULL);
        vkDestroyShaderModule(device, shader_module, NULL);
        vkUnmapMemory(device, memory);
        vkDestroyBuffer(device, buffer, NULL);
        vkFreeMemory(device, memory, NULL);
        vkDestroyDevice(device, NULL);
        vkDestroyInstance(instance, NULL);
        return 1;
    }
    printf("Fence created\n");

    VkSubmitInfo submit_info = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .commandBufferCount = 1,
        .pCommandBuffers = &cmd,
    };

    result = vkQueueSubmit(queue, 1, &submit_info, fence);
    if (result != VK_SUCCESS) {
        printf("vkQueueSubmit failed: %d\n", result);
        vkDestroyFence(device, fence, NULL);
        vkDestroyCommandPool(device, cmd_pool, NULL);
        vkDestroyPipeline(device, pipeline, NULL);
        vkDestroyPipelineLayout(device, pipeline_layout, NULL);
        vkDestroyDescriptorPool(device, pool, NULL);
        vkDestroyDescriptorSetLayout(device, set_layout, NULL);
        vkDestroyShaderModule(device, shader_module, NULL);
        vkUnmapMemory(device, memory);
        vkDestroyBuffer(device, buffer, NULL);
        vkFreeMemory(device, memory, NULL);
        vkDestroyDevice(device, NULL);
        vkDestroyInstance(instance, NULL);
        return 1;
    }
    printf("Submitted\n");

    result = vkWaitForFences(device, 1, &fence, VK_TRUE, UINT64_MAX);
    if (result != VK_SUCCESS) {
        printf("vkWaitForFences failed: %d\n", result);
        vkDestroyFence(device, fence, NULL);
        vkDestroyCommandPool(device, cmd_pool, NULL);
        vkDestroyPipeline(device, pipeline, NULL);
        vkDestroyPipelineLayout(device, pipeline_layout, NULL);
        vkDestroyDescriptorPool(device, pool, NULL);
        vkDestroyDescriptorSetLayout(device, set_layout, NULL);
        vkDestroyShaderModule(device, shader_module, NULL);
        vkUnmapMemory(device, memory);
        vkDestroyBuffer(device, buffer, NULL);
        vkFreeMemory(device, memory, NULL);
        vkDestroyDevice(device, NULL);
        vkDestroyInstance(instance, NULL);
        return 1;
    }
    printf("GPU work finished\n");

    // verifying all values
    int errors = 0;
    for (int i = 0; i < 1024; i++) {
        if (data[i] != (float)i * 2.0f) {
            errors++;
        }
    }
    printf("Errors found: %d\n", errors);

    printf("Starting 5 values: ");
    for (int i = 0; i < 5; i++) {
        printf("%.1f  ", data[i]);
    }
    printf("\n");

    vkDestroyFence(device, fence, NULL);
    vkDestroyCommandPool(device, cmd_pool, NULL);
    vkDestroyPipeline(device, pipeline, NULL);
    vkDestroyPipelineLayout(device, pipeline_layout, NULL);
    vkDestroyDescriptorPool(device, pool, NULL);
    vkDestroyDescriptorSetLayout(device, set_layout, NULL);
    vkDestroyShaderModule(device, shader_module, NULL);
    vkUnmapMemory(device, memory);
    vkDestroyBuffer(device, buffer, NULL);
    vkFreeMemory(device, memory, NULL);
    vkDestroyDevice(device, NULL);
    vkDestroyInstance(instance, NULL);
    return 0;
}
