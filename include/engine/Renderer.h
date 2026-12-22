#pragma once

#include <vulkan/vulkan.h>

#include <GLFW/glfw3.h>

#include <array>
#include <atomic>
#include <string>
#include <vector>
#include <iostream>
#include <memory>
#include <optional>
#include <utility>
#include <chrono>
#include <span>
#include <unordered_map>
#include <functional>

namespace engine {
    struct GraphicsShader;
    struct ComputeShader;
    struct PassInfo;
    struct RenderNode;
    struct Texture;
    class UIObject;
    namespace profiler {
        class Profiler;
    };

    class Renderer {
    public:
        Renderer(const std::string& windowTitle);
        ~Renderer();
        void run();

        void registerEntityManager(class EntityManager* entityManager) { this->entityManager = entityManager; }
        void registerInputManager(class InputManager* inputManager) { this->inputManager = inputManager; }
        void registerUIManager(class UIManager* uiManager) { this->uiManager = uiManager; }
        void registerTextureManager(class TextureManager* textureManager) { this->textureManager = textureManager; }
        void registerShaderManager(class ShaderManager* shaderManager) { this->shaderManager = shaderManager; }
        void registerSceneManager(class SceneManager* sceneManager) { this->sceneManager = sceneManager; }
        void registerModelManager(class ModelManager* modelManager) { this->modelManager = modelManager; }
        void registerParticleManager(class ParticleManager* particleManager) { this->particleManager = particleManager; }
        void registerAudioManager(class AudioManager* audioManager) { this->audioManager = audioManager; }
        void registerSettingsManager(class SettingsManager* settingsManager) { this->settingsManager = settingsManager; }
        void registerVolumetricManager(class VolumetricManager* volumetricManager) { this->volumetricManager = volumetricManager; }
        void registerLightManager(class LightManager* lightManager) { this->lightManager = lightManager; }
        void registerIrradianceManager(class IrradianceManager* irradianceManager) { this->irradianceManager = irradianceManager; }
        #ifdef RIND_PROFILER
        void registerProfiler(class profiler::Profiler* profiler) { this->profiler = profiler; }
        #endif

        class EntityManager* getEntityManager() { return entityManager; }
        class InputManager* getInputManager() { return inputManager; }
        class UIManager* getUIManager() { return uiManager; }
        class TextureManager* getTextureManager() { return textureManager; }
        class ShaderManager* getShaderManager() { return shaderManager; }
        class SceneManager* getSceneManager() { return sceneManager; }
        class ModelManager* getModelManager() { return modelManager; }
        class ParticleManager* getParticleManager() { return particleManager; }
        class AudioManager* getAudioManager() { return audioManager; }
        class SettingsManager* getSettingsManager() { return settingsManager; }
        class VolumetricManager* getVolumetricManager() { return volumetricManager; }
        class LightManager* getLightManager() { return lightManager; }
        class IrradianceManager* getIrradianceManager() { return irradianceManager; }
        class profiler::Profiler* getProfiler() { return profiler; }

        void toggleLockCursor(bool lock);
        bool isPaused() const { return paused; }
        void setPaused(bool paused) { this->paused = paused; }

        void setOnFrameBegin(std::function<void()> callback) { onFrameBegin = std::move(callback); }

