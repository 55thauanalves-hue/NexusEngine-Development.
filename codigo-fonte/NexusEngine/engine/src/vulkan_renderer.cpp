#include "nexus/render/vulkan_renderer.hpp"
#include "nexus/core/logger.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <fstream>
#include <unordered_map>
#include <vector>

#ifdef NEXUS_ENABLE_VULKAN
#include <vulkan/vulkan.h>
#ifdef __ANDROID__
#include <android/native_window.h>
#include <vulkan/vulkan_android.h>
#endif
#endif

namespace nexus {

#ifdef NEXUS_ENABLE_VULKAN

namespace {
std::vector<char> readBinaryFile(const std::string& path) {
    std::ifstream file(path, std::ios::ate | std::ios::binary);
    if (!file.is_open()) return {};
    const auto size = static_cast<std::size_t>(file.tellg());
    std::vector<char> buffer(size);
    file.seekg(0);
    file.read(buffer.data(), static_cast<std::streamsize>(size));
    return buffer;
}

std::uint32_t findMemoryType(VkPhysicalDevice phys, std::uint32_t typeFilter, VkMemoryPropertyFlags props) {
    VkPhysicalDeviceMemoryProperties memProps{};
    vkGetPhysicalDeviceMemoryProperties(phys, &memProps);
    for (std::uint32_t i = 0; i < memProps.memoryTypeCount; ++i) {
        if ((typeFilter & (1u << i)) && (memProps.memoryTypes[i].propertyFlags & props) == props) {
            return i;
        }
    }
    return 0;
}

VkFormat findDepthFormat(VkPhysicalDevice phys) {
    const VkFormat candidates[] = {VK_FORMAT_D32_SFLOAT, VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT};
    for (VkFormat fmt : candidates) {
        VkFormatProperties props{};
        vkGetPhysicalDeviceFormatProperties(phys, fmt, &props);
        if (props.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
            return fmt;
        }
    }
    return VK_FORMAT_D32_SFLOAT;
}

struct GpuMesh {
    VkBuffer vertexBuffer{VK_NULL_HANDLE};
    VkDeviceMemory vertexMemory{VK_NULL_HANDLE};
    VkBuffer indexBuffer{VK_NULL_HANDLE};
    VkDeviceMemory indexMemory{VK_NULL_HANDLE};
    std::uint32_t indexCount{0};
};
} // namespace

struct VulkanRenderer::Impl {
    VkInstance instance{VK_NULL_HANDLE};
    VkSurfaceKHR surface{VK_NULL_HANDLE};
    VkPhysicalDevice physicalDevice{VK_NULL_HANDLE};
    VkDevice device{VK_NULL_HANDLE};
    VkQueue graphicsQueue{VK_NULL_HANDLE};
    VkQueue presentQueue{VK_NULL_HANDLE};
    std::uint32_t graphicsQueueFamily{0};
    std::uint32_t presentQueueFamily{0};

    VkSwapchainKHR swapchain{VK_NULL_HANDLE};
    VkFormat swapchainFormat{VK_FORMAT_B8G8R8A8_SRGB};
    VkExtent2D swapchainExtent{1280, 720};
    std::vector<VkImage> swapchainImages;
    std::vector<VkImageView> swapchainImageViews;

    VkFormat depthFormat{VK_FORMAT_D32_SFLOAT};
    VkImage depthImage{VK_NULL_HANDLE};
    VkDeviceMemory depthMemory{VK_NULL_HANDLE};
    VkImageView depthImageView{VK_NULL_HANDLE};

    VkRenderPass renderPass{VK_NULL_HANDLE};
    std::vector<VkFramebuffer> framebuffers;
    VkDescriptorSetLayout descriptorSetLayout{VK_NULL_HANDLE};
    VkDescriptorPool descriptorPool{VK_NULL_HANDLE};
    VkDescriptorSet descriptorSet{VK_NULL_HANDLE};
    VkBuffer uniformBuffer{VK_NULL_HANDLE};
    VkDeviceMemory uniformMemory{VK_NULL_HANDLE};
    void* uniformMapped{nullptr};

    VkPipelineLayout pipelineLayout{VK_NULL_HANDLE};
    VkPipeline graphicsPipeline{VK_NULL_HANDLE};

    VkCommandPool commandPool{VK_NULL_HANDLE};
    std::vector<VkCommandBuffer> commandBuffers;
    VkSemaphore imageAvailable{VK_NULL_HANDLE};
    VkSemaphore renderFinished{VK_NULL_HANDLE};
    VkFence inFlightFence{VK_NULL_HANDLE};

    VkShaderModule vertModule{VK_NULL_HANDLE};
    VkShaderModule fragModule{VK_NULL_HANDLE};

    std::unordered_map<std::string, GpuMesh> gpuMeshes;

