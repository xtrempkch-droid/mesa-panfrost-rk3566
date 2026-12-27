#include <vulkan/vulkan.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "v7_shaders_pc.h"

#define CK(x) do { VkResult _r = (x); if (_r != VK_SUCCESS) { fprintf(stderr, "FAIL %s -> %d (linha %d)\n", #x, (int)_r, __LINE__); return 1; } } while (0)

static PFN_vkCmdBeginRendering fn_begin_rendering;
static PFN_vkCmdEndRendering fn_end_rendering;
static PFN_vkCmdPipelineBarrier2 fn_barrier2;

typedef struct { VkImage img; VkDeviceMemory mem; VkImageView view; VkBuffer stg; VkDeviceMemory stg_mem; } Tex;

static uint32_t find_mem(VkPhysicalDevice pd, uint32_t bits, VkMemoryPropertyFlags props) {
    VkPhysicalDeviceMemoryProperties mp; vkGetPhysicalDeviceMemoryProperties(pd, &mp);
    for (uint32_t i = 0; i < mp.memoryTypeCount; i++)
        if ((bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & props) == props) return i;
    return UINT32_MAX;
}

static int make_tex(VkDevice dev, VkPhysicalDevice pd, Tex *t, const uint8_t rgba[4]) {
    memset(t, 0, sizeof(*t));
    VkImageCreateInfo ici = { .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = VK_FORMAT_R8G8B8A8_UNORM,
        .extent = { 1, 1, 1 }, .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED };
    CK(vkCreateImage(dev, &ici, NULL, &t->img));
    VkMemoryRequirements mr; vkGetImageMemoryRequirements(dev, t->img, &mr);
    uint32_t mt = find_mem(pd, mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mt == UINT32_MAX) mt = find_mem(pd, mr.memoryTypeBits, 0);
    VkMemoryAllocateInfo mai = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size, .memoryTypeIndex = mt };
    CK(vkAllocateMemory(dev, &mai, NULL, &t->mem)); CK(vkBindImageMemory(dev, t->img, t->mem, 0));
    VkImageViewCreateInfo ivci = { .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = t->img, .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = VK_FORMAT_R8G8B8A8_UNORM, .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 } };
    CK(vkCreateImageView(dev, &ivci, NULL, &t->view));
    VkBufferCreateInfo bci = { .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = 4, .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT };
    CK(vkCreateBuffer(dev, &bci, NULL, &t->stg));
    vkGetBufferMemoryRequirements(dev, t->stg, &mr);
    mt = find_mem(pd, mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    if (mt == UINT32_MAX) { printf("sem host coherent\n"); return 1; }
    mai.allocationSize = mr.size; mai.memoryTypeIndex = mt;
    CK(vkAllocateMemory(dev, &mai, NULL, &t->stg_mem)); CK(vkBindBufferMemory(dev, t->stg, t->stg_mem, 0));
    void *p; CK(vkMapMemory(dev, t->stg_mem, 0, 4, 0, &p)); memcpy(p, rgba, 4); vkUnmapMemory(dev, t->stg_mem);
    return 0;
}

static int make_target(VkDevice dev, VkPhysicalDevice pd, VkImage *img, VkDeviceMemory *mem, VkImageView *view,
                       VkBuffer *dst, VkDeviceMemory *dst_mem, const int W, const int H) {
    VkImageCreateInfo ici = { .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = VK_FORMAT_R8G8B8A8_UNORM,
        .extent = { W, H, 1 }, .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED };
    CK(vkCreateImage(dev, &ici, NULL, img));
    VkMemoryRequirements mr; vkGetImageMemoryRequirements(dev, *img, &mr);
    uint32_t mt = find_mem(pd, mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mt == UINT32_MAX) mt = find_mem(pd, mr.memoryTypeBits, 0);
    VkMemoryAllocateInfo mai = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size, .memoryTypeIndex = mt };
    CK(vkAllocateMemory(dev, &mai, NULL, mem)); CK(vkBindImageMemory(dev, *img, *mem, 0));
    VkImageViewCreateInfo ivci = { .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = *img, .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = VK_FORMAT_R8G8B8A8_UNORM, .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 } };
    CK(vkCreateImageView(dev, &ivci, NULL, view));
    VkBufferCreateInfo bci = { .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = (VkDeviceSize)W * H * 4, .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT };
    CK(vkCreateBuffer(dev, &bci, NULL, dst));
    vkGetBufferMemoryRequirements(dev, *dst, &mr);
    mt = find_mem(pd, mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    if (mt == UINT32_MAX) { printf("sem host coherent dst\n"); return 1; }
    mai.allocationSize = mr.size; mai.memoryTypeIndex = mt;
    CK(vkAllocateMemory(dev, &mai, NULL, dst_mem)); CK(vkBindBufferMemory(dev, *dst, *dst_mem, 0));
    return 0;
}