        std::pair<VkBuffer, VkDeviceMemory> createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties);
        std::pair<VkImage, VkDeviceMemory> createImage(
            uint32_t width,
            uint32_t height,
            uint32_t mipLevels,
            VkSampleCountFlagBits samples,
            VkFormat format,
            VkImageTiling tiling,
            VkImageUsageFlags usage,
            VkMemoryPropertyFlags properties,
            uint32_t arrayLayers,
            VkImageCreateFlags flags = 0
        );
        VkResult tryCreateImage(
            uint32_t width,
            uint32_t height,
            uint32_t mipLevels,
            VkSampleCountFlagBits samples,
            VkFormat format,
            VkImageTiling tiling,
            VkImageUsageFlags usage,
            VkMemoryPropertyFlags properties,
            uint32_t arrayLayers,
            VkImageCreateFlags flags,
            VkImage& outImage,
            VkDeviceMemory& outMemory
        );
        VkImageView createImageView(
            VkImage image,
            VkFormat format,
            VkImageAspectFlags aspectFlags = VK_IMAGE_ASPECT_COLOR_BIT,
            uint32_t mipLevels = 1,
            VkImageViewType viewType = VK_IMAGE_VIEW_TYPE_2D,
            uint32_t layerCount = 1
        );
        void transitionImageLayout(
            VkImage image,
            VkFormat format,
            VkImageLayout oldLayout,
            VkImageLayout newLayout,
            uint32_t mipLevels,
            uint32_t layerCount = 1
        );
        void transitionImageLayoutInline(
            VkCommandBuffer commandBuffer,
            VkImage image,
            VkFormat format,
            VkImageLayout oldLayout,
            VkImageLayout newLayout,
            uint32_t mipLevels,
            uint32_t layerCount = 1
        );
        void copyBufferToImage(
            VkBuffer buffer,
            VkImage image,
            uint32_t width,
            uint32_t height,
            uint32_t layerCount = 1
        );
        void copyDataToBuffer(
            void* data,
            VkDeviceSize size,
            VkBuffer buffer
        );
        VkSampler createTextureSampler(
            VkFilter magFilter,
            VkFilter minFilter,
            VkSamplerMipmapMode mipmapMode,
            VkSamplerAddressMode addressModeU,
            VkSamplerAddressMode addressModeV,
            VkSamplerAddressMode addressModeW,
            float mipLodBias,
            VkBool32 anisotropyEnable,
            float maxAnisotropy,
            VkBool32 compareEnable,
            VkCompareOp compareOp,
            float minLod,
            float maxLod,
            VkBorderColor borderColor,
            VkBool32 unnormalizedCoordinates
        );
        std::pair<VkImage, VkDeviceMemory> createImageFromPixels(
            void* pixels,
            VkDeviceSize pixelSize,
            uint32_t width,
            uint32_t height,
            uint32_t mipLevels,
            VkSampleCountFlagBits samples,
            VkFormat format,
            VkImageTiling tiling,
            VkImageUsageFlags usage,
            VkMemoryPropertyFlags properties,
            uint32_t arrayLayers,
            VkImageCreateFlags flags
        );
        void generateMipmaps(
            VkImage image,
            VkFormat format,
            uint32_t width,
            uint32_t height,
            uint32_t mipLevels,
            uint32_t layerCount = 1
        );
        bool formatSupportsLinearBlit(VkFormat format);

        void ensureFallbackShadowCubeTexture();
        void ensureFallback2DTexture();
        void refreshDescriptorSets();
        void resetPostProcessDescriptorPools();
        void resetPerObjectDescriptorPools();
        void deferCreatePostProcessDescriptorSets() { pendingCreatePostProcessDescriptorSets = true; }
        void createPostProcessDescriptorSets();
        void createComputeDescriptorSets();
        void waitForInFlightFrames();
        void dispatchComputePass(VkCommandBuffer commandBuffer, RenderNode& node);
        VkImageView getPassImageView(const std::string& shaderName, const std::string& attachmentName);

        VkDevice getDevice() const { return device; }
        uint32_t getFramesInFlight() const { return MAX_FRAMES_IN_FLIGHT; }
        VkExtent2D getSwapChainExtent() const { return swapChainExtent; }
        VkExtent2D getRenderExtent() const;
        float getUIScale() const;
        GLFWwindow* getWindow() const { return window; }
        std::pair<VkBuffer, VkBuffer> getUIBuffers() const { return { uiVertexBuffer, uiIndexBuffer }; }
        UIObject* getHoveredObject() const { return hoveredObject; }
        size_t getMaxFramesInFlight() const { return MAX_FRAMES_IN_FLIGHT; }
        std::chrono::steady_clock::time_point getLastFPSUpdateTime() const { return lastFPSUpdateTime; }
        void setLastFPSUpdateTime(std::chrono::steady_clock::time_point newTime) { lastFPSUpdateTime = newTime; }
        uint32_t getFPSFrameCount() const { return fpsFrameCount; }
        void setFPSFrameCount(uint32_t count) { fpsFrameCount = count; }
        VkSampler getMainTextureSampler() const { return mainTextureSampler; }
        VkSampler getNearestSampler() const { return nearestSampler; }
        VkSampler getLinearClampSampler() const { return linearClampSampler; }
        uint32_t getCurrentFrameIndex() const { return currentFrame; }
        void setHoveredObject(UIObject* obj) { hoveredObject = obj; }
        UIObject* getActiveSlider() const { return activeSlider; }
        void setActiveSlider(UIObject* slider) { activeSlider = slider; }
        PFN_vkCmdBeginRendering getFpCmdBeginRendering() const { return fpCmdBeginRendering; }
        PFN_vkCmdEndRendering getFpCmdEndRendering() const { return fpCmdEndRendering; }
        #ifdef RIND_PROFILER
        PFN_vkGetCalibratedTimestampsKHR getFpGetCalibratedTimestamps() const { return fpGetCalibratedTimestamps; }
        #endif
        float getDeltaTime() const { return deltaTime; }
        class TextObject* getFPSCounter() const { return fpsCounter; }
        void setFPSCounter(class TextObject* fpsCounter) { this->fpsCounter = fpsCounter; }
        void requestShadowMapRecreation() { shadowMapRecreationPending = true; }