    bool createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags memProps,
                      VkBuffer& outBuf, VkDeviceMemory& outMem) {
        VkBufferCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        info.size = size;
        info.usage = usage;
        info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        if (vkCreateBuffer(device, &info, nullptr, &outBuf) != VK_SUCCESS) return false;

        VkMemoryRequirements req{};
        vkGetBufferMemoryRequirements(device, outBuf, &req);
        VkMemoryAllocateInfo alloc{};
        alloc.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        alloc.allocationSize = req.size;
        alloc.memoryTypeIndex = findMemoryType(physicalDevice, req.memoryTypeBits, memProps);
        if (vkAllocateMemory(device, &alloc, nullptr, &outMem) != VK_SUCCESS) return false;
        vkBindBufferMemory(device, outBuf, outMem, 0);
        return true;
    }

    void destroyGpuMesh(GpuMesh& m) {
        if (m.indexBuffer != VK_NULL_HANDLE) vkDestroyBuffer(device, m.indexBuffer, nullptr);
        if (m.indexMemory != VK_NULL_HANDLE) vkFreeMemory(device, m.indexMemory, nullptr);
        if (m.vertexBuffer != VK_NULL_HANDLE) vkDestroyBuffer(device, m.vertexBuffer, nullptr);
        if (m.vertexMemory != VK_NULL_HANDLE) vkFreeMemory(device, m.vertexMemory, nullptr);
        m = GpuMesh{};
    }

    bool uploadMesh(const std::string& key, const Mesh& mesh) {
        if (!mesh.isValid() || device == VK_NULL_HANDLE) return false;
        auto it = gpuMeshes.find(key);
        if (it != gpuMeshes.end()) {
            destroyGpuMesh(it->second);
            gpuMeshes.erase(it);
        }

        GpuMesh gm{};
        const VkDeviceSize vbSize = sizeof(Vertex) * mesh.vertices.size();
        const VkDeviceSize ibSize = sizeof(std::uint32_t) * mesh.indices.size();
        const VkMemoryPropertyFlags hostFlags =
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;

        if (!createBuffer(vbSize, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, hostFlags, gm.vertexBuffer, gm.vertexMemory)) {
            destroyGpuMesh(gm);
            return false;
        }
        void* data = nullptr;
        vkMapMemory(device, gm.vertexMemory, 0, vbSize, 0, &data);
        std::memcpy(data, mesh.vertices.data(), static_cast<std::size_t>(vbSize));
        vkUnmapMemory(device, gm.vertexMemory);

        if (!createBuffer(ibSize, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, hostFlags, gm.indexBuffer, gm.indexMemory)) {
            destroyGpuMesh(gm);
            return false;
        }
        vkMapMemory(device, gm.indexMemory, 0, ibSize, 0, &data);
        std::memcpy(data, mesh.indices.data(), static_cast<std::size_t>(ibSize));
        vkUnmapMemory(device, gm.indexMemory);

        gm.indexCount = static_cast<std::uint32_t>(mesh.indices.size());
        gpuMeshes[key] = gm;
        return true;
    }

    bool createDescriptorsAndUniforms() {
        VkDescriptorSetLayoutBinding uboBinding{};
        uboBinding.binding = 0;
        uboBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        uboBinding.descriptorCount = 1;
        uboBinding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

        VkDescriptorSetLayoutCreateInfo dslInfo{};
        dslInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        dslInfo.bindingCount = 1;
        dslInfo.pBindings = &uboBinding;
        if (vkCreateDescriptorSetLayout(device, &dslInfo, nullptr, &descriptorSetLayout) != VK_SUCCESS) return false;

        const VkDeviceSize uboSize = sizeof(CameraUBO);
        if (!createBuffer(uboSize, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                          uniformBuffer, uniformMemory)) {
            return false;
        }
        vkMapMemory(device, uniformMemory, 0, uboSize, 0, &uniformMapped);

        VkDescriptorPoolSize poolSize{};
        poolSize.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        poolSize.descriptorCount = 1;
        VkDescriptorPoolCreateInfo poolInfo{};
        poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        poolInfo.poolSizeCount = 1;
        poolInfo.pPoolSizes = &poolSize;
        poolInfo.maxSets = 1;
        if (vkCreateDescriptorPool(device, &poolInfo, nullptr, &descriptorPool) != VK_SUCCESS) return false;

        VkDescriptorSetAllocateInfo allocInfo{};
        allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        allocInfo.descriptorPool = descriptorPool;
        allocInfo.descriptorSetCount = 1;
        allocInfo.pSetLayouts = &descriptorSetLayout;
        if (vkAllocateDescriptorSets(device, &allocInfo, &descriptorSet) != VK_SUCCESS) return false;

        VkDescriptorBufferInfo bufInfo{};
        bufInfo.buffer = uniformBuffer;
        bufInfo.offset = 0;
        bufInfo.range = uboSize;
        VkWriteDescriptorSet write{};
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet = descriptorSet;
        write.dstBinding = 0;
        write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        write.descriptorCount = 1;
        write.pBufferInfo = &bufInfo;
        vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
        return true;
    }

