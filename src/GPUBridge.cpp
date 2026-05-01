/*
 * GPUBridge.cpp — SDL3_GPU offscreen rendering → OpenGL texture bridge
 *
 * Selects the zero-copy Vulkan/GL shared-memory path (Linux + Vulkan SDK) or
 * falls back to a double-buffered PBO CPU readback path (macOS / no Vulkan).
 */

#include "GPUBridge.h"
#include "Umfeld.h"  // umfeld::get_window()
#include "PImage.h"
#include <SDL3/SDL.h>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <GLES2/gl2ext.h>

using namespace std::chrono;

// ── MSL animated gradient shader (shared by both paths for SDL3_GPU) ──────────

static const char* k_msl_shaders = R"msl(
#include <metal_stdlib>
using namespace metal;
struct VertOut { float4 pos [[position]]; float2 uv; };
vertex VertOut vs_main(uint vid [[vertex_id]]) {
    float2 p[3] = {float2(-1,-1), float2(3,-1), float2(-1,3)};
    float2 u[3] = {float2(0,0),   float2(2,0),  float2(0,2)};
    VertOut o; o.pos = float4(p[vid],0,1); o.uv = u[vid]; return o;
}
fragment float4 fs_main(VertOut in [[stage_in]], constant float& t [[buffer(0)]]) {
    float2 uv = clamp(in.uv, 0.0, 1.0);
    return float4(0.5+0.5*sin(t+uv.x*6.28), 0.5+0.5*sin(t*.7+uv.y*6.28),
                  0.5+0.5*sin(t*1.3+(uv.x+uv.y)*3.14), 1.0);
}
)msl";

// ── SDL3_GPU pipeline helper (used by both paths) ─────────────────────────────

void GPUBridge::init_sdl_gpu_pipeline() {
    m_sdl_device = SDL_CreateGPUDevice(
        SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_SPIRV, false, nullptr);
    if (!m_sdl_device) {
        fprintf(stderr, "[GPUBridge] SDL_CreateGPUDevice: %s\n", SDL_GetError());
        return;
    }

    SDL_GPUShaderFormat supported = SDL_GetGPUShaderFormats(m_sdl_device);
    if (!(supported & SDL_GPU_SHADERFORMAT_MSL)) return; // no pipeline, fallback uses clear

    auto make_shader = [&](SDL_GPUShaderStage stage, const char* ep, Uint32 ub) {
        SDL_GPUShaderCreateInfo info = {};
        info.code = (const Uint8*)k_msl_shaders; info.code_size = strlen(k_msl_shaders);
        info.entrypoint = ep; info.format = SDL_GPU_SHADERFORMAT_MSL;
        info.stage = stage; info.num_uniform_buffers = ub;
        return SDL_CreateGPUShader(m_sdl_device, &info);
    };
    SDL_GPUShader* vs = make_shader(SDL_GPU_SHADERSTAGE_VERTEX,   "vs_main", 0);
    SDL_GPUShader* fs = make_shader(SDL_GPU_SHADERSTAGE_FRAGMENT, "fs_main", 1);

    SDL_GPUColorTargetDescription cd = {};
    cd.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    SDL_GPUGraphicsPipelineTargetInfo ti = {};
    ti.color_target_descriptions = &cd; ti.num_color_targets = 1;
    SDL_GPUGraphicsPipelineCreateInfo pi = {};
    pi.vertex_shader = vs; pi.fragment_shader = fs;
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST; pi.target_info = ti;

    m_pipeline = SDL_CreateGPUGraphicsPipeline(m_sdl_device, &pi);
    SDL_ReleaseGPUShader(m_sdl_device, vs);
    SDL_ReleaseGPUShader(m_sdl_device, fs);
}

// ── setup_pimage ──────────────────────────────────────────────────────────────
// Called once m_gl_tex has been created (by either path).  Wires the GL texture
// into a PImage so the sketch can use image(bridge.image(), x, y, w, h).

void GPUBridge::setup_pimage() {
    m_pimage = new umfeld::PImage(m_w, m_h);
    m_pimage->texture_id       = static_cast<int>(m_gl_tex);
    m_pimage->flip_y_texcoords = true; // row-0 at top in Metal/SDL3_GPU → Y-flip for GL
}

// ── init convenience (uses umfeld::get_window()) ──────────────────────────────

void GPUBridge::init(int width, int height) {
    init(umfeld::get_window(), width, height);
}