        void recreateSwapChain();
        void requestScreenModeApply() { pendingScreenModeApply = true; }
        void postTask(std::function<void()> task);

        float getFadeAmount() const { return fadeAmount; }
        struct HdrState {
            bool enabled = false;
            bool isPQ = false; // false = scRGB linear
            float displayMaxNits = 1000.0f;
            float paperWhiteNits = 203.0f;
        };
        HdrState hdrState{};
        bool hdrSupported = false;
        static constexpr size_t MAX_FRAMES_IN_FLIGHT = 2;

        const HdrState& getHdrState() const { return hdrState; }
        void setHdrPaperWhiteNits(float nits) { hdrState.paperWhiteNits = nits; }
        bool isHdrSupported() const { return hdrSupported; }

    private:
        enum class FadeState { Idle, FadingOut, FadingIn };
        FadeState fadeState = FadeState::FadingIn;
        float fadeAmount = 1.0f;
        float fadeLastTime = 0.0f;
        static constexpr float fadeDurationSeconds = 0.08f;
        void updateFade();

        uint32_t currentFrame = 0;
        const std::vector<const char*> validationLayers = {
            "VK_LAYER_KHRONOS_validation"
        };
        std::vector<const char*> deviceExtensions = {
            VK_KHR_SWAPCHAIN_EXTENSION_NAME
        #ifdef __APPLE__
            , "VK_KHR_portability_subset"
        #endif
        };
        #ifdef NDEBUG
            const bool enableValidationLayers = false;
        #else
            const bool enableValidationLayers = true;
        #endif

        void initWindow();
        void initVulkan();
        void mainLoop();
        void cleanup();

        const int WIDTH = 800;
        const int HEIGHT = 600;
        std::string windowTitle;
        GLFWwindow* window;
        VkInstance instance;
        VkDevice device;
        VkDebugUtilsMessengerEXT debugMessenger;
        VkPhysicalDevice physicalDevice;
        VkSurfaceKHR surface;
        bool framebufferResized = false;
        int windowedPosX = 100, windowedPosY = 100;
        int windowedWidth = 800, windowedHeight = 600;
        uint32_t currentScreenMode = 0;
        bool pendingScreenModeApply = false;
        uint32_t lastNonFullscreenMode = 0;
        bool pendingCreatePostProcessDescriptorSets = false;
        void toggleFullscreen();

        PFN_vkCmdBeginRendering fpCmdBeginRendering = nullptr;
        PFN_vkCmdEndRendering fpCmdEndRendering = nullptr;
        #ifdef RIND_PROFILER
        PFN_vkGetPhysicalDeviceCalibrateableTimeDomainsKHR fpGetPhysicalDeviceCalibrateableTimeDomains = nullptr;
        PFN_vkGetCalibratedTimestampsKHR fpGetCalibratedTimestamps = nullptr;
        #endif

        float deltaTime = 0.0f;
        double lastFrameTime = 0.0f;
        float uiScale = 1.0f;

        bool paused = false;

        std::function<void()> onFrameBegin;

        bool shadowMapRecreationPending = false;