    bool createGraphicsPipeline() {
        if (renderPass == VK_NULL_HANDLE || vertModule == VK_NULL_HANDLE || fragModule == VK_NULL_HANDLE) {
            return true; // Skip gracefully if shaders or surface are absent
        }

        VkPipelineShaderStageCreateInfo stages[2]{};
        stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = vertModule;
        stages[0].pName = "main";
        stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = fragModule;
        stages[1].pName = "main";

        VkVertexInputBindingDescription binding{};
        binding.binding = 0;
        binding.stride = sizeof(Vertex);
        binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

        std::array<VkVertexInputAttributeDescription, 3> attrs{};
        attrs[0] = {0, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(offsetof(Vertex, position))};
        attrs[1] = {1, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(offsetof(Vertex, normal))};
        attrs[2] = {2, 0, VK_FORMAT_R32G32_SFLOAT,    static_cast<std::uint32_t>(offsetof(Vertex, u))};

        VkPipelineVertexInputStateCreateInfo vertexInput{};
        vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        vertexInput.vertexBindingDescriptionCount = 1;
        vertexInput.pVertexBindingDescriptions = &binding;
        vertexInput.vertexAttributeDescriptionCount = static_cast<std::uint32_t>(attrs.size());
        vertexInput.pVertexAttributeDescriptions = attrs.data();

        VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
        inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

        VkDynamicState dynStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dynInfo{};
        dynInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
        dynInfo.dynamicStateCount = 2;
        dynInfo.pDynamicStates = dynStates;

        VkPipelineViewportStateCreateInfo viewportState{};
        viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        viewportState.viewportCount = 1;
        viewportState.scissorCount = 1;

        VkPipelineRasterizationStateCreateInfo raster{};
        raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        raster.polygonMode = VK_POLYGON_MODE_FILL;
        raster.cullMode = VK_CULL_MODE_BACK_BIT;
        raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        raster.lineWidth = 1.0f;

        VkPipelineMultisampleStateCreateInfo multisample{};
        multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        VkPipelineDepthStencilStateCreateInfo depthStencil{};
        depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        depthStencil.depthTestEnable = VK_TRUE;
        depthStencil.depthWriteEnable = VK_TRUE;
        depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;

        VkPipelineColorBlendAttachmentState colorBlendAtt{};
        colorBlendAtt.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                       VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        VkPipelineColorBlendStateCreateInfo colorBlend{};
        colorBlend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        colorBlend.attachmentCount = 1;
        colorBlend.pAttachments = &colorBlendAtt;

        VkPushConstantRange pcRange{};
        pcRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
        pcRange.offset = 0;
        pcRange.size = sizeof(DrawPushConstants);

        VkPipelineLayoutCreateInfo plInfo{};
        plInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        plInfo.setLayoutCount = 1;
        plInfo.pSetLayouts = &descriptorSetLayout;
        plInfo.pushConstantRangeCount = 1;
        plInfo.pPushConstantRanges = &pcRange;
        if (vkCreatePipelineLayout(device, &plInfo, nullptr, &pipelineLayout) != VK_SUCCESS) return false;

        VkGraphicsPipelineCreateInfo gpInfo{};
        gpInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        gpInfo.stageCount = 2;
        gpInfo.pStages = stages;
        gpInfo.pVertexInputState = &vertexInput;
        gpInfo.pInputAssemblyState = &inputAssembly;
        gpInfo.pViewportState = &viewportState;
        gpInfo.pRasterizationState = &raster;
        gpInfo.pMultisampleState = &multisample;
        gpInfo.pDepthStencilState = &depthStencil;
        gpInfo.pColorBlendState = &colorBlend;
        gpInfo.pDynamicState = &dynInfo;
        gpInfo.layout = pipelineLayout;
        gpInfo.renderPass = renderPass;
        gpInfo.subpass = 0;
        return vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &gpInfo, nullptr, &graphicsPipeline) == VK_SUCCESS;
    }

    bool createSwapchainResources(std::uint32_t width, std::uint32_t height) {
        if (surface == VK_NULL_HANDLE) return true;

        VkSurfaceCapabilitiesKHR caps{};
        vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, surface, &caps);
        swapchainExtent = {
            std::clamp(width, caps.minImageExtent.width, caps.maxImageExtent.width),
            std::clamp(height, caps.minImageExtent.height, caps.maxImageExtent.height)
        };
        std::uint32_t imgCount = caps.minImageCount + 1;
        if (caps.maxImageCount > 0 && imgCount > caps.maxImageCount) imgCount = caps.maxImageCount;

        VkSwapchainCreateInfoKHR scInfo{};
        scInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        scInfo.surface = surface;
        scInfo.minImageCount = imgCount;
        scInfo.imageFormat = swapchainFormat;
        scInfo.imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
        scInfo.imageExtent = swapchainExtent;
        scInfo.imageArrayLayers = 1;
        scInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        scInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        scInfo.preTransform = caps.currentTransform;
        scInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        scInfo.presentMode = VK_PRESENT_MODE_FIFO_KHR;
        scInfo.clipped = VK_TRUE;

        if (vkCreateSwapchainKHR(device, &scInfo, nullptr, &swapchain) != VK_SUCCESS) return false;
        vkGetSwapchainImagesKHR(device, swapchain, &imgCount, nullptr);
        swapchainImages.resize(imgCount);
        vkGetSwapchainImagesKHR(device, swapchain, &imgCount, swapchainImages.data());

        swapchainImageViews.resize(imgCount);
        for (std::size_t i = 0; i < imgCount; ++i) {
            VkImageViewCreateInfo ivInfo{};
            ivInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            ivInfo.image = swapchainImages[i];
            ivInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
            ivInfo.format = swapchainFormat;
            ivInfo.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            if (vkCreateImageView(device, &ivInfo, nullptr, &swapchainImageViews[i]) != VK_SUCCESS) return false;
        }

        depthFormat = findDepthFormat(physicalDevice);
        VkImageCreateInfo dInfo{};
        dInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        dInfo.imageType = VK_IMAGE_TYPE_2D;
        dInfo.format = depthFormat;
        dInfo.extent = {swapchainExtent.width, swapchainExtent.height, 1};
        dInfo.mipLevels = 1;
        dInfo.arrayLayers = 1;
        dInfo.samples = VK_SAMPLE_COUNT_1_BIT;
        dInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
        dInfo.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
        dInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        if (vkCreateImage(device, &dInfo, nullptr, &depthImage) != VK_SUCCESS) return false;

        VkMemoryRequirements memReq{};
        vkGetImageMemoryRequirements(device, depthImage, &memReq);
        VkMemoryAllocateInfo allocInfo{};
        allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocInfo.allocationSize = memReq.size;
        allocInfo.memoryTypeIndex = findMemoryType(physicalDevice, memReq.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        if (vkAllocateMemory(device, &allocInfo, nullptr, &depthMemory) != VK_SUCCESS) return false;
        vkBindImageMemory(device, depthImage, depthMemory, 0);

        VkImageViewCreateInfo divInfo{};
        divInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        divInfo.image = depthImage;
        divInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        divInfo.format = depthFormat;
        divInfo.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};
        if (vkCreateImageView(device, &divInfo, nullptr, &depthImageView) != VK_SUCCESS) return false;

        VkAttachmentDescription colorAtt{};
        colorAtt.format = swapchainFormat;
        colorAtt.samples = VK_SAMPLE_COUNT_1_BIT;
        colorAtt.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        colorAtt.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        colorAtt.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        colorAtt.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

        VkAttachmentDescription depthAtt{};
        depthAtt.format = depthFormat;
        depthAtt.samples = VK_SAMPLE_COUNT_1_BIT;
        depthAtt.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        depthAtt.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        depthAtt.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        depthAtt.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

        VkAttachmentReference colorRef{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        VkAttachmentReference depthRef{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
        VkSubpassDescription subpass{};
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = 1;
        subpass.pColorAttachments = &colorRef;
        subpass.pDepthStencilAttachment = &depthRef;

        std::array<VkAttachmentDescription, 2> atts = {colorAtt, depthAtt};
        VkRenderPassCreateInfo rpInfo{};
        rpInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
        rpInfo.attachmentCount = static_cast<std::uint32_t>(atts.size());
        rpInfo.pAttachments = atts.data();
        rpInfo.subpassCount = 1;
        rpInfo.pSubpasses = &subpass;
        if (vkCreateRenderPass(device, &rpInfo, nullptr, &renderPass) != VK_SUCCESS) return false;

        framebuffers.resize(imgCount);
        for (std::size_t i = 0; i < imgCount; ++i) {
            std::array<VkImageView, 2> fbAtts = {swapchainImageViews[i], depthImageView};
            VkFramebufferCreateInfo fbInfo{};
            fbInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
            fbInfo.renderPass = renderPass;
            fbInfo.attachmentCount = static_cast<std::uint32_t>(fbAtts.size());
            fbInfo.pAttachments = fbAtts.data();
            fbInfo.width = swapchainExtent.width;
            fbInfo.height = swapchainExtent.height;
            fbInfo.layers = 1;
            if (vkCreateFramebuffer(device, &fbInfo, nullptr, &framebuffers[i]) != VK_SUCCESS) return false;
        }
        return true;
    }

    void destroySwapchainResources() {
        if (device == VK_NULL_HANDLE) return;
        if (graphicsPipeline != VK_NULL_HANDLE) { vkDestroyPipeline(device, graphicsPipeline, nullptr); graphicsPipeline = VK_NULL_HANDLE; }
        if (pipelineLayout != VK_NULL_HANDLE) { vkDestroyPipelineLayout(device, pipelineLayout, nullptr); pipelineLayout = VK_NULL_HANDLE; }
        for (auto fb : framebuffers) vkDestroyFramebuffer(device, fb, nullptr);
        framebuffers.clear();
        if (renderPass != VK_NULL_HANDLE) { vkDestroyRenderPass(device, renderPass, nullptr); renderPass = VK_NULL_HANDLE; }
        if (depthImageView != VK_NULL_HANDLE) { vkDestroyImageView(device, depthImageView, nullptr); depthImageView = VK_NULL_HANDLE; }
        if (depthImage != VK_NULL_HANDLE) { vkDestroyImage(device, depthImage, nullptr); depthImage = VK_NULL_HANDLE; }
        if (depthMemory != VK_NULL_HANDLE) { vkFreeMemory(device, depthMemory, nullptr); depthMemory = VK_NULL_HANDLE; }
        for (auto iv : swapchainImageViews) vkDestroyImageView(device, iv, nullptr);
        swapchainImageViews.clear();
        if (swapchain != VK_NULL_HANDLE) { vkDestroySwapchainKHR(device, swapchain, nullptr); swapchain = VK_NULL_HANDLE; }
    }
};

