// On Vulkan the engine gives up on an HD picture of over 2 MB. With our two functions in between it doesn't: video/large_pictures_pool.cpp.
// stand_in/ has the toolkit's pool; tests/vulkan does the same with the real one.
#include <cstring>

#include "check.h"
#include "video/large_pictures_pool.h"

using namespace sf3tsoereborn::video;
using rex::ui::vulkan::VulkanUploadBufferPool;

namespace {

constexpr size_t kMb = size_t(1) << 20;
constexpr size_t kLargest = size_t(5400) * 6300 * 4, kPortrait = size_t(2100) * 2100 * 4, kIcon = size_t(96) * 96 * 4;

int g_asked = 0;
uint8_t* Real(VulkanUploadBufferPool* pool, uint64_t submission, size_t size, size_t alignment, VkBuffer* buffer, VkDeviceSize* offset)
{
    ++g_asked;
    return pool->Request(submission, size, alignment, *buffer, *offset);
}

// As VulkanTextureCache::LoadTextureDataFromReplacementImpl asks
uint8_t* Ask(VulkanUploadBufferPool& pool, size_t bytes, bool ours = true)
{
    VkBuffer buffer = nullptr;
    VkDeviceSize offset = 0;
    uint8_t* const memory = ours ? RequestForPicture(&Real, &pool, 1, bytes, 4, &buffer, &offset) : pool.Request(1, bytes, 4, buffer, offset);
    if (memory) std::memset(memory, 0xAB, bytes);  // all of it is ours to write
    return memory;
}

}  // namespace

int main()
{
    // The engine by itself: small ones go, large ones don't. This is what was wrong.
    {
        VulkanUploadBufferPool pool(nullptr, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
        CHECK(Ask(pool, kIcon, false) && !Ask(pool, kPortrait, false) && !Ask(pool, kLargest, false));
    }
    CHECK(PicturesShownNow().shown == 0 && PicturesShownNow().failed == 0 && !PicturesShownNow().counted);

    // With ours: all go, and are counted
    SetLargestPicture(kLargest);
    {
        VulkanUploadBufferPool pool(nullptr, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
        PoolMade(&pool, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
        CHECK(Ask(pool, kIcon) && Ask(pool, kPortrait) && Ask(pool, kLargest) && Ask(pool, kPortrait));
        CHECK(PicturesShownNow().shown == 4 && PicturesShownNow().failed == 0 && PicturesShownNow().page == 130 * kMb);
        CHECK(pool.pages() == 3 && g_asked == 4);  // the icon and a portrait in one, the largest alone
        // One that is larger than any that was there as the game started, and than the most a page may be: as before, and it's counted
        CHECK(!Ask(pool, kLargest + 4 * kMb) && !Ask(pool, kLargestPage + 4));
        CHECK(PicturesShownNow().shown == 4 && PicturesShownNow().failed == 2);

        // Another pool at the same place, for something else: it's left alone
        PoolMade(&pool, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        CHECK(Ask(pool, 256) && PicturesShownNow().shown == 4);
    }

    // The pools for other things aren't ours: the page stays, nothing is counted
    {
        VulkanUploadBufferPool pool(nullptr, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        PoolMade(&pool, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        CHECK(Ask(pool, 256) && !Ask(pool, kPortrait));
        CHECK(PicturesShownNow().shown == 4 && PicturesShownNow().failed == 2);
    }
    // Nor one that we didn't see being made
    {
        VulkanUploadBufferPool pool(nullptr, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
        CHECK(Ask(pool, kIcon) && !Ask(pool, kPortrait) && PicturesShownNow().shown == 4 && PicturesShownNow().failed == 2);
    }

    // A pool that has a page already keeps its size: the engine takes every page for as large as the size says. Large ones then fail, and show up
    // in the count.
    {
        VulkanUploadBufferPool pool(nullptr, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
        CHECK(Ask(pool, kIcon, false));
        PoolMade(&pool, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
        CHECK(Ask(pool, kIcon) && !Ask(pool, kPortrait));
        CHECK(PicturesShownNow().shown == 5 && PicturesShownNow().failed == 3 && PicturesShownNow().page == 2 * kMb);
    }

    // No large pictures there: the page stays as the engine has it
    SetLargestPicture(kIcon);
    {
        VulkanUploadBufferPool pool(nullptr, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
        PoolMade(&pool, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
        CHECK(Ask(pool, kIcon) && PicturesShownNow().page == 2 * kMb && pool.pages() == 1);
    }

    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
