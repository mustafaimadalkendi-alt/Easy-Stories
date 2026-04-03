/*
 * GPUBridge — SDL3_GPU offscreen rendering → OpenGL texture bridge
 *
 * Renders a GPU frame with SDL3_GPU (Metal/Vulkan/DX12) into an offscreen
 * texture and exposes it as a PImage for idiomatic Umfeld compositing:
 *
 *   GPUBridge bridge;
 *
 *   void setup() { bridge.init(width, height); }
 *
 *   void draw() {
 *       bridge.renderFrame(t);
 *       image(bridge.image(), 0, 0, width, height);
 *   }
 *
 *   // on exit: bridge.destroy();
 *
 * Two internal paths — selected automatically at runtime:
 *
 *   Linux + Vulkan SDK:
 *     Zero-copy: shared VkImage / GL texture via GL_EXT_memory_object_fd.
 *     Two semaphores synchronise GL reads with Vulkan writes.
 *     No CPU pixels, no PCIe round-trip.  Bridge cost ≈ semaphore overhead.
 *     Enabled when ENABLE_ZEROCOPY is defined (set by CMake when Vulkan is found).
 *
 *   macOS / no Vulkan:
 *     Double-buffered PBO CPU readback path.
 *     SDL3_GPU → transfer buffer → glTexSubImage2D via PBO async DMA.
 *     One frame of pipeline latency; upload cost ≈ memcpy + GPU DMA.
 */

#pragma once

#include <SDL3/SDL_gpu.h>
#include "UmfeldSDLOpenGL.h"
#include "PImage.h"

#if defined(__linux__) && defined(ENABLE_ZEROCOPY)
#include <vulkan/vulkan.h>
#endif

class GPUBridge {
public:
    // ── Init ──────────────────────────────────────────────────────────────
    void init(int width, int height);                      // uses umfeld::get_window()
    void init(SDL_Window* window, int width, int height);  // explicit window

    // ── Per-frame ─────────────────────────────────────────────────────────
    // Records one SDL3_GPU render pass and pipelines the readback (or issues
    // the semaphore wait on the zero-copy path).  Call once at the top of draw().
    void renderFrame(float t);

    // ── Umfeld-idiomatic access ───────────────────────────────────────────
    umfeld::PImage* image() const { return m_pimage; }  // image(bridge.image(), x,y,w,h)

    // ── Advanced ──────────────────────────────────────────────────────────
    void bindTexture(int slot);
    void unbindTexture(int slot); // on zero-copy path: also signals the Vulkan semaphore

    // ── Shutdown ──────────────────────────────────────────────────────────
    void destroy();

    // ── Diagnostics ───────────────────────────────────────────────────────
    double fenceWaitMs() const { return m_fence_ms; }
    double uploadMs()    const { return m_upload_ms; }
    bool   zeroCopy()    const { return m_zero_copy; }
    bool   ready()       const { return m_pimage != nullptr; }

private:
    bool    m_zero_copy = false;
    int     m_w = 0, m_h = 0;
    double  m_fence_ms = 0.0, m_upload_ms = 0.0;

    GLuint          m_gl_tex = 0;
    umfeld::PImage* m_pimage = nullptr;

    // ── SDL3_GPU (both paths) ─────────────────────────────────────────────
    SDL_GPUDevice*           m_sdl_device     = nullptr;
    SDL_GPUTexture*          m_sdl_tex        = nullptr;
    SDL_GPUTransferBuffer*   m_transfer_buf   = nullptr;
    SDL_GPUGraphicsPipeline* m_pipeline       = nullptr;
    SDL_GPUFence*            m_pending_fence  = nullptr;

    // ── CPU fallback PBOs ─────────────────────────────────────────────────
    GLuint m_pbos[2]   = {0, 0};
    int    m_frame_idx = 0;

    // ── Zero-copy Vulkan (Linux only) ─────────────────────────────────────
#if defined(__linux__) && defined(ENABLE_ZEROCOPY)
    VkInstance       m_vk_instance = VK_NULL_HANDLE;
    VkPhysicalDevice m_vk_phys_dev = VK_NULL_HANDLE;
    VkDevice         m_vk_device   = VK_NULL_HANDLE;
    VkQueue          m_vk_queue    = VK_NULL_HANDLE;
    uint32_t         m_vk_queue_family = 0;

    VkImage          m_vk_image    = VK_NULL_HANDLE;
    VkDeviceMemory   m_vk_memory   = VK_NULL_HANDLE;
    VkImageView      m_vk_view     = VK_NULL_HANDLE;
    VkRenderPass     m_vk_rp       = VK_NULL_HANDLE;
    VkFramebuffer    m_vk_fb       = VK_NULL_HANDLE;
    VkCommandPool    m_vk_cmd_pool = VK_NULL_HANDLE;
    VkCommandBuffer  m_vk_cmd_buf  = VK_NULL_HANDLE;

    VkSemaphore m_vk_render_done = VK_NULL_HANDLE;
    VkSemaphore m_vk_gl_done     = VK_NULL_HANDLE;

    GLuint m_gl_mem_obj    = 0;
    GLuint m_gl_wait_sem   = 0;
    GLuint m_gl_signal_sem = 0;

    bool init_vulkan();
    bool init_shared_image();
    bool init_semaphores();
    void render_vulkan(float t);
    void destroy_vulkan();
#endif

    void init_sdl_gpu_pipeline();
    void init_cpu_path_resources();
    void render_cpu(float t);
    void destroy_cpu_path();
    void setup_pimage();
};