bool VulkanRenderer::isBackendCompiled() { return true; }

VulkanRenderer::~VulkanRenderer() { shutdown(); }

bool VulkanRenderer::initialize(const VulkanConfig& config, void* nativeSurface, std::string* outError) {
    config_ = config;
    impl_ = new Impl();

    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = config.appName.c_str();
    appInfo.applicationVersion = VK_MAKE_VERSION(1, 9, 0);
    appInfo.pEngineName = "NEXUS ENGINE";
    appInfo.engineVersion = VK_MAKE_VERSION(1, 9, 0);
    appInfo.apiVersion = VK_API_VERSION_1_2;

    std::vector<const char*> extensions;
    for (const auto& ext : config.requiredInstanceExtensions) {
        extensions.push_back(ext.c_str());
    }
#ifdef __ANDROID__
    if (nativeSurface && extensions.empty()) {
        extensions.push_back(VK_KHR_SURFACE_EXTENSION_NAME);
        extensions.push_back(VK_KHR_ANDROID_SURFACE_EXTENSION_NAME);
    }
#endif

    VkInstanceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    createInfo.pApplicationInfo = &appInfo;
    createInfo.enabledExtensionCount = static_cast<std::uint32_t>(extensions.size());
    createInfo.ppEnabledExtensionNames = extensions.empty() ? nullptr : extensions.data();

    const char* validationLayers[] = {"VK_LAYER_KHRONOS_validation"};
    if (config.enableValidation) {
        createInfo.enabledLayerCount = 1;
        createInfo.ppEnabledLayerNames = validationLayers;
    }

    if (vkCreateInstance(&createInfo, nullptr, &impl_->instance) != VK_SUCCESS) {
        if (outError) *outError = "vkCreateInstance failed.";
        shutdown();
        return false;
    }

    if (config.createSurfaceFn) {
        if (!config.createSurfaceFn(impl_->instance, &impl_->surface)) {
            if (outError) *outError = "Desktop Vulkan surface creation failed.";
            shutdown();
            return false;
        }
    }
#ifdef __ANDROID__
    else if (nativeSurface) {
        VkAndroidSurfaceCreateInfoKHR surfInfo{};
        surfInfo.sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR;
        surfInfo.window = reinterpret_cast<ANativeWindow*>(nativeSurface);
        if (vkCreateAndroidSurfaceKHR(impl_->instance, &surfInfo, nullptr, &impl_->surface) != VK_SUCCESS) {
            if (outError) *outError = "vkCreateAndroidSurfaceKHR failed.";
            shutdown();
            return false;
        }
    }
#else
    else {
        (void)nativeSurface;
    }
#endif

    std::uint32_t deviceCount = 0;
    vkEnumeratePhysicalDevices(impl_->instance, &deviceCount, nullptr);
    if (deviceCount == 0) {
        if (outError) *outError = "No Vulkan physical devices found.";
        shutdown();
        return false;
    }
    std::vector<VkPhysicalDevice> devices(deviceCount);
    vkEnumeratePhysicalDevices(impl_->instance, &deviceCount, devices.data());
    impl_->physicalDevice = devices[0];

    VkPhysicalDeviceProperties props{};
    vkGetPhysicalDeviceProperties(impl_->physicalDevice, &props);
    deviceName_ = props.deviceName;

    std::uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(impl_->physicalDevice, &queueFamilyCount, nullptr);
    std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(impl_->physicalDevice, &queueFamilyCount, queueFamilies.data());

    bool foundQueue = false;
    for (std::uint32_t i = 0; i < queueFamilyCount; ++i) {
        if (queueFamilies[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
            impl_->graphicsQueueFamily = i;
            impl_->presentQueueFamily = i;
            foundQueue = true;
            break;
        }
    }
    if (!foundQueue) {
        if (outError) *outError = "No Vulkan graphics queue family found.";
        shutdown();
        return false;
    }

    float priority = 1.0f;
    VkDeviceQueueCreateInfo queueInfo{};
    queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueInfo.queueFamilyIndex = impl_->graphicsQueueFamily;
    queueInfo.queueCount = 1;
    queueInfo.pQueuePriorities = &priority;

    const char* deviceExts[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    VkDeviceCreateInfo devInfo{};
    devInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    devInfo.queueCreateInfoCount = 1;
    devInfo.pQueueCreateInfos = &queueInfo;
    if (impl_->surface != VK_NULL_HANDLE) {
        devInfo.enabledExtensionCount = 1;
        devInfo.ppEnabledExtensionNames = deviceExts;
    }

    if (vkCreateDevice(impl_->physicalDevice, &devInfo, nullptr, &impl_->device) != VK_SUCCESS) {
        if (outError) *outError = "vkCreateDevice failed.";
        shutdown();
        return false;
    }

    vkGetDeviceQueue(impl_->device, impl_->graphicsQueueFamily, 0, &impl_->graphicsQueue);
    vkGetDeviceQueue(impl_->device, impl_->presentQueueFamily, 0, &impl_->presentQueue);

    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.queueFamilyIndex = impl_->graphicsQueueFamily;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    if (vkCreateCommandPool(impl_->device, &poolInfo, nullptr, &impl_->commandPool) != VK_SUCCESS) {
        if (outError) *outError = "vkCreateCommandPool failed.";
        shutdown();
        return false;
    }

    VkSemaphoreCreateInfo semInfo{};
    semInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    vkCreateSemaphore(impl_->device, &semInfo, nullptr, &impl_->imageAvailable);
    vkCreateSemaphore(impl_->device, &semInfo, nullptr, &impl_->renderFinished);
    vkCreateFence(impl_->device, &fenceInfo, nullptr, &impl_->inFlightFence);

    if (!impl_->createDescriptorsAndUniforms()) {
        if (outError) *outError = "Failed to create Vulkan descriptor sets/uniform buffer.";
        shutdown();
        return false;
    }

    if (!impl_->createSwapchainResources(config.width, config.height)) {
        if (outError) *outError = "Failed to create Vulkan swapchain/depth/renderpass resources.";
        shutdown();
        return false;
    }

    auto vertCode = readBinaryFile(config.vertShaderSpv);
    auto fragCode = readBinaryFile(config.fragShaderSpv);
    if (!vertCode.empty() && !fragCode.empty()) {
        VkShaderModuleCreateInfo vmInfo{};
        vmInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        vmInfo.codeSize = vertCode.size();
        vmInfo.pCode = reinterpret_cast<const std::uint32_t*>(vertCode.data());
        vkCreateShaderModule(impl_->device, &vmInfo, nullptr, &impl_->vertModule);

        VkShaderModuleCreateInfo fmInfo{};
        fmInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        fmInfo.codeSize = fragCode.size();
        fmInfo.pCode = reinterpret_cast<const std::uint32_t*>(fragCode.data());
        vkCreateShaderModule(impl_->device, &fmInfo, nullptr, &impl_->fragModule);
    }

    if (!impl_->createGraphicsPipeline()) {
        if (outError) *outError = "Failed to create Vulkan graphics pipeline.";
        shutdown();
        return false;
    }

    // Pre-upload built-in procedural meshes for Santa Bruma scene rendering
    impl_->uploadMesh("cube", Mesh::createCube(2.0f));
    impl_->uploadMesh("sphere", Mesh::createSphere(1.0f, 10, 14));
    impl_->uploadMesh("tree", Mesh::createTree());
    impl_->uploadMesh("rock", Mesh::createRock(0.8f));
    impl_->uploadMesh("house", Mesh::createHouse());
    impl_->uploadMesh("humanoid", Mesh::createHumanoid(1.8f));

    impl_->commandBuffers.resize(1);
    VkCommandBufferAllocateInfo cbAlloc{};
    cbAlloc.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    cbAlloc.commandPool = impl_->commandPool;
    cbAlloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cbAlloc.commandBufferCount = 1;
    vkAllocateCommandBuffers(impl_->device, &cbAlloc, impl_->commandBuffers.data());

    initialized_ = true;
    Logger::instance().info("Vulkan", "Initialized Vulkan device: " + deviceName_);
    return true;
}

bool VulkanRenderer::uploadMesh(const std::string& key, const Mesh& mesh) {
    if (!initialized_ || !impl_) return false;
    return impl_->uploadMesh(key, mesh);
}

bool VulkanRenderer::drawFrame(const Scene& scene, const Camera& camera, std::string* outError) {
    if (!initialized_ || !impl_) {
        if (outError) *outError = "VulkanRenderer is not initialized.";
        return false;
    }
    if (impl_->swapchain == VK_NULL_HANDLE) {
        return true;
    }

    vkWaitForFences(impl_->device, 1, &impl_->inFlightFence, VK_TRUE, UINT64_MAX);
    std::uint32_t imageIndex = 0;
    VkResult acq = vkAcquireNextImageKHR(impl_->device, impl_->swapchain, UINT64_MAX,
                                         impl_->imageAvailable, VK_NULL_HANDLE, &imageIndex);
    if (acq == VK_ERROR_OUT_OF_DATE_KHR) {
        resize(config_.width, config_.height);
        return true;
    }
    if (acq != VK_SUCCESS && acq != VK_SUBOPTIMAL_KHR) {
        if (outError) *outError = "vkAcquireNextImageKHR failed.";
        return false;
    }
    vkResetFences(impl_->device, 1, &impl_->inFlightFence);

    // Update CameraUBO (night Santa Bruma lighting defaults)
    const float aspect = static_cast<float>(impl_->swapchainExtent.width) /
                         static_cast<float>(std::max(1u, impl_->swapchainExtent.height));
    CameraUBO ubo{};
    ubo.view = camera.viewMatrix();
    ubo.proj = camera.projectionMatrix(aspect);
    ubo.cameraPos = camera.position;
    ubo.fogDensity = 0.024f;
    ubo.sunDirection = {-0.35f, -0.55f, -0.45f};
    ubo.sunIntensity = 0.65f;
    ubo.sunColor = {0.55f, 0.68f, 1.0f};
    ubo.fogColor = {0.05f, 0.07f, 0.14f};
    ubo.pointLightCount = 1;
    ubo.pointLights[0] = {{2.0f, 1.2f, -0.6f}, 16.0f, {1.0f, 0.72f, 0.32f}, 11.0f};
    if (impl_->uniformMapped) {
        std::memcpy(impl_->uniformMapped, &ubo, sizeof(ubo));
    }

    VkCommandBuffer cb = impl_->commandBuffers[0];
    vkResetCommandBuffer(cb, 0);
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    vkBeginCommandBuffer(cb, &beginInfo);

    std::array<VkClearValue, 2> clears{};
    clears[0].color = {{0.02f, 0.04f, 0.10f, 1.0f}};
    clears[1].depthStencil = {1.0f, 0};

    VkRenderPassBeginInfo rpBegin{};
    rpBegin.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rpBegin.renderPass = impl_->renderPass;
    rpBegin.framebuffer = impl_->framebuffers[imageIndex];
    rpBegin.renderArea.offset = {0, 0};
    rpBegin.renderArea.extent = impl_->swapchainExtent;
    rpBegin.clearValueCount = static_cast<std::uint32_t>(clears.size());
    rpBegin.pClearValues = clears.data();

    vkCmdBeginRenderPass(cb, &rpBegin, VK_SUBPASS_CONTENTS_INLINE);
    if (impl_->graphicsPipeline != VK_NULL_HANDLE) {
        VkViewport vp{};
        vp.width = static_cast<float>(impl_->swapchainExtent.width);
        vp.height = static_cast<float>(impl_->swapchainExtent.height);
        vp.minDepth = 0.0f;
        vp.maxDepth = 1.0f;
        VkRect2D scissor{{0, 0}, impl_->swapchainExtent};
        vkCmdSetViewport(cb, 0, 1, &vp);
        vkCmdSetScissor(cb, 0, 1, &scissor);

        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, impl_->graphicsPipeline);
        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, impl_->pipelineLayout,
                                0, 1, &impl_->descriptorSet, 0, nullptr);

        auto drawOne = [&](const GpuMesh& gm, const Mat4& model, const Vec3& albedo, float metallic, float roughness) {
            VkBuffer vbs[] = {gm.vertexBuffer};
            VkDeviceSize offsets[] = {0};
            vkCmdBindVertexBuffers(cb, 0, 1, vbs, offsets);
            vkCmdBindIndexBuffer(cb, gm.indexBuffer, 0, VK_INDEX_TYPE_UINT32);
            DrawPushConstants pc{};
            pc.model = model;
            pc.albedo = albedo;
            pc.metallic = metallic;
            pc.roughness = roughness;
            vkCmdPushConstants(cb, impl_->pipelineLayout,
                               VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                               0, sizeof(DrawPushConstants), &pc);
            vkCmdDrawIndexed(cb, gm.indexCount, 1, 0, 0, 0);
        };

        if (auto it = impl_->gpuMeshes.find("terrain"); it != impl_->gpuMeshes.end()) {
            drawOne(it->second, Mat4::identity(), {0.26f, 0.48f, 0.24f}, 0.0f, 0.92f);
        }

        for (const auto& e : scene.entities()) {
            if (!e.active) continue;
            std::string key = e.meshName;
            if (key == "character" || key == "player") key = "humanoid";
            auto it = impl_->gpuMeshes.find(key);
            if (it == impl_->gpuMeshes.end()) it = impl_->gpuMeshes.find("cube");
            if (it == impl_->gpuMeshes.end()) continue;
            drawOne(it->second, e.transform.toMatrix(), e.material.albedo, e.material.metallic, e.material.roughness);
        }
    }
    vkCmdEndRenderPass(cb);
    vkEndCommandBuffer(cb);

    VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.waitSemaphoreCount = 1;
    submitInfo.pWaitSemaphores = &impl_->imageAvailable;
    submitInfo.pWaitDstStageMask = &waitStage;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &cb;
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = &impl_->renderFinished;
    vkQueueSubmit(impl_->graphicsQueue, 1, &submitInfo, impl_->inFlightFence);

    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = &impl_->renderFinished;
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = &impl_->swapchain;
    presentInfo.pImageIndices = &imageIndex;
    vkQueuePresentKHR(impl_->presentQueue, &presentInfo);
    return true;
}

