// Do HD pictures of any size reach the graphics card on Vulkan? The toolkit's own Vulkan device and upload pool, doing what its
// VulkanTextureCache::LoadTextureDataFromReplacementImpl does for each picture: ask the pool for one piece of width * height * 4 bytes
// (alignment 4), copy the dots in, flush, and copy the piece into an R8G8B8A8 image with the same region. Then the image is read back
// and compared. Needs the toolkit's sources and any Vulkan, also one in software (Mesa's lavapipe): see run.sh.
//   upload_run engine [n] [sizes.txt]   the pool as the engine makes it: pictures of over 2 MB get no piece, and it ends with 1
//   upload_run ours [n] [sizes.txt]     through video/large_pictures_pool.cpp: all arrive. n pictures for each submission (default 1)
// sizes.txt has a width and a height in each line; without it, sizes like those of scripts/hd_menus.py.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <set>
#include <vector>
#include <rex/ui/vulkan/device.h>
#include <rex/ui/vulkan/instance.h>
#include <rex/ui/vulkan/upload_buffer_pool.h>
#include <rex/ui/vulkan/util.h>
#include "video/large_pictures_pool.h"

using namespace rex::ui::vulkan;
using sf3tsoereborn::video::PoolMade, sf3tsoereborn::video::RequestForPicture, sf3tsoereborn::video::SetLargestPicture;

static uint8_t* Real(VulkanUploadBufferPool* pool, uint64_t submission, size_t size, size_t alignment, VkBuffer* buffer, VkDeviceSize* offset)
{
    return pool->Request(submission, size, alignment, *buffer, *offset);
}

struct Picture { uint32_t w, h; };