static VkPipeline make_pipe(VkDevice dev, VkShaderModule vs, VkShaderModule fs, VkPipelineLayout layout, VkFormat fmt) {
    VkPipelineShaderStageCreateInfo stages[2] = {
        { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = vs, .pName = "main" },
        { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = fs, .pName = "main" } };
    VkPipelineVertexInputStateCreateInfo vi = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
    VkPipelineInputAssemblyStateCreateInfo ia = { .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST };
    VkPipelineViewportStateCreateInfo vp = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1 };
    VkPipelineRasterizationStateCreateInfo rs = { .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = VK_CULL_MODE_NONE, .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE, .lineWidth = 1.0f };
    VkPipelineMultisampleStateCreateInfo ms = { .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT };
    VkPipelineColorBlendAttachmentState cba = { .colorWriteMask = 0xf };
    VkPipelineColorBlendStateCreateInfo cb = { .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1, .pAttachments = &cba };
    VkDynamicState dyn[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo ds = { .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = 2, .pDynamicStates = dyn };
    VkPipelineRenderingCreateInfo prci = { .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, .colorAttachmentCount = 1, .pColorAttachmentFormats = &fmt };
    VkGraphicsPipelineCreateInfo gpci = { .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, .pNext = &prci, .stageCount = 2, .pStages = stages,
        .pVertexInputState = &vi, .pInputAssemblyState = &ia, .pViewportState = &vp, .pRasterizationState = &rs, .pMultisampleState = &ms,
        .pColorBlendState = &cb, .pDynamicState = &ds, .layout = layout };
    VkPipeline pipe = VK_NULL_HANDLE;
    VkResult r = vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &gpci, NULL, &pipe);
    if (r != VK_SUCCESS) fprintf(stderr, "vkCreateGraphicsPipelines -> %d\n", r);
    return pipe;
}