        VkQueue graphicsQueue = VK_NULL_HANDLE;
        VkQueue computeQueue = VK_NULL_HANDLE;
        VkQueue presentQueue = VK_NULL_HANDLE;
        bool hasAsyncComputeQueue = false;
        VkSwapchainKHR swapChain;
        std::vector<VkImage> swapChainImages;
        std::vector<VkImageLayout> swapChainImageLayouts;
        VkFormat swapChainImageFormat;
        VkExtent2D swapChainExtent;
        std::vector<VkImageView> swapChainImageViews;
        std::vector<std::shared_ptr<PassInfo>> managedRenderPasses;
        std::vector<VkCommandBuffer> frameSubmissionCommandBuffers;
        std::vector<VkSemaphore> frameWaitSemaphores;
        std::vector<VkPipelineStageFlags> frameWaitStages;
        std::vector<VkSemaphore> frameSignalSemaphores;
        std::vector<VkImageMemoryBarrier2> recordPreBarriers;
        std::vector<VkImageMemoryBarrier2> recordPostBarriers;
        std::vector<VkImageMemoryBarrier> recordLegacyBarriers;
        VkCommandPool commandPool = VK_NULL_HANDLE;
        VkCommandPool computeCommandPool = VK_NULL_HANDLE;
        VkSampler mainTextureSampler;
        VkSampler nearestSampler;
        VkSampler linearClampSampler;
        class TextObject* fpsCounter = nullptr;
        std::chrono::steady_clock::time_point lastFPSUpdateTime = std::chrono::steady_clock::now();
        uint32_t fpsFrameCount = 0;
        uint32_t fpsLimit = 0;

        // posted tasks from other threads, from main thread should use onFrameBegin callback instead
        static constexpr size_t kMaxPostedTasks = 8;
        enum class PostedTaskFlag : uint8_t {
            Empty = 0,
            Writing = 1,
            Ready = 2
        };
        std::array<std::atomic<PostedTaskFlag>, kMaxPostedTasks> postedTaskFlags{};
        std::array<std::function<void()>, kMaxPostedTasks> postedTaskRing{};
        void processPostedTasks();

        VkBuffer uiVertexBuffer;
        VkDeviceMemory uiVertexBufferMemory;
        VkBuffer uiIndexBuffer;
        VkDeviceMemory uiIndexBufferMemory;

        std::vector<VkFence> inFlightFences;
        std::vector<VkFence> inFlightComputeFences;
        std::vector<VkSemaphore> imageAvailableSemaphores;
        std::vector<VkSemaphore> renderFinishedSemaphores;
        std::vector<VkCommandBuffer> commandBuffers;
        std::vector<std::vector<VkCommandBuffer>> graphicsSegmentCommandBuffers;
        std::vector<std::vector<VkCommandBuffer>> computeSegmentCommandBuffers;
        std::vector<std::vector<VkSemaphore>> crossQueueSegmentSemaphores;

        enum class NodeQueueClass {
            Graphics,
            Compute
        };
        struct CrossQueueEdge {
            size_t fromSubmission = 0;
            size_t toSubmission = 0;
        };
        struct RenderSubmitNode {
            size_t nodeIdx = 0;
            NodeQueueClass queueClass = NodeQueueClass::Graphics;
            std::vector<size_t> dependencySubmissions;
            std::vector<size_t> incomingCrossQueueEdges;
            std::vector<size_t> outgoingCrossQueueEdges;
        };
        struct RenderSubmitGraph {
            std::vector<RenderSubmitNode> submissions;
            std::vector<CrossQueueEdge> crossQueueEdges;
            std::vector<size_t> submissionOrder;
            uint32_t graphicsSubmissionCount = 0;
            uint32_t computeSubmissionCount = 0;
            size_t imageAvailableWaitOrderPos = 0;
            bool valid = false;
        };
        RenderSubmitGraph renderSubmitGraph;
        std::vector<std::vector<VkPipelineStageFlags2>> renderNodeAttachmentReadStages;

        class EntityManager* entityManager;
        class InputManager* inputManager;
        class UIManager* uiManager;
        class TextureManager* textureManager;
        class ShaderManager* shaderManager;
        class SceneManager* sceneManager;
        class ModelManager* modelManager;
        class ParticleManager* particleManager;
        class AudioManager* audioManager;
        class SettingsManager* settingsManager;
        class VolumetricManager* volumetricManager;
        class LightManager* lightManager;
        class IrradianceManager* irradianceManager;
        class profiler::Profiler* profiler = nullptr; // registered in debug builds