int main(int count, char** words)
{
    if (count < 2) return 2;
    const bool ours = !std::strcmp(words[1], "ours");
    const size_t each = count > 2 ? size_t(atoi(words[2])) : 1;
    std::vector<Picture> pictures;
    if (count > 3) {
        std::ifstream in(words[3]);
        Picture p;
        while (in >> p.w >> p.h) pictures.push_back(p);
    } else {
        for (uint32_t i = 0; i < 60; ++i) pictures.push_back({288 + i, 288 + i / 2});       // icons and buttons
        for (uint32_t i = 0; i < 20; ++i) pictures.push_back({724 + i, 724});               // around 2 MB: the first one just fits
        for (uint32_t i = 0; i < 12; ++i) pictures.push_back({2100 + i, 2100});             // paintings
        pictures.push_back({6144, 3072}), pictures.push_back({7140, 3168}), pictures.push_back({5400, 6300});  // backgrounds, and the largest
    }
    uint64_t largest = 0;
    for (auto& p : pictures) largest = std::max<uint64_t>(largest, uint64_t(p.w) * p.h * 4);

    auto instance = VulkanInstance::Create(false, false);
    if (!instance) return std::printf("no instance\n"), 1;
    std::vector<VkPhysicalDevice> cards;
    instance->EnumeratePhysicalDevices(cards);
    std::unique_ptr<VulkanDevice> device;
    for (auto card : cards) if ((device = VulkanDevice::CreateIfSupported(instance.get(), card, true, false))) break;
    if (!device) return std::printf("no device\n"), 1;
    const auto& dfn = device->functions();
    const VkDevice dev = device->device();
    std::printf("card: %s, largest 2D image %u, atom %llu\n", device->properties().deviceName, device->properties().maxImageDimension2D,
                (unsigned long long)device->properties().nonCoherentAtomSize);

    // As in the texture cache
    VulkanUploadBufferPool pool(device.get(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    if (ours) { SetLargestPicture(largest); PoolMade(&pool, VK_BUFFER_USAGE_TRANSFER_SRC_BIT); }

    const uint32_t family = device->queue_family_graphics_compute();
    VkCommandPoolCreateInfo cpi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, family};
    VkCommandPool commands; dfn.vkCreateCommandPool(dev, &cpi, nullptr, &commands);
    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, commands, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
    VkCommandBuffer cmd; dfn.vkAllocateCommandBuffers(dev, &cai, &cmd);
    VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence fence; dfn.vkCreateFence(dev, &fi, nullptr, &fence);

    struct Made { VkImage image; VkDeviceMemory memory; Picture p; uint32_t seed; };
    std::vector<Made> frame;
    std::set<VkBuffer> pages;
    size_t failed = 0, shown = 0, wrong = 0, first_failed = 0;
    uint64_t submission = 1;
    bool begun = false;
    std::vector<uint8_t> dots;

    auto memory_for = [&](VkMemoryRequirements need, bool host) {
        VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, need.size, 0};
        uint32_t types = need.memoryTypeBits & (host ? device->memory_types().host_visible : ~0u);
        ai.memoryTypeIndex = uint32_t(__builtin_ctz(types));
        VkDeviceMemory memory = VK_NULL_HANDLE; dfn.vkAllocateMemory(dev, &ai, nullptr, &memory); return memory;
    };
    auto fill = [&](uint8_t* to, size_t bytes, uint32_t seed) {
        uint32_t x = seed * 2654435761u + 1;
        for (size_t i = 0; i + 4 <= bytes; i += 4) { x = x * 1664525u + 1013904223u; std::memcpy(to + i, &x, 4); }
    };
    auto end_frame = [&] {
        if (!begun) return;
        // Read each image back into one buffer and compare.
        std::vector<std::pair<VkBuffer, VkDeviceMemory>> backs;
        for (auto& m : frame) {
            VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, nullptr, 0, VkDeviceSize(m.p.w) * m.p.h * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT};
            VkBuffer back; dfn.vkCreateBuffer(dev, &bi, nullptr, &back);
            VkMemoryRequirements need; dfn.vkGetBufferMemoryRequirements(dev, back, &need);
            VkDeviceMemory memory = memory_for(need, true); dfn.vkBindBufferMemory(dev, back, memory, 0);
            VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, nullptr, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT,
                                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED,
                                   m.image, {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
            dfn.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
            VkBufferImageCopy r{0, m.p.w, m.p.h, {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, {0, 0, 0}, {m.p.w, m.p.h, 1}};
            dfn.vkCmdCopyImageToBuffer(cmd, m.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, back, 1, &r);
            backs.push_back({back, memory});
        }
        dfn.vkEndCommandBuffer(cmd);
        pool.FlushWrites();
        VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO}; si.commandBufferCount = 1; si.pCommandBuffers = &cmd;
        { auto queue = device->AcquireQueue(family, 0); dfn.vkQueueSubmit(queue.queue(), 1, &si, fence); }
        dfn.vkWaitForFences(dev, 1, &fence, VK_TRUE, UINT64_MAX); dfn.vkResetFences(dev, 1, &fence);
        for (size_t i = 0; i < frame.size(); ++i) {
            const size_t bytes = size_t(frame[i].p.w) * frame[i].p.h * 4;
            void* seen; dfn.vkMapMemory(dev, backs[i].second, 0, VK_WHOLE_SIZE, 0, &seen);
            dots.resize(bytes); fill(dots.data(), bytes, frame[i].seed);
            if (std::memcmp(seen, dots.data(), bytes)) { ++wrong; std::printf("WRONG: %ux%u\n", frame[i].p.w, frame[i].p.h); }
            dfn.vkDestroyBuffer(dev, backs[i].first, nullptr); dfn.vkFreeMemory(dev, backs[i].second, nullptr);
            dfn.vkDestroyImage(dev, frame[i].image, nullptr); dfn.vkFreeMemory(dev, frame[i].memory, nullptr);
        }
        frame.clear(); begun = false;
        pool.Reclaim(submission);  // as CompletedSubmissionUpdated does
        ++submission;
    };

    uint32_t number = 0;
    for (const Picture& p : pictures) {
        ++number;
        const size_t row = size_t(p.w) * 4, upload = row * p.h;
        VkBuffer staging = VK_NULL_HANDLE; VkDeviceSize offset = 0;
        uint8_t* mapping = ours ? RequestForPicture(&Real, &pool, submission, upload, 4, &staging, &offset) : pool.Request(submission, upload, 4, staging, offset);
        if (!mapping) { if (!failed++) first_failed = upload; continue; }  // the engine: return false, and the game's own dots go into the picture
        ++shown;
        pages.insert(staging);
        fill(mapping, upload, number);
        pool.FlushWrites();
        if (!begun) { VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}; dfn.vkBeginCommandBuffer(cmd, &bi); begun = true; }
        // As VulkanTextureCache::CreateTexture for k_8_8_8_8, and TRANSFER_SRC to read it back
        VkImageCreateInfo ii{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        ii.imageType = VK_IMAGE_TYPE_2D; ii.format = VK_FORMAT_R8G8B8A8_UNORM; ii.extent = {p.w, p.h, 1}; ii.mipLevels = 1; ii.arrayLayers = 1;
        ii.samples = VK_SAMPLE_COUNT_1_BIT; ii.tiling = VK_IMAGE_TILING_OPTIMAL;
        ii.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        ii.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        VkImage image; if (dfn.vkCreateImage(dev, &ii, nullptr, &image) != VK_SUCCESS) return std::printf("no image %ux%u\n", p.w, p.h), 1;
        VkMemoryRequirements need; dfn.vkGetImageMemoryRequirements(dev, image, &need);
        VkDeviceMemory memory = memory_for(need, false); dfn.vkBindImageMemory(dev, image, memory, 0);
        VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, nullptr, 0, VK_ACCESS_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_UNDEFINED,
                               VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED, image, {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
        dfn.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
        VkBufferImageCopy region;  // field for field as in LoadTextureDataFromReplacementImpl
        region.bufferOffset = offset; region.bufferRowLength = p.w; region.bufferImageHeight = p.h;
        region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; region.imageOffset = {0, 0, 0}; region.imageExtent = {p.w, p.h, 1};
        dfn.vkCmdCopyBufferToImage(cmd, staging, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
        frame.push_back({image, memory, p, number});
        if (frame.size() >= each) end_frame();
    }
    end_frame();
    const auto now = sf3tsoereborn::video::PicturesShownNow();
    std::printf("%s: %zu pictures, %zu got a piece and arrived, %zu got none (the first of %zu bytes), %zu arrived wrong; %zu pages in use\n",
                words[1], pictures.size(), shown, failed, first_failed, wrong, pages.size());
    if (ours) std::printf("our count: %u shown, %u failed, pages of %zu MB, so %zu MB held\n", now.shown, now.failed, now.page >> 20, pages.size() * (now.page >> 20));
    return failed || wrong ? 1 : 0;
}