void VulkanRenderer::resize(std::uint32_t width, std::uint32_t height) {
    config_.width = width;
    config_.height = height;
    if (impl_ && impl_->device != VK_NULL_HANDLE && impl_->surface != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(impl_->device);
        impl_->destroySwapchainResources();
        impl_->createSwapchainResources(width, height);
        impl_->createGraphicsPipeline();
    }
}

void VulkanRenderer::shutdown() {
    if (!impl_) return;
    if (impl_->device != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(impl_->device);
        for (auto& [k, gm] : impl_->gpuMeshes) {
            (void)k;
            impl_->destroyGpuMesh(gm);
        }
        impl_->gpuMeshes.clear();
        impl_->destroySwapchainResources();
        if (impl_->uniformMapped) {
            vkUnmapMemory(impl_->device, impl_->uniformMemory);
            impl_->uniformMapped = nullptr;
        }
        if (impl_->uniformBuffer != VK_NULL_HANDLE) vkDestroyBuffer(impl_->device, impl_->uniformBuffer, nullptr);
        if (impl_->uniformMemory != VK_NULL_HANDLE) vkFreeMemory(impl_->device, impl_->uniformMemory, nullptr);
        if (impl_->descriptorPool != VK_NULL_HANDLE) vkDestroyDescriptorPool(impl_->device, impl_->descriptorPool, nullptr);
        if (impl_->descriptorSetLayout != VK_NULL_HANDLE) vkDestroyDescriptorSetLayout(impl_->device, impl_->descriptorSetLayout, nullptr);
        if (impl_->vertModule != VK_NULL_HANDLE) vkDestroyShaderModule(impl_->device, impl_->vertModule, nullptr);
        if (impl_->fragModule != VK_NULL_HANDLE) vkDestroyShaderModule(impl_->device, impl_->fragModule, nullptr);
        if (impl_->imageAvailable != VK_NULL_HANDLE) vkDestroySemaphore(impl_->device, impl_->imageAvailable, nullptr);
        if (impl_->renderFinished != VK_NULL_HANDLE) vkDestroySemaphore(impl_->device, impl_->renderFinished, nullptr);
        if (impl_->inFlightFence != VK_NULL_HANDLE) vkDestroyFence(impl_->device, impl_->inFlightFence, nullptr);
        if (impl_->commandPool != VK_NULL_HANDLE) vkDestroyCommandPool(impl_->device, impl_->commandPool, nullptr);
        vkDestroyDevice(impl_->device, nullptr);
    }
    if (impl_->surface != VK_NULL_HANDLE) vkDestroySurfaceKHR(impl_->instance, impl_->surface, nullptr);
    if (impl_->instance != VK_NULL_HANDLE) vkDestroyInstance(impl_->instance, nullptr);
    delete impl_;
    impl_ = nullptr;
    initialized_ = false;
    deviceName_ = "none";
}

#else

struct VulkanRenderer::Impl {};

bool VulkanRenderer::isBackendCompiled() { return false; }

VulkanRenderer::~VulkanRenderer() = default;

bool VulkanRenderer::initialize(const VulkanConfig& config, void* /*nativeSurface*/, std::string* outError) {
    config_ = config;
    initialized_ = false;
    if (outError) {
        *outError = "Built without Vulkan SDK headers (NEXUS_ENABLE_VULKAN=OFF). "
                    "Use SoftwarePreview for headless verification or build with Vulkan SDK.";
    }
    return false;
}

bool VulkanRenderer::uploadMesh(const std::string& /*key*/, const Mesh& /*mesh*/) {
    return false;
}

bool VulkanRenderer::drawFrame(const Scene& /*scene*/, const Camera& /*camera*/, std::string* outError) {
    if (outError) *outError = "Vulkan backend not compiled in this build.";
    return false;
}

void VulkanRenderer::resize(std::uint32_t width, std::uint32_t height) {
    config_.width = width;
    config_.height = height;
}

void VulkanRenderer::shutdown() {
    initialized_ = false;
}

#endif

} // namespace nexus