        UIObject* hoveredObject = nullptr;
        UIObject* activeSlider = nullptr; // keeps updating while held
        bool clicking = false;
        bool ignoreMouseUntilRelease = false;

        void createInstance();
        void setupDebugMessenger();
        void createSurface();
        void pickPhysicalDevice();
        void createLogicalDevice();
        void applyScreenMode();
        void createSwapChain(VkSwapchainKHR oldSwapchain);
        void createImageViews();
        void createAttachmentResources();
        void destroyAttachmentResources();
        bool isConditionalPassEnabled(const PassInfo& pass);
        bool isConditionalAttachmentDisabled(const std::string& shaderName);
        void createCommandPool();
        void createMainTextureSampler();
        void createNearestSampler();
        void createLinearClampSampler();
        void createCommandBuffers();
        void createSyncObjects();
        void createPresentSemaphores();
        void createQuadResources();
        void buildRenderSubmitGraph();
        void buildRenderAttachmentReadStages();

        void drawFrame();

        VkCommandBuffer beginSingleTimeCommands();
        void endSingleTimeCommands(VkCommandBuffer commandBuffer);
        void recordCommandBuffer(
            VkCommandBuffer commandBuffer,
            uint32_t imageIndex,
            std::span<const size_t> nodeOrder = {},
            NodeQueueClass queueClass = NodeQueueClass::Graphics
        );

        void draw2DPass(VkCommandBuffer commandBuffer, RenderNode& node);

        std::vector<const char*> getRequiredExtensions();
        bool checkValidationLayerSupport();
        uint32_t findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties);
        VkResult createDebugUtilsMessengerEXT(VkInstance instance, const VkDebugUtilsMessengerCreateInfoEXT* pCreateInfo, const VkAllocationCallbacks* pAllocator, VkDebugUtilsMessengerEXT* pDebugMessenger);
        void destroyDebugUtilsMessengerEXT(VkInstance instance, VkDebugUtilsMessengerEXT debugMessenger, const VkAllocationCallbacks* pAllocator);
        void populateDebugMessengerCreateInfo(VkDebugUtilsMessengerCreateInfoEXT& createInfo);
        void setupGpuProfiling();

        static inline const char* getVulkanSeverityString(VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity) {
            switch (messageSeverity) {
                case VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT:
                    return "VERBOSE";
                case VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT:
                    return "INFO";
                case VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT:
                    return "WARNING";
                case VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT:
                    return "ERROR";
                default:
                    return "UNKNOWN";
            }
        }

        static VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity, VkDebugUtilsMessageTypeFlagsEXT /* messageType */, const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData, void* /* pUserData */) {
            std::cerr << "validation layer [" << getVulkanSeverityString(messageSeverity) << "] " << pCallbackData->pMessage << std::endl;
            return VK_FALSE;
        }
        struct QueueFamilyIndices {
            std::optional<uint32_t> graphicsFamily;
            std::optional<uint32_t> computeFamily;
            std::optional<uint32_t> presentFamily;
            bool isComplete() {
                return graphicsFamily.has_value() && presentFamily.has_value();
            }
        };
        struct SwapChainSupportDetails {
            VkSurfaceCapabilitiesKHR capabilities;
            std::vector<VkSurfaceFormatKHR> formats;
            std::vector<VkPresentModeKHR> presentModes;
        };

        QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device);
        bool hasStencilComponent(VkFormat format);
        bool hasDeviceExtension(VkPhysicalDevice dev, const char* extensionName);
        SwapChainSupportDetails querySwapChainSupport(VkPhysicalDevice device);
        VkSurfaceFormatKHR chooseSwapSurfaceFormat(const std::vector<VkSurfaceFormatKHR>& availableFormats);
        VkPresentModeKHR chooseSwapPresentMode(const std::vector<VkPresentModeKHR>& availablePresentModes);
        VkExtent2D chooseSwapExtent(const VkSurfaceCapabilitiesKHR& capabilities);
        int rateDeviceSuitability(VkPhysicalDevice device);

        static void processInput(GLFWwindow* window);
        static void framebufferResizeCallback(GLFWwindow* window, int width, int height);
        static void mouseMoveCallback(GLFWwindow* window, double xpos, double ypos);
    };
};
