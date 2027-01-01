#include "video/large_pictures_pool.h"

#include <atomic>
#include <string>

#include <rex/cvar.h>
#include <rex/logging/macros.h>

#if REX_PLATFORM_WIN32
#include <windows.h>
#endif

namespace sf3tsoereborn::video {

namespace {

std::atomic<uint64_t> g_largest{0};
std::atomic<unsigned> g_shown{0}, g_failed{0};
std::atomic<size_t> g_page{0};
std::atomic<bool> g_watching{false};

}  // namespace

// "any" is Direct3D 12 on Windows, where the engine has both.
bool DrawsWithVulkan()
{
#if REX_PLATFORM_WIN32
    // Pictures that came through Vulkan's own pool prove it, whatever the setting
    return rex::cvar::GetFlagByName("gpu_backend") == "vulkan" || g_shown || g_failed;
#else
    return true;
#endif
}

PicturesShown PicturesShownNow() { return {g_watching.load() && DrawsWithVulkan(), g_shown.load(), g_failed.load(), g_page.load()}; }

#if REX_HAS_VULKAN

namespace {

using rex::ui::GraphicsUploadBufferPool;
using rex::ui::vulkan::VulkanUploadBufferPool;

// The pool keeps these to itself and to what's built on it.
struct Open : GraphicsUploadBufferPool {
    using GraphicsUploadBufferPool::page_size_;
    using GraphicsUploadBufferPool::submitted_first_;
    using GraphicsUploadBufferPool::writable_first_;
};

// The engine has two pools that carry data to the card for copying: the game's memory, which never asks for a single piece, and the one for
// our pictures, which only does that. So a single piece asked of one of these is a picture. The engine makes a handful of pools in all.
struct Pool {
    std::atomic<const VulkanUploadBufferPool*> pool{nullptr};
    std::atomic<bool> begun{false};
};
Pool g_pools[4];

}  // namespace

void SetLargestPicture(uint64_t bytes) { g_largest = bytes; }

void PoolMade(const VulkanUploadBufferPool* pool, VkBufferUsageFlags usage)
{
    // Memory is used again: what's made at a place we knew is new, whatever it's for.
    for (Pool& each : g_pools)
        if (each.pool == pool) each.pool = nullptr;
    if (usage != VK_BUFFER_USAGE_TRANSFER_SRC_BIT) return;
    for (Pool& each : g_pools) {
        const VulkanUploadBufferPool* none = nullptr;
        if (!each.pool.compare_exchange_strong(none, pool)) continue;
        each.begun = false;
        return;
    }
}

uint8_t* RequestForPicture(PoolRequest real, VulkanUploadBufferPool* pool, uint64_t submission, size_t size, size_t alignment, VkBuffer* buffer,
                           VkDeviceSize* offset)
{
    Pool* ours = nullptr;
    for (Pool& each : g_pools)
        if (each.pool.load(std::memory_order_relaxed) == pool) ours = &each;
    if (!ours) return real(pool, submission, size, alignment, buffer, offset);  // thousands of times a frame, for what the shaders are told
    GraphicsUploadBufferPool& open = *pool;
    if (!ours->begun.exchange(true) && !(open.*(&Open::writable_first_)) && !(open.*(&Open::submitted_first_))) {
        // Only before its first page: the pool takes every page it has for as large as this says.
        size_t& page = open.*(&Open::page_size_);
        if (const size_t wanted = PageFor(page, g_largest)) {
            REXLOG_INFO("[hd] Vulkan: the engine's pages for pictures are {} MB instead of {}, as the largest picture needs {} MB", wanted >> 20, page >> 20,
                        (g_largest.load() + (1 << 20) - 1) >> 20);
            page = wanted;
        }
    }
    uint8_t* const memory = real(pool, submission, size, alignment, buffer, offset);
    g_page = open.*(&Open::page_size_);
    if (memory) {
        ++g_shown;
    } else if (!g_failed++) {
        REXLOG_WARN("[hd] Vulkan: a picture of {} MB couldn't be brought to the graphics card (pages of {} MB); it doesn't show right. "
                    "Esc, Extras says how many",
                    (size + (1 << 20) - 1) >> 20, g_page.load() >> 20);
    }
    return memory;
}

#endif

#if REX_PLATFORM_WIN32 && REX_HAS_VULKAN

namespace {

// The toolkit's own two, as its DLL gives them out. A function of a class takes the object first, like any other value.
using Make = VulkanUploadBufferPool* (*)(VulkanUploadBufferPool* pool, const rex::ui::vulkan::VulkanDevice* device, VkBufferUsageFlags usage, size_t page);
constexpr const char* kMake = "??0VulkanUploadBufferPool@vulkan@ui@rex@@QEAA@PEBVVulkanDevice@123@I_K@Z";
constexpr const char* kRequest = "?Request@VulkanUploadBufferPool@vulkan@ui@rex@@QEAAPEAE_K00AEAPEAUVkBuffer_T@@AEA_K@Z";
std::atomic<Make> g_make{nullptr};
std::atomic<PoolRequest> g_request{nullptr};

VulkanUploadBufferPool* OurMake(VulkanUploadBufferPool* pool, const rex::ui::vulkan::VulkanDevice* device, VkBufferUsageFlags usage, size_t page)
{
    VulkanUploadBufferPool* const made = g_make.load()(pool, device, usage, page);
    PoolMade(pool, usage);
    return made;
}

uint8_t* OurRequest(VulkanUploadBufferPool* pool, uint64_t submission, size_t size, size_t alignment, VkBuffer* buffer, VkDeviceSize* offset)
{
    return RequestForPicture(g_request.load(), pool, submission, size, alignment, buffer, offset);
}

bool Put(void** slot, void* ours)
{
    DWORD before = 0;
    if (!VirtualProtect(slot, sizeof *slot, PAGE_READWRITE, &before)) return false;
    *slot = ours;
    VirtualProtect(slot, sizeof *slot, before, &before);
    return true;
}

}  // namespace

void WatchPictureUploads(uint64_t largest)
{
    SetLargestPicture(largest);
    if (g_watching) return;
    const std::string plugin = "rexgpu-" + rex::cvar::GetFlagByName("gpu_plugin") + ".dll";
    auto* const image = reinterpret_cast<uint8_t*>(GetModuleHandleA(plugin.c_str()));
    void** const make = ImportSlot(image, "rexruntime.dll", kMake);
    void** const request = ImportSlot(image, "rexruntime.dll", kRequest);
    if (!make || !request) {
        // Direct3D 12 doesn't need it, but the DLL has both ways in it, so this is a newer engine
        REXLOG_WARN("[hd] {} isn't as expected ({}): on Vulkan large pictures may not show, and they can't be counted", plugin,
                    !image ? "not loaded" : !make ? "no pool" : "no request");
        return;
    }
    g_make = reinterpret_cast<Make>(*make);
    g_request = reinterpret_cast<PoolRequest>(*request);
    if (!Put(request, reinterpret_cast<void*>(&OurRequest)) || !Put(make, reinterpret_cast<void*>(&OurMake))) {
        REXLOG_WARN("[hd] Windows didn't let us look at the engine's pictures, {}", GetLastError());
        return;
    }
    g_watching = true;
}

#else

void WatchPictureUploads(uint64_t largest)
{
#if REX_HAS_VULKAN
    SetLargestPicture(largest);
#else
    (void)largest;
#endif
}

#endif

}  // namespace sf3tsoereborn::video