// ═════════════════════════════════════════════════════════════════════════════
// ── Zero-copy path (Linux + Vulkan SDK) ──────────────────────────────────────
// ═════════════════════════════════════════════════════════════════════════════

#if defined(__linux__) && defined(ENABLE_ZEROCOPY)

#include <unistd.h>
#include <vector>

// GL extension function pointers for external memory/semaphore interop.
// GLAD only provides the base GL 3.3 symbols, so we load these manually.

static PFNGLCREATEMEMORYOBJECTSEXTPROC  _glCreateMemoryObjectsEXT  = nullptr;
static PFNGLDELETEMEMORYOBJECTSEXTPROC  _glDeleteMemoryObjectsEXT  = nullptr;
static PFNGLIMPORTMEMORYFDEXTPROC       _glImportMemoryFdEXT       = nullptr;
static PFNGLTEXTURESTORAGEMEM2DEXTPROC  _glTextureStorageMem2DEXT  = nullptr;
static PFNGLGENSEMAPHORESEXTPROC        _glGenSemaphoresEXT        = nullptr;
static PFNGLDELETESEMAPHORESEXTPROC     _glDeleteSemaphoresEXT     = nullptr;
static PFNGLIMPORTSEMAPHOREFDEXTPROC    _glImportSemaphoreFdEXT    = nullptr;
static PFNGLWAITSEMAPHOREEXTPROC        _glWaitSemaphoreEXT        = nullptr;
static PFNGLSIGNALSEMAPHOREEXTPROC      _glSignalSemaphoreEXT      = nullptr;

static bool load_gl_extensions() {
    _glCreateMemoryObjectsEXT = (PFNGLCREATEMEMORYOBJECTSEXTPROC) SDL_GL_GetProcAddress("glCreateMemoryObjectsEXT");
    _glDeleteMemoryObjectsEXT = (PFNGLDELETEMEMORYOBJECTSEXTPROC) SDL_GL_GetProcAddress("glDeleteMemoryObjectsEXT");
    _glImportMemoryFdEXT      = (PFNGLIMPORTMEMORYFDEXTPROC)      SDL_GL_GetProcAddress("glImportMemoryFdEXT");
    _glTextureStorageMem2DEXT = (PFNGLTEXTURESTORAGEMEM2DEXTPROC) SDL_GL_GetProcAddress("glTextureStorageMem2DEXT");
    _glGenSemaphoresEXT       = (PFNGLGENSEMAPHORESEXTPROC)       SDL_GL_GetProcAddress("glGenSemaphoresEXT");
    _glDeleteSemaphoresEXT    = (PFNGLDELETESEMAPHORESEXTPROC)    SDL_GL_GetProcAddress("glDeleteSemaphoresEXT");
    _glImportSemaphoreFdEXT   = (PFNGLIMPORTSEMAPHOREFDEXTPROC)   SDL_GL_GetProcAddress("glImportSemaphoreFdEXT");
    _glWaitSemaphoreEXT       = (PFNGLWAITSEMAPHOREEXTPROC)       SDL_GL_GetProcAddress("glWaitSemaphoreEXT");
    _glSignalSemaphoreEXT     = (PFNGLSIGNALSEMAPHOREEXTPROC)     SDL_GL_GetProcAddress("glSignalSemaphoreEXT");
    return _glCreateMemoryObjectsEXT && _glImportMemoryFdEXT &&
           _glTextureStorageMem2DEXT && _glGenSemaphoresEXT &&
           _glImportSemaphoreFdEXT   && _glWaitSemaphoreEXT && _glSignalSemaphoreEXT;
}

static uint32_t find_memory_type(VkPhysicalDevice phys, uint32_t type_bits, VkMemoryPropertyFlags props) {
    VkPhysicalDeviceMemoryProperties mem_props;
    vkGetPhysicalDeviceMemoryProperties(phys, &mem_props);
    for (uint32_t i = 0; i < mem_props.memoryTypeCount; i++) {
        if ((type_bits & (1u << i)) &&
            (mem_props.memoryTypes[i].propertyFlags & props) == props)
            return i;
    }
    fprintf(stderr, "[GPUBridge] no suitable memory type\n");
    return 0;
}

