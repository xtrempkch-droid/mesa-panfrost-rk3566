#include <vulkan/vulkan.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static void check_ext(VkPhysicalDevice pd, const char *name) {
    uint32_t n = 0; vkEnumerateDeviceExtensionProperties(pd, NULL, &n, NULL);
    VkExtensionProperties *p = calloc(n, sizeof(*p));
    vkEnumerateDeviceExtensionProperties(pd, NULL, &n, p);
    for (uint32_t i = 0; i < n; i++) if (!strcmp(p[i].extensionName, name)) { printf("  EXTM %-45s SIM\n", name); free(p); return; }
    printf("  EXTM %-45s nao\n", name); free(p);
}

static void check_feat(VkPhysicalDevice pd, const char *name) {
    uint32_t n = 0; vkEnumerateDeviceExtensionProperties(pd, NULL, &n, NULL);
    VkExtensionProperties *p = calloc(n, sizeof(*p));
    vkEnumerateDeviceExtensionProperties(pd, NULL, &n, p);
    for (uint32_t i = 0; i < n; i++) if (!strcmp(p[i].extensionName, name)) { printf("  EXT  %-45s SIM\n", name); free(p); return; }
    printf("  EXT  %-45s nao\n", name); free(p);
}

int main(void) {
    VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "vk-info", .apiVersion = VK_API_VERSION_1_3 };
    VkInstanceCreateInfo ici = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app };
    VkInstance inst;
    VkResult r = vkCreateInstance(&ici, NULL, &inst);
    if (r != VK_SUCCESS) { printf("vkCreateInstance(1.3) falhou %d\n", r); return 1; }
    uint32_t n = 0; vkEnumeratePhysicalDevices(inst, &n, NULL);
    printf("devices: %u\n", n);
    if (!n) return 2;
    VkPhysicalDevice pd; n = 1; vkEnumeratePhysicalDevices(inst, &n, &pd);
    VkPhysicalDeviceProperties prop; vkGetPhysicalDeviceProperties(pd, &prop);
    printf("device: %s\n  apiVersion=%u.%u.%u driverVersion=0x%x vendor=0x%x device=0x%x type=%d\n",
        prop.deviceName, VK_VERSION_MAJOR(prop.apiVersion), VK_VERSION_MINOR(prop.apiVersion),
        VK_VERSION_PATCH(prop.apiVersion), prop.driverVersion, prop.vendorID, prop.deviceID, prop.deviceType);
    printf("  limits: maxBoundDescriptorSets=%u maxPerStageResources=%u maxGeometryShaderInvocations=%u\n",
        prop.limits.maxBoundDescriptorSets, prop.limits.maxPerStageResources, prop.limits.maxGeometryShaderInvocations);

    uint32_t ec = 0; vkEnumerateDeviceExtensionProperties(pd, NULL, &ec, NULL);
    printf("extensions: %u\n", ec);
    const char *want[] = {
        "VK_KHR_dynamic_rendering", "VK_KHR_dynamic_rendering_local_read", "VK_KHR_synchronization2",
        "VK_KHR_swapchain", "VK_KHR_maintenance5", "VK_KHR_vertex_attribute_divisor",
        "VK_EXT_extended_dynamic_state", "VK_EXT_extended_dynamic_state2", "VK_EXT_extended_dynamic_state3",
        "VK_EXT_vertex_input_dynamic_state", "VK_EXT_primitive_topology_list_restart",
        "VK_EXT_transform_feedback", "VK_EXT_custom_border_color", "VK_EXT_sampler_filter_minmax",
        "VK_EXT_descriptor_indexing", "VK_EXT_provoking_vertex", "VK_EXT_depth_clip_control",
        "VK_EXT_depth_clip_enable", "VK_KHR_shader_float16_int8", "VK_EXT_4444_formats",
        "VK_EXT_color_write_enable", "VK_EXT_line_rasterization", "VK_KHR_shader_draw_parameters",
        "VK_KHR_pipeline_library", "VK_EXT_graphics_pipeline_library", "VK_EXT_index_type_uint8",
        "VK_KHR_index_type_uint8", "VK_KHR_shader_integer_dot_product", "VK_EXT_shader_atomic_float",
        "VK_EXT_image_2d_view_of_3d", "VK_EXT_image_sliced_view_of_3d", "VK_EXT_image_view_min_lod",
        "VK_EXT_non_seamless_cube_map", "VK_EXT_astc_decode_mode", "VK_ARM_shader_core_builtins",
        NULL };
    for (int i = 0; want[i]; i++) check_feat(pd, want[i]);

    VkPhysicalDeviceVulkan11Features f11 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES };
    VkPhysicalDeviceVulkan12Features f12 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, .pNext = &f11 };
    VkPhysicalDeviceVulkan13Features f13 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .pNext = &f12 };
    VkPhysicalDeviceFeatures2 f2 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &f13 };
    vkGetPhysicalDeviceFeatures2(pd, &f2);
    printf("features core:\n");
    printf("  1.0: geometryShader=%d tess=%d shaderClipDistance=%d shaderFloat64=%d multiViewport=%d fullDrawIndexUint32=%d largePoints=%d\n",
        f2.features.geometryShader, f2.features.tessellationShader, f2.features.shaderClipDistance, f2.features.shaderFloat64,
        f2.features.multiViewport, f2.features.fullDrawIndexUint32, f2.features.largePoints);
    printf("  1.1: multiview=%d storageBuffer16BitAccess=%d shaderDrawParameters=%d variablePointers=%d\n",
        f11.multiview, f11.storageBuffer16BitAccess, f11.shaderDrawParameters, f11.variablePointers);
    printf("  1.2: descriptorIndexing=%d scalarBlockLayout=%d timelineSemaphore=%d bufferDeviceAddress=%d vulkanMemoryModel=%d\n",
        f12.descriptorIndexing, f12.scalarBlockLayout, f12.timelineSemaphore, f12.bufferDeviceAddress, f12.vulkanMemoryModel);
    printf("  1.3: dynamicRendering=%d synchronization2=%d maintenance4=%d shaderIntegerDotProduct=%d shaderDemoteToHelperInvocation=%d\n",
        f13.dynamicRendering, f13.synchronization2, f13.maintenance4, f13.shaderIntegerDotProduct, f13.shaderDemoteToHelperInvocation);

    /* dynamic state features */
    VkPhysicalDeviceExtendedDynamicStateFeaturesEXT eds = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_FEATURES_EXT };
    VkPhysicalDeviceExtendedDynamicState2FeaturesEXT eds2 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_2_FEATURES_EXT, .pNext = &eds };
    VkPhysicalDeviceExtendedDynamicState3FeaturesEXT eds3 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_3_FEATURES_EXT, .pNext = &eds2 };
    VkPhysicalDeviceVertexInputDynamicStateFeaturesEXT vids = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VERTEX_INPUT_DYNAMIC_STATE_FEATURES_EXT, .pNext = &eds3 };
    VkPhysicalDevicePrimitiveTopologyListRestartFeaturesEXT ptrl = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRIMITIVE_TOPOLOGY_LIST_RESTART_FEATURES_EXT, .pNext = &vids };
    VkPhysicalDeviceCustomBorderColorFeaturesEXT cbc = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_CUSTOM_BORDER_COLOR_FEATURES_EXT, .pNext = &ptrl };
    VkPhysicalDeviceTransformFeedbackFeaturesEXT xfb = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TRANSFORM_FEEDBACK_FEATURES_EXT, .pNext = &cbc };
    VkPhysicalDeviceFeatures2 f2b = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &xfb };
    vkGetPhysicalDeviceFeatures2(pd, &f2b);
    printf("features EXT:\n");
    printf("  extendedDynamicState=%d extendedDynamicState2=%d logicOp=%d patchCtrlPts=%d\n", eds.extendedDynamicState, eds2.extendedDynamicState2, eds2.extendedDynamicState2LogicOp, eds2.extendedDynamicState2PatchControlPoints);
    printf("  EDS3: depthClamp=%d samples=%d sampleMask=%d alphaToCoverage=%d logicOp=%d colorBlendEnable=%d colorBlendEq=%d colorWriteMask=%d depthClipEnable=%d lineRaster=%d provokingVertex=%d\n",
        eds3.extendedDynamicState3DepthClampEnable, eds3.extendedDynamicState3RasterizationSamples, eds3.extendedDynamicState3SampleMask,
        eds3.extendedDynamicState3AlphaToCoverageEnable, eds3.extendedDynamicState3LogicOpEnable, eds3.extendedDynamicState3ColorBlendEnable,
        eds3.extendedDynamicState3ColorBlendEquation, eds3.extendedDynamicState3ColorWriteMask, eds3.extendedDynamicState3DepthClipEnable,
        eds3.extendedDynamicState3LineRasterizationMode, eds3.extendedDynamicState3ProvokingVertexMode);
    printf("  vertexInputDynamicState=%d primitiveTopologyListRestart=%d\n", vids.vertexInputDynamicState, ptrl.primitiveTopologyListRestart);
    printf("  transformFeedback=%d geometryStreams=%d\n", xfb.transformFeedback, xfb.geometryStreams);
    printf("  customBorderColors=%d customBorderColorWithoutFormat=%d\n", cbc.customBorderColors, cbc.customBorderColorWithoutFormat);
    printf("  1.2 samplerFilterMinmax=%d descriptorBindingPartiallyBound=%d runtimeDescriptorArray=%d descriptorBindingVariableDescriptorCount=%d\n", f12.samplerFilterMinmax, f12.descriptorBindingPartiallyBound, f12.runtimeDescriptorArray, f12.descriptorBindingVariableDescriptorCount);
    printf("  1.2 shaderBufferInt64Atomics=%d shaderSharedInt64Atomics=%d shaderFloat16=%d drawIndirectCount=%d\n", f12.shaderBufferInt64Atomics, f12.shaderSharedInt64Atomics, f12.shaderFloat16, f12.drawIndirectCount);

    vkDestroyInstance(inst, NULL);
    return 0;
}
