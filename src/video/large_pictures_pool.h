// The engine's pages for HD pictures on Vulkan: see large_pictures.h. Needs the toolkit.
#pragma once

#include <rex/platform.h>

#include "video/large_pictures.h"

#if REX_HAS_VULKAN
#include <rex/ui/vulkan/upload_buffer_pool.h>
#endif

namespace sf3tsoereborn::video {

// As the game starts, before the engine is given the pictures: they need up to `largest` bytes each. Puts our two functions where the
// engine's graphics part (a DLL of its own) calls the toolkit's. Only on Windows; elsewhere, and when the DLL isn't as expected, nothing
// changes and PicturesShownNow() says that it can't count.
void WatchPictureUploads(uint64_t largest);
PicturesShown PicturesShownNow();
bool DrawsWithVulkan();  // by the setting; Direct3D 12 otherwise

#if REX_HAS_VULKAN
// What those two functions do, for any system: tests call them with the toolkit's own pool.
using PoolRequest = uint8_t* (*)(rex::ui::vulkan::VulkanUploadBufferPool* pool, uint64_t submission, size_t size, size_t alignment, VkBuffer* buffer,
                                 VkDeviceSize* offset);
void PoolMade(const rex::ui::vulkan::VulkanUploadBufferPool* pool, VkBufferUsageFlags usage);
uint8_t* RequestForPicture(PoolRequest real, rex::ui::vulkan::VulkanUploadBufferPool* pool, uint64_t submission, size_t size, size_t alignment,
                           VkBuffer* buffer, VkDeviceSize* offset);
void SetLargestPicture(uint64_t bytes);
#endif

}  // namespace sf3tsoereborn::video