// PFN helpers (loaded manually because not all loaders expose Vk 1.1 entrypoints)
static PFN_vkGetMemoryFdKHR         pfn_vkGetMemoryFdKHR         = nullptr;
static PFN_vkGetSemaphoreFdKHR      pfn_vkGetSemaphoreFdKHR      = nullptr;
static PFN_vkImportSemaphoreFdKHR   pfn_vkImportSemaphoreFdKHR   = nullptr;

bool GPUBridge::init_vulkan() {
    // ── Instance ──────────────────────────────────────────────────────────
    const char* inst_exts[] = {
        VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME,
        VK_KHR_EXTERNAL_MEMORY_CAPABILITIES_EXTENSION_NAME,
        VK_KHR_EXTERNAL_SEMAPHORE_CAPABILITIES_EXTENSION_NAME,
    };
    VkApplicationInfo app_info = {VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app_info.apiVersion = VK_API_VERSION_1_1;

    VkInstanceCreateInfo inst_ci = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    inst_ci.pApplicationInfo        = &app_info;
    inst_ci.enabledExtensionCount   = 3;
    inst_ci.ppEnabledExtensionNames = inst_exts;
    if (vkCreateInstance(&inst_ci, nullptr, &m_vk_instance) != VK_SUCCESS) {
        fprintf(stderr, "[GPUBridge] vkCreateInstance failed\n"); return false;
    }

    // ── Physical device (first discrete GPU, else first available) ────────
    uint32_t phys_count = 0;
    vkEnumeratePhysicalDevices(m_vk_instance, &phys_count, nullptr);
    std::vector<VkPhysicalDevice> phys_devs(phys_count);
    vkEnumeratePhysicalDevices(m_vk_instance, &phys_count, phys_devs.data());
    m_vk_phys_dev = phys_devs[0];
    for (auto& pd : phys_devs) {
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(pd, &props);
        if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
            m_vk_phys_dev = pd; break;
        }
    }

    // ── Queue family (graphics + transfer) ───────────────────────────────
    uint32_t qf_count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(m_vk_phys_dev, &qf_count, nullptr);
    std::vector<VkQueueFamilyProperties> qf_props(qf_count);
    vkGetPhysicalDeviceQueueFamilyProperties(m_vk_phys_dev, &qf_count, qf_props.data());
    m_vk_queue_family = 0;
    for (uint32_t i = 0; i < qf_count; i++) {
        if (qf_props[i].queueFlags & (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_TRANSFER_BIT)) {
            m_vk_queue_family = i; break;
        }
    }

    // ── Logical device ────────────────────────────────────────────────────
    const char* dev_exts[] = {
        VK_KHR_EXTERNAL_MEMORY_EXTENSION_NAME,
        VK_KHR_EXTERNAL_MEMORY_FD_EXTENSION_NAME,
        VK_KHR_EXTERNAL_SEMAPHORE_EXTENSION_NAME,
        VK_KHR_EXTERNAL_SEMAPHORE_FD_EXTENSION_NAME,
    };
    float q_prio = 1.0f;
    VkDeviceQueueCreateInfo q_ci = {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    q_ci.queueFamilyIndex = m_vk_queue_family;
    q_ci.queueCount       = 1;
    q_ci.pQueuePriorities = &q_prio;

    VkDeviceCreateInfo dev_ci = {VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dev_ci.queueCreateInfoCount    = 1;
    dev_ci.pQueueCreateInfos       = &q_ci;
    dev_ci.enabledExtensionCount   = 4;
    dev_ci.ppEnabledExtensionNames = dev_exts;
    if (vkCreateDevice(m_vk_phys_dev, &dev_ci, nullptr, &m_vk_device) != VK_SUCCESS) {
        fprintf(stderr, "[GPUBridge] vkCreateDevice failed\n"); return false;
    }
    vkGetDeviceQueue(m_vk_device, m_vk_queue_family, 0, &m_vk_queue);

    pfn_vkGetMemoryFdKHR       = (PFN_vkGetMemoryFdKHR)       vkGetDeviceProcAddr(m_vk_device, "vkGetMemoryFdKHR");
    pfn_vkGetSemaphoreFdKHR    = (PFN_vkGetSemaphoreFdKHR)    vkGetDeviceProcAddr(m_vk_device, "vkGetSemaphoreFdKHR");
    pfn_vkImportSemaphoreFdKHR = (PFN_vkImportSemaphoreFdKHR) vkGetDeviceProcAddr(m_vk_device, "vkImportSemaphoreFdKHR");
    if (!pfn_vkGetMemoryFdKHR || !pfn_vkGetSemaphoreFdKHR) {
        fprintf(stderr, "[GPUBridge] Vulkan KHR FD extension entrypoints missing\n"); return false;
    }

    // ── Command pool + buffer ─────────────────────────────────────────────
    VkCommandPoolCreateInfo cp_ci = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    cp_ci.queueFamilyIndex = m_vk_queue_family;
    cp_ci.flags            = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    vkCreateCommandPool(m_vk_device, &cp_ci, nullptr, &m_vk_cmd_pool);

    VkCommandBufferAllocateInfo cb_ai = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cb_ai.commandPool        = m_vk_cmd_pool;
    cb_ai.level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cb_ai.commandBufferCount = 1;
    vkAllocateCommandBuffers(m_vk_device, &cb_ai, &m_vk_cmd_buf);

    return true;
}

bool GPUBridge::init_shared_image() {
    // ── VkImage with external memory export ───────────────────────────────
    VkExternalMemoryImageCreateInfo ext_mem_img = {VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO};
    ext_mem_img.handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT_KHR;

    VkImageCreateInfo img_ci = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    img_ci.pNext         = &ext_mem_img;
    img_ci.imageType     = VK_IMAGE_TYPE_2D;
    img_ci.format        = VK_FORMAT_R8G8B8A8_UNORM;
    img_ci.extent        = {(uint32_t)m_w, (uint32_t)m_h, 1};
    img_ci.mipLevels     = 1;
    img_ci.arrayLayers   = 1;
    img_ci.samples       = VK_SAMPLE_COUNT_1_BIT;
    img_ci.tiling        = VK_IMAGE_TILING_OPTIMAL;
    img_ci.usage         = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    img_ci.sharingMode   = VK_SHARING_MODE_EXCLUSIVE;
    img_ci.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (vkCreateImage(m_vk_device, &img_ci, nullptr, &m_vk_image) != VK_SUCCESS) {
        fprintf(stderr, "[GPUBridge] vkCreateImage failed\n"); return false;
    }

    // ── Allocate exportable device-local memory ───────────────────────────
    VkMemoryRequirements mem_req;
    vkGetImageMemoryRequirements(m_vk_device, m_vk_image, &mem_req);

    VkExportMemoryAllocateInfo exp_alloc = {VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO};
    exp_alloc.handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT_KHR;

    VkMemoryAllocateInfo alloc_info = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    alloc_info.pNext           = &exp_alloc;
    alloc_info.allocationSize  = mem_req.size;
    alloc_info.memoryTypeIndex = find_memory_type(m_vk_phys_dev, mem_req.memoryTypeBits,
                                                   VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (vkAllocateMemory(m_vk_device, &alloc_info, nullptr, &m_vk_memory) != VK_SUCCESS) {
        fprintf(stderr, "[GPUBridge] vkAllocateMemory failed\n"); return false;
    }
    vkBindImageMemory(m_vk_device, m_vk_image, m_vk_memory, 0);

    // ── Export fd ─────────────────────────────────────────────────────────
    VkMemoryGetFdInfoKHR get_fd = {VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR};
    get_fd.memory     = m_vk_memory;
    get_fd.handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT_KHR;
    int mem_fd = -1;
    if (pfn_vkGetMemoryFdKHR(m_vk_device, &get_fd, &mem_fd) != VK_SUCCESS || mem_fd < 0) {
        fprintf(stderr, "[GPUBridge] vkGetMemoryFdKHR failed\n"); return false;
    }

    // ── Import into GL via GL_EXT_memory_object_fd ────────────────────────
    glGenTextures(1, &m_gl_tex);
    glBindTexture(GL_TEXTURE_2D, m_gl_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);

    _glCreateMemoryObjectsEXT(1, &m_gl_mem_obj);
    // GL_HANDLE_TYPE_OPAQUE_FD_EXT = 0x9586
    _glImportMemoryFdEXT(m_gl_mem_obj, mem_req.size, 0x9586, mem_fd);
    // GL_RGBA8 storage backed by the Vulkan allocation
    _glTextureStorageMem2DEXT(m_gl_tex, 1, GL_RGBA8, m_w, m_h, m_gl_mem_obj, 0);
    // fd is consumed by GL after import; do not close it

    // ── Transition VkImage to COLOR_ATTACHMENT_OPTIMAL for rendering ──────
    VkCommandBufferBeginInfo begin = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(m_vk_cmd_buf, &begin);
    VkImageMemoryBarrier barrier = {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    barrier.srcAccessMask       = 0;
    barrier.dstAccessMask       = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    barrier.oldLayout           = VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout           = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image               = m_vk_image;
    barrier.subresourceRange    = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCmdPipelineBarrier(m_vk_cmd_buf,
                         VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                         VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                         0, 0, nullptr, 0, nullptr, 1, &barrier);
    vkEndCommandBuffer(m_vk_cmd_buf);
    VkSubmitInfo si = {VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1; si.pCommandBuffers = &m_vk_cmd_buf;
    VkFence init_fence;
    VkFenceCreateInfo fi = {VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    vkCreateFence(m_vk_device, &fi, nullptr, &init_fence);
    vkQueueSubmit(m_vk_queue, 1, &si, init_fence);
    vkWaitForFences(m_vk_device, 1, &init_fence, VK_TRUE, UINT64_MAX);
    vkDestroyFence(m_vk_device, init_fence, nullptr);

    // ── VkImageView + RenderPass + Framebuffer ────────────────────────────
    VkImageViewCreateInfo view_ci = {VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    view_ci.image            = m_vk_image;
    view_ci.viewType         = VK_IMAGE_VIEW_TYPE_2D;
    view_ci.format           = VK_FORMAT_R8G8B8A8_UNORM;
    view_ci.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCreateImageView(m_vk_device, &view_ci, nullptr, &m_vk_view);

    VkAttachmentDescription att = {};
    att.format         = VK_FORMAT_R8G8B8A8_UNORM;
    att.samples        = VK_SAMPLE_COUNT_1_BIT;
    att.loadOp         = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att.storeOp        = VK_ATTACHMENT_STORE_OP_STORE;
    att.initialLayout  = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    att.finalLayout    = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    VkAttachmentReference att_ref = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription subpass = {};
    subpass.pipelineBindPoint       = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount    = 1;
    subpass.pColorAttachments       = &att_ref;
    VkRenderPassCreateInfo rp_ci = {VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rp_ci.attachmentCount = 1; rp_ci.pAttachments = &att;
    rp_ci.subpassCount    = 1; rp_ci.pSubpasses   = &subpass;
    vkCreateRenderPass(m_vk_device, &rp_ci, nullptr, &m_vk_rp);

    VkFramebufferCreateInfo fb_ci = {VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    fb_ci.renderPass      = m_vk_rp;
    fb_ci.attachmentCount = 1;
    fb_ci.pAttachments    = &m_vk_view;
    fb_ci.width           = (uint32_t)m_w;
    fb_ci.height          = (uint32_t)m_h;
    fb_ci.layers          = 1;
    vkCreateFramebuffer(m_vk_device, &fb_ci, nullptr, &m_vk_fb);

    return true;
}

bool GPUBridge::init_semaphores() {
    // ── Vulkan side ───────────────────────────────────────────────────────
    VkExportSemaphoreCreateInfo exp_sem = {VK_STRUCTURE_TYPE_EXPORT_SEMAPHORE_CREATE_INFO};
    exp_sem.handleTypes = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_FD_BIT_KHR;
    VkSemaphoreCreateInfo sem_ci = {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    sem_ci.pNext = &exp_sem;

    vkCreateSemaphore(m_vk_device, &sem_ci, nullptr, &m_vk_render_done);
    vkCreateSemaphore(m_vk_device, &sem_ci, nullptr, &m_vk_gl_done);

    auto export_sem_fd = [&](VkSemaphore sem) -> int {
        VkSemaphoreGetFdInfoKHR info = {VK_STRUCTURE_TYPE_SEMAPHORE_GET_FD_INFO_KHR};
        info.semaphore  = sem;
        info.handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_FD_BIT_KHR;
        int fd = -1;
        pfn_vkGetSemaphoreFdKHR(m_vk_device, &info, &fd);
        return fd;
    };
    int fd_render_done = export_sem_fd(m_vk_render_done);
    int fd_gl_done     = export_sem_fd(m_vk_gl_done);

    // ── GL side ───────────────────────────────────────────────────────────
    // GL_HANDLE_TYPE_OPAQUE_FD_EXT = 0x9586
    _glGenSemaphoresEXT(1, &m_gl_wait_sem);
    _glImportSemaphoreFdEXT(m_gl_wait_sem, 0x9586, fd_render_done);
    _glGenSemaphoresEXT(1, &m_gl_signal_sem);
    _glImportSemaphoreFdEXT(m_gl_signal_sem, 0x9586, fd_gl_done);

    // Import GL-done fd back into Vulkan so Vulkan can wait on it
    VkImportSemaphoreFdInfoKHR import_info = {VK_STRUCTURE_TYPE_IMPORT_SEMAPHORE_FD_INFO_KHR};
    import_info.semaphore  = m_vk_gl_done;
    import_info.handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_FD_BIT_KHR;
    import_info.fd         = fd_gl_done;
    pfn_vkImportSemaphoreFdKHR(m_vk_device, &import_info);

    return fd_render_done >= 0 && fd_gl_done >= 0;
}

void GPUBridge::render_vulkan(float t) {
    VkClearValue clear = {{{0.5f + 0.5f * sinf(t),
                            0.5f + 0.5f * sinf(t * 0.7f + 2.094f),
                            0.5f + 0.5f * sinf(t * 1.3f + 4.189f),
                            1.0f}}};

    VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo si = {VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.waitSemaphoreCount   = (m_frame_idx > 0) ? 1u : 0u;
    si.pWaitSemaphores      = &m_vk_gl_done;
    si.pWaitDstStageMask    = &wait_stage;
    si.commandBufferCount   = 1;
    si.pCommandBuffers      = &m_vk_cmd_buf;
    si.signalSemaphoreCount = 1;
    si.pSignalSemaphores    = &m_vk_render_done;

    VkCommandBufferBeginInfo begin = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkResetCommandBuffer(m_vk_cmd_buf, 0);
    vkBeginCommandBuffer(m_vk_cmd_buf, &begin);

    VkRenderPassBeginInfo rp_begin = {VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rp_begin.renderPass        = m_vk_rp;
    rp_begin.framebuffer       = m_vk_fb;
    rp_begin.renderArea.extent = {(uint32_t)m_w, (uint32_t)m_h};
    rp_begin.clearValueCount   = 1;
    rp_begin.pClearValues      = &clear;
    vkCmdBeginRenderPass(m_vk_cmd_buf, &rp_begin, VK_SUBPASS_CONTENTS_INLINE);
    // Replace this with 3D engine draw calls in the OGRE/Filament/Wicked integration
    vkCmdEndRenderPass(m_vk_cmd_buf);
    vkEndCommandBuffer(m_vk_cmd_buf);

    vkQueueSubmit(m_vk_queue, 1, &si, VK_NULL_HANDLE);
}

void GPUBridge::destroy_vulkan() {
    vkDeviceWaitIdle(m_vk_device);
    if (m_vk_gl_done)         vkDestroySemaphore(m_vk_device, m_vk_gl_done, nullptr);
    if (m_vk_render_done)     vkDestroySemaphore(m_vk_device, m_vk_render_done, nullptr);
    if (m_vk_fb)              vkDestroyFramebuffer(m_vk_device, m_vk_fb, nullptr);
    if (m_vk_rp)              vkDestroyRenderPass(m_vk_device, m_vk_rp, nullptr);
    if (m_vk_view)            vkDestroyImageView(m_vk_device, m_vk_view, nullptr);
    if (m_vk_memory)          vkFreeMemory(m_vk_device, m_vk_memory, nullptr);
    if (m_vk_image)           vkDestroyImage(m_vk_device, m_vk_image, nullptr);
    if (m_vk_cmd_pool)        vkDestroyCommandPool(m_vk_device, m_vk_cmd_pool, nullptr);
    if (m_vk_device)          vkDestroyDevice(m_vk_device, nullptr);
    if (m_vk_instance)        vkDestroyInstance(m_vk_instance, nullptr);
    if (m_gl_wait_sem)        _glDeleteSemaphoresEXT(1, &m_gl_wait_sem);
    if (m_gl_signal_sem)      _glDeleteSemaphoresEXT(1, &m_gl_signal_sem);
    if (m_gl_mem_obj)         _glDeleteMemoryObjectsEXT(1, &m_gl_mem_obj);
    if (m_gl_tex)             { glDeleteTextures(1, &m_gl_tex); m_gl_tex = 0; }
}

#endif // __linux__ && ENABLE_ZEROCOPY

// ═════════════════════════════════════════════════════════════════════════════
// ── CPU fallback (double-buffered PBO readback) ───────────────────────────────
// ═════════════════════════════════════════════════════════════════════════════

void GPUBridge::init_cpu_path_resources() {
    SDL_GPUTextureCreateInfo tex_info = {};
    tex_info.type                = SDL_GPU_TEXTURETYPE_2D;
    tex_info.format              = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    tex_info.usage               = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    tex_info.width               = (Uint32)m_w;
    tex_info.height              = (Uint32)m_h;
    tex_info.layer_count_or_depth = 1;
    tex_info.num_levels          = 1;
    m_sdl_tex = SDL_CreateGPUTexture(m_sdl_device, &tex_info);

    SDL_GPUTransferBufferCreateInfo tb = {};
    tb.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    tb.size  = (Uint32)(m_w * m_h * 4);
    m_transfer_buf = SDL_CreateGPUTransferBuffer(m_sdl_device, &tb);

    glGenTextures(1, &m_gl_tex);
    glBindTexture(GL_TEXTURE_2D, m_gl_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, m_w, m_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);

    glGenBuffers(2, m_pbos);
    for (int i = 0; i < 2; i++) {
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER, m_pbos[i]);
        glBufferData(GL_PIXEL_UNPACK_BUFFER, m_w * m_h * 4, nullptr, GL_STREAM_DRAW);
    }
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
}

void GPUBridge::render_cpu(float t) {
    int write_idx = m_frame_idx % 2;
    int read_idx  = (m_frame_idx + 1) % 2;
    m_frame_idx++;

    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(m_sdl_device);

    SDL_GPUColorTargetInfo ct = {};
    ct.texture  = m_sdl_tex;
    ct.load_op  = m_pipeline ? SDL_GPU_LOADOP_DONT_CARE : SDL_GPU_LOADOP_CLEAR;
    ct.store_op = SDL_GPU_STOREOP_STORE;
    if (!m_pipeline) ct.clear_color = {0.5f+0.5f*sinf(t), 0.5f+0.5f*sinf(t*.7f+2.094f),
                                        0.5f+0.5f*sinf(t*1.3f+4.189f), 1.f};

    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr);
    if (m_pipeline) {
        SDL_BindGPUGraphicsPipeline(pass, m_pipeline);
        SDL_PushGPUFragmentUniformData(cmd, 0, &t, sizeof(float));
        SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    }
    SDL_EndGPURenderPass(pass);

    SDL_GPUTextureRegion src = {}; src.texture = m_sdl_tex; src.w = (Uint32)m_w; src.h = (Uint32)m_h; src.d = 1;
    SDL_GPUTextureTransferInfo dst = {}; dst.transfer_buffer = m_transfer_buf; dst.pixels_per_row = (Uint32)m_w; dst.rows_per_layer = (Uint32)m_h;
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    SDL_DownloadFromGPUTexture(copy, &src, &dst);
    SDL_EndGPUCopyPass(copy);

    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);

    auto t0 = high_resolution_clock::now();
    if (m_pending_fence) {
        SDL_WaitForGPUFences(m_sdl_device, true, &m_pending_fence, 1);
        SDL_ReleaseGPUFence(m_sdl_device, m_pending_fence);
        m_pending_fence = nullptr;
    }
    m_fence_ms = duration<double, std::milli>(high_resolution_clock::now() - t0).count();

    auto t1 = high_resolution_clock::now();
    glBindTexture(GL_TEXTURE_2D, m_gl_tex);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, m_pbos[read_idx]);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, m_w, m_h, GL_RGBA, GL_UNSIGNED_BYTE, (void*)0);
    glBindTexture(GL_TEXTURE_2D, 0);

    const void* gpu_pixels = SDL_MapGPUTransferBuffer(m_sdl_device, m_transfer_buf, false);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, m_pbos[write_idx]);
    void* pbo_ptr = glMapBufferOES(GL_PIXEL_UNPACK_BUFFER, GL_WRITE_ONLY_OES);
    if (pbo_ptr && gpu_pixels) memcpy(pbo_ptr, gpu_pixels, (size_t)(m_w * m_h * 4));
    glUnmapBufferOES(GL_PIXEL_UNPACK_BUFFER);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    SDL_UnmapGPUTransferBuffer(m_sdl_device, m_transfer_buf);
    m_upload_ms = duration<double, std::milli>(high_resolution_clock::now() - t1).count();

    m_pending_fence = fence;
}

void GPUBridge::destroy_cpu_path() {
    if (m_pending_fence && m_sdl_device) {
        SDL_WaitForGPUFences(m_sdl_device, true, &m_pending_fence, 1);
        SDL_ReleaseGPUFence(m_sdl_device, m_pending_fence);
    }
    if (m_sdl_device) {
        if (m_pipeline)    SDL_ReleaseGPUGraphicsPipeline(m_sdl_device, m_pipeline);
        if (m_sdl_tex)     SDL_ReleaseGPUTexture(m_sdl_device, m_sdl_tex);
        if (m_transfer_buf) SDL_ReleaseGPUTransferBuffer(m_sdl_device, m_transfer_buf);
        SDL_DestroyGPUDevice(m_sdl_device);
    }
    if (m_pbos[0]) glDeleteBuffers(2, m_pbos);
    if (m_gl_tex)  { glDeleteTextures(1, &m_gl_tex); m_gl_tex = 0; }
}

// ═════════════════════════════════════════════════════════════════════════════
// ── Public GPUBridge interface ────────────────────────────────────────────────
// ═════════════════════════════════════════════════════════════════════════════

void GPUBridge::init(SDL_Window* window, int width, int height) {
    m_w = width; m_h = height;

    init_sdl_gpu_pipeline(); // creates m_sdl_device + m_pipeline

#if defined(__linux__) && defined(ENABLE_ZEROCOPY)
    if (load_gl_extensions() && init_vulkan() && init_shared_image() && init_semaphores()) {
        m_zero_copy = true;
        setup_pimage();
        fprintf(stderr, "[GPUBridge] zero-copy path active (Vulkan/GL shared memory)\n");
        return;
    }
    fprintf(stderr, "[GPUBridge] zero-copy init failed — falling back to CPU path\n");
#else
    (void)window;
    fprintf(stderr, "[GPUBridge] zero-copy unavailable on this platform — using CPU PBO path\n");
#endif

    init_cpu_path_resources();
    setup_pimage();
}

void GPUBridge::renderFrame(float t) {
#if defined(__linux__) && defined(ENABLE_ZEROCOPY)
    if (m_zero_copy) {
        auto t0 = high_resolution_clock::now();
        render_vulkan(t);
        // GL waits for Vulkan render_done semaphore before sampling the texture.
        // GL_LAYOUT_COLOR_ATTACHMENT_EXT = 0x958E,  GL_LAYOUT_SHADER_READ_ONLY_EXT = 0x9591
        GLenum src_layout = 0x958E;
        GLenum dst_layout = 0x9591;
        _glWaitSemaphoreEXT(m_gl_wait_sem, 0, nullptr, 1, &m_gl_tex, &dst_layout);
        m_fence_ms  = duration<double, std::milli>(high_resolution_clock::now() - t0).count();
        m_upload_ms = 0.0;
        m_frame_idx++;
        return;
    }
#endif
    render_cpu(t);
}

void GPUBridge::bindTexture(int slot) {
    glActiveTexture(GL_TEXTURE0 + slot);
    glBindTexture(GL_TEXTURE_2D, m_gl_tex);
}

void GPUBridge::unbindTexture(int slot) {
#if defined(__linux__) && defined(ENABLE_ZEROCOPY)
    if (m_zero_copy) {
        // Signal Vulkan that GL is done reading; Vulkan can now write again.
        // GL_LAYOUT_SHADER_READ_ONLY_EXT = 0x9591
        GLenum layout = 0x9591;
        _glSignalSemaphoreEXT(m_gl_signal_sem, 0, nullptr, 1, &m_gl_tex, &layout);
        glFlush();
    }
#endif
    glActiveTexture(GL_TEXTURE0 + slot);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void GPUBridge::destroy() {
    if (m_pimage) {
        m_pimage->texture_id = -1; // TEXTURE_NOT_GENERATED — prevent stale GL delete
        delete m_pimage;
        m_pimage = nullptr;
    }

#if defined(__linux__) && defined(ENABLE_ZEROCOPY)
    if (m_zero_copy) {
        destroy_vulkan(); // also deletes m_gl_tex via _glDeleteMemoryObjectsEXT path
        if (m_sdl_device) {
            if (m_pipeline) SDL_ReleaseGPUGraphicsPipeline(m_sdl_device, m_pipeline);
            SDL_DestroyGPUDevice(m_sdl_device);
        }
        return;
    }
#endif
    destroy_cpu_path();
}