int main(void) {
    VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "vk-v7-test", .apiVersion = VK_API_VERSION_1_3 };
    VkInstanceCreateInfo ici = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app };
    VkInstance inst; CK(vkCreateInstance(&ici, NULL, &inst));
    uint32_t nd = 1; VkPhysicalDevice pd; CK(vkEnumeratePhysicalDevices(inst, &nd, &pd));
    VkPhysicalDeviceProperties prop; vkGetPhysicalDeviceProperties(pd, &prop);
    printf("device: %s (api %u.%u.%u)\n", prop.deviceName, VK_VERSION_MAJOR(prop.apiVersion), VK_VERSION_MINOR(prop.apiVersion), VK_VERSION_PATCH(prop.apiVersion));

    uint32_t qn = 0; vkGetPhysicalDeviceQueueFamilyProperties(pd, &qn, NULL);
    VkQueueFamilyProperties qf[8]; if (qn > 8) qn = 8; vkGetPhysicalDeviceQueueFamilyProperties(pd, &qn, qf);
    uint32_t qfidx = UINT32_MAX;
    for (uint32_t i = 0; i < qn; i++) if (qf[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) { qfidx = i; break; }
    if (qfidx == UINT32_MAX) { printf("sem fila grafica\n"); return 2; }

    VkPhysicalDeviceShaderFloat16Int8Features f16q = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT16_INT8_FEATURES };
    VkPhysicalDeviceVulkan12Features f12q = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, .pNext = &f16q };
    VkPhysicalDeviceVulkan13Features f13q = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .pNext = &f12q };
    VkPhysicalDeviceFeatures2 f2q = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &f13q };
    vkGetPhysicalDeviceFeatures2(pd, &f2q);
    printf("features: descriptorIndexing=%d runtimeDescriptorArray=%d varDescCount=%d shaderFloat16=%d sampledImgNonUniform=%d (esperado 0 em v7)\n",
           f12q.descriptorIndexing, f12q.runtimeDescriptorArray,
           f12q.descriptorBindingVariableDescriptorCount, f16q.shaderFloat16, f12q.shaderSampledImageArrayNonUniformIndexing);
    int feat_ok = f12q.descriptorIndexing && f12q.runtimeDescriptorArray &&
                  f12q.descriptorBindingVariableDescriptorCount && f16q.shaderFloat16 &&
                  !f12q.shaderSampledImageArrayNonUniformIndexing;

    VkPhysicalDeviceShaderFloat16Int8Features f16 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT16_INT8_FEATURES, .shaderFloat16 = VK_TRUE };
    VkPhysicalDeviceVulkan12Features f12 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, .pNext = &f16,
        .descriptorIndexing = VK_TRUE,
        .runtimeDescriptorArray = VK_TRUE, .descriptorBindingVariableDescriptorCount = VK_TRUE };
    VkPhysicalDeviceVulkan13Features f13 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .pNext = &f12,
        .dynamicRendering = VK_TRUE, .synchronization2 = VK_TRUE };
    VkPhysicalDeviceFeatures2 f2 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &f13 };
    float prio = 1.0f; VkDeviceQueueCreateInfo qci = { .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = qfidx, .queueCount = 1, .pQueuePriorities = &prio };
    VkDeviceCreateInfo dci = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext = &f2, .queueCreateInfoCount = 1, .pQueueCreateInfos = &qci };
    VkDevice dev; CK(vkCreateDevice(pd, &dci, NULL, &dev));
    VkQueue q; vkGetDeviceQueue(dev, qfidx, 0, &q);
    fn_begin_rendering = (PFN_vkCmdBeginRendering)vkGetDeviceProcAddr(dev, "vkCmdBeginRendering");
    fn_end_rendering = (PFN_vkCmdEndRendering)vkGetDeviceProcAddr(dev, "vkCmdEndRendering");
    fn_barrier2 = (PFN_vkCmdPipelineBarrier2)vkGetDeviceProcAddr(dev, "vkCmdPipelineBarrier2");

    VkCommandPoolCreateInfo cpci = { .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .queueFamilyIndex = qfidx, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT };
    VkCommandPool pool; CK(vkCreateCommandPool(dev, &cpci, NULL, &pool));
    VkFenceCreateInfo fci = { .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
    VkFence fence; CK(vkCreateFence(dev, &fci, NULL, &fence));

    const int W = 64, H = 64;
    VkImage timg; VkDeviceMemory tmem; VkImageView tview; VkBuffer dst; VkDeviceMemory dst_mem;
    if (make_target(dev, pd, &timg, &tmem, &tview, &dst, &dst_mem, W, H)) return 1;

    VkShaderModuleCreateInfo vsci = { .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = sizeof(vs_full_spv), .pCode = vs_full_spv };
    VkShaderModule vs; CK(vkCreateShaderModule(dev, &vsci, NULL, &vs));

    int fails = 0;

    /* ---------- Teste 1: descriptor indexing + runtime array + nonuniform ---------- */
    {
        const uint8_t colors[4][4] = { {255,0,0,255}, {0,255,0,255}, {0,0,255,255}, {255,255,0,255} };
        Tex tex[4];
        for (int i = 0; i < 4; i++) if (make_tex(dev, pd, &tex[i], colors[i])) return 1;
        VkSamplerCreateInfo sci = { .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO, .magFilter = VK_FILTER_NEAREST, .minFilter = VK_FILTER_NEAREST,
            .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST, .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
            .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE };
        VkSampler sampler; CK(vkCreateSampler(dev, &sci, NULL, &sampler));

        /* upload inicial */
        VkCommandBufferAllocateInfo cbai = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1 };
        VkCommandBuffer cmd; CK(vkAllocateCommandBuffers(dev, &cbai, &cmd));
        VkCommandBufferBeginInfo cbi = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT };
        CK(vkBeginCommandBuffer(cmd, &cbi));
        for (int i = 0; i < 4; i++) {
            VkImageMemoryBarrier b = { .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .srcAccessMask = 0, .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
                .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED, .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, .image = tex[i].img,
                .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 } };
            vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &b);
            VkBufferImageCopy reg = { .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, .imageExtent = { 1, 1, 1 } };
            vkCmdCopyBufferToImage(cmd, tex[i].stg, tex[i].img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &reg);
            VkImageMemoryBarrier b2 = b;
            b2.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT; b2.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            b2.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; b2.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, NULL, 0, NULL, 1, &b2);
        }
        CK(vkEndCommandBuffer(cmd));
        VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cmd };
        CK(vkQueueSubmit(q, 1, &si, fence));
        CK(vkWaitForFences(dev, 1, &fence, VK_TRUE, 5000000000ULL));
        CK(vkResetFences(dev, 1, &fence));

        VkDescriptorSetLayoutBinding binding = { .binding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .descriptorCount = 4, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT };
        VkDescriptorBindingFlags bflags = VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT;
        VkDescriptorSetLayoutBindingFlagsCreateInfo bfci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO,
            .bindingCount = 1, .pBindingFlags = &bflags };
        VkDescriptorSetLayoutCreateInfo dslci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .pNext = &bfci,
            .bindingCount = 1, .pBindings = &binding };
        VkDescriptorSetLayout dsl; CK(vkCreateDescriptorSetLayout(dev, &dslci, NULL, &dsl));
        VkDescriptorPoolSize psize = { .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 4 };
        VkDescriptorPoolCreateInfo dpci = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &psize };
        VkDescriptorPool dpool; CK(vkCreateDescriptorPool(dev, &dpci, NULL, &dpool));
        uint32_t varCount = 4;
        VkDescriptorSetVariableDescriptorCountAllocateInfo vdca = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_VARIABLE_DESCRIPTOR_COUNT_ALLOCATE_INFO,
            .descriptorSetCount = 1, .pDescriptorCounts = &varCount };
        VkDescriptorSetAllocateInfo dsai = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .pNext = &vdca,
            .descriptorPool = dpool, .descriptorSetCount = 1, .pSetLayouts = &dsl };
        VkDescriptorSet ds; CK(vkAllocateDescriptorSets(dev, &dsai, &ds));
        VkDescriptorImageInfo ii[4];
        for (int i = 0; i < 4; i++) ii[i] = (VkDescriptorImageInfo){ .sampler = sampler, .imageView = tex[i].view,
            .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
        VkWriteDescriptorSet wr = { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = ds, .dstBinding = 0,
            .descriptorCount = 4, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = ii };
        vkUpdateDescriptorSets(dev, 1, &wr, 0, NULL);

        VkPushConstantRange pcr = { .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT, .offset = 0, .size = 4 };
        VkPipelineLayoutCreateInfo plci = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &dsl,
            .pushConstantRangeCount = 1, .pPushConstantRanges = &pcr };
        VkPipelineLayout layout; CK(vkCreatePipelineLayout(dev, &plci, NULL, &layout));
        VkShaderModuleCreateInfo fsci = { .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = sizeof(fs_desc_spv), .pCode = fs_desc_spv };
        VkShaderModule fs; CK(vkCreateShaderModule(dev, &fsci, NULL, &fs));
        VkPipeline pipe = make_pipe(dev, vs, fs, layout, VK_FORMAT_R8G8B8A8_UNORM);

        int ok_all = 1;
        for (int pcidx = 0; pcidx < 4; pcidx++) {
            CK(vkResetCommandBuffer(cmd, 0));
            VkCommandBufferBeginInfo cbi2 = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT };
            CK(vkBeginCommandBuffer(cmd, &cbi2));
            VkImageMemoryBarrier2 ib = { .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
                .srcStageMask = 0, .srcAccessMask = 0, .dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                .dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                .newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = timg, .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 } };
            VkDependencyInfo dep = { .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &ib };
            fn_barrier2(cmd, &dep);
            VkClearValue clear = { .color = { { 0, 0, 0, 1 } } };
            VkRenderingAttachmentInfo ca = { .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = tview,
                .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                .storeOp = VK_ATTACHMENT_STORE_OP_STORE, .clearValue = clear };
            VkRenderingInfo ri = { .sType = VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = { { 0, 0 }, { W, H } }, .layerCount = 1,
                .colorAttachmentCount = 1, .pColorAttachments = &ca };
            fn_begin_rendering(cmd, &ri);
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &ds, 0, NULL);
            vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, 4, &pcidx);
            VkViewport v = { 0, 0, W, H, 0, 1 }; vkCmdSetViewport(cmd, 0, 1, &v);
            VkRect2D sc = { { 0, 0 }, { W, H } }; vkCmdSetScissor(cmd, 0, 1, &sc);
            vkCmdDraw(cmd, 3, 1, 0, 0);
            fn_end_rendering(cmd);
            VkImageMemoryBarrier2 ib2 = ib;
            ib2.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT; ib2.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
            ib2.dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT; ib2.dstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT;
            ib2.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; ib2.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            VkDependencyInfo dep2 = { .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &ib2 };
            fn_barrier2(cmd, &dep2);
            VkBufferImageCopy reg = { .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, .imageExtent = { W, H, 1 } };
            vkCmdCopyImageToBuffer(cmd, timg, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dst, 1, &reg);
            CK(vkEndCommandBuffer(cmd));
            VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cmd };
            CK(vkQueueSubmit(q, 1, &si, fence));
            VkResult wrr = vkWaitForFences(dev, 1, &fence, VK_TRUE, 5000000000ULL);
            if (wrr != VK_SUCCESS) { printf("descriptor indexing idx=%d: timeout fence %d\n", pcidx, wrr); ok_all = 0; break; }
            void *p; CK(vkMapMemory(dev, dst_mem, 0, VK_WHOLE_SIZE, 0, &p));
            unsigned char *c = (unsigned char *)p + (32 * W + 32) * 4;
            int ok = abs((int)c[0] - colors[pcidx][0]) <= 2 && abs((int)c[1] - colors[pcidx][1]) <= 2 &&
                     abs((int)c[2] - colors[pcidx][2]) <= 2 && c[3] == 255;
            printf("  descriptor array idx=%d via push constant: pixel=%d,%d,%d,%d esperado %d,%d,%d,255 -> %s\n",
                   pcidx, c[0], c[1], c[2], c[3], colors[pcidx][0], colors[pcidx][1], colors[pcidx][2], ok ? "PASS" : "FAIL");
            vkUnmapMemory(dev, dst_mem);
            if (!ok) { ok_all = 0; }
            CK(vkResetFences(dev, 1, &fence));
        }
        if (!ok_all) fails++;
        vkDestroyPipeline(dev, pipe, NULL); vkDestroyShaderModule(dev, fs, NULL);
        vkDestroyPipelineLayout(dev, layout, NULL);
        vkDestroyDescriptorPool(dev, dpool, NULL); vkDestroyDescriptorSetLayout(dev, dsl, NULL);
        vkDestroySampler(dev, sampler, NULL);
        for (int i = 0; i < 4; i++) {
            vkDestroyImageView(dev, tex[i].view, NULL); vkDestroyImage(dev, tex[i].img, NULL); vkFreeMemory(dev, tex[i].mem, NULL);
            vkDestroyBuffer(dev, tex[i].stg, NULL); vkFreeMemory(dev, tex[i].stg_mem, NULL);
        }
    }

    /* ---------- Teste 2: shaderFloat16 ---------- */
    {
        VkPipelineLayoutCreateInfo plci = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
        VkPipelineLayout layout; CK(vkCreatePipelineLayout(dev, &plci, NULL, &layout));
        VkShaderModuleCreateInfo fsci = { .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = sizeof(fs_fp16_spv), .pCode = fs_fp16_spv };
        VkShaderModule fs; CK(vkCreateShaderModule(dev, &fsci, NULL, &fs));
        VkPipeline pipe = make_pipe(dev, vs, fs, layout, VK_FORMAT_R8G8B8A8_UNORM);
        VkCommandBufferAllocateInfo cbai = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1 };
        VkCommandBuffer cmd; CK(vkAllocateCommandBuffers(dev, &cbai, &cmd));
        VkCommandBufferBeginInfo cbi = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT };
        CK(vkBeginCommandBuffer(cmd, &cbi));
        VkImageMemoryBarrier2 ib = { .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
            .srcStageMask = 0, .srcAccessMask = 0, .dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
            .dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
            .newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = timg, .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 } };
        VkDependencyInfo dep = { .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &ib };
        fn_barrier2(cmd, &dep);
        VkClearValue clear = { .color = { { 0, 0, 0, 1 } } };
        VkRenderingAttachmentInfo ca = { .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = tview,
            .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE, .clearValue = clear };
        VkRenderingInfo ri = { .sType = VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = { { 0, 0 }, { W, H } }, .layerCount = 1,
            .colorAttachmentCount = 1, .pColorAttachments = &ca };
        fn_begin_rendering(cmd, &ri);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
        VkViewport v = { 0, 0, W, H, 0, 1 }; vkCmdSetViewport(cmd, 0, 1, &v);
        VkRect2D sc = { { 0, 0 }, { W, H } }; vkCmdSetScissor(cmd, 0, 1, &sc);
        vkCmdDraw(cmd, 3, 1, 0, 0);
        fn_end_rendering(cmd);
        VkImageMemoryBarrier2 ib2 = ib;
        ib2.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT; ib2.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
        ib2.dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT; ib2.dstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT;
        ib2.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; ib2.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        VkDependencyInfo dep2 = { .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &ib2 };
        fn_barrier2(cmd, &dep2);
        VkBufferImageCopy reg = { .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, .imageExtent = { W, H, 1 } };
        vkCmdCopyImageToBuffer(cmd, timg, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dst, 1, &reg);
        CK(vkEndCommandBuffer(cmd));
        VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cmd };
        CK(vkQueueSubmit(q, 1, &si, fence));
        VkResult wrr = vkWaitForFences(dev, 1, &fence, VK_TRUE, 5000000000ULL);
        if (wrr != VK_SUCCESS) { printf("shaderFloat16: timeout fence %d\n", wrr); fails++; }
        else {
            void *p; CK(vkMapMemory(dev, dst_mem, 0, VK_WHOLE_SIZE, 0, &p));
            unsigned char *c = (unsigned char *)p + (32 * W + 32) * 4;
            int ok = abs((int)c[0]-64) <= 2 && abs((int)c[1]-128) <= 2 && abs((int)c[2]-191) <= 2 && c[3] == 255;
            printf("  shaderFloat16: pixel=%d,%d,%d,%d esperado 64,128,191,255 -> %s\n", c[0], c[1], c[2], c[3], ok ? "PASS" : "FAIL");
            vkUnmapMemory(dev, dst_mem);
            if (!ok) fails++;
        }
        CK(vkResetFences(dev, 1, &fence));
        vkDestroyPipeline(dev, pipe, NULL); vkDestroyShaderModule(dev, fs, NULL);
        vkDestroyPipelineLayout(dev, layout, NULL);
    }

    printf("RESULTADO v7 features: features=%s, %d falha(s)\n", feat_ok ? "OK" : "PARCIAL", fails);
    return (fails || !feat_ok) ? 1 : 0;
}
