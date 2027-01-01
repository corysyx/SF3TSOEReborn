// Large HD pictures on Vulkan, and what the engine did with the pictures of mods/hd-menus in this session. Standard library only.
//
// On Vulkan the engine brings each such picture to the graphics card through one piece of a 2 MB page, and gives up on a larger one: then it
// fills the picture from the game's own one, which has another size and kind (VulkanTextureCache::LoadTextureDataFromReplacementImpl,
// GraphicsUploadBufferPool::Request in the toolkit). 196 of our 577 pictures are larger, up to 130 MB: all paintings and backgrounds. With
// Direct3D 12 each picture gets a piece of its own size, so there all of them showed. Vulkan is what the game comes set to.
// large_pictures_pool.cpp makes those pages large enough, and counts.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace sf3tsoereborn::video {

// A page stays in the PC's memory until the game ends, and a full frame's pictures need several. A picture that is larger still is left as it was.
constexpr size_t kLargestPage = size_t(256) << 20;

// How large the engine's pages must be for pictures of up to `largest` bytes: whole ones of the `page` it has, as that fits the graphics card.
// 0 when the page is fine as it is.
constexpr size_t PageFor(size_t page, uint64_t largest)
{
    if (!page || largest <= page) return 0;
    const uint64_t wanted = (largest + page - 1) / page * page, most = kLargestPage / page * page;
    return wanted <= most ? size_t(wanted) : most > page ? size_t(most) : 0;
}

// What the engine will find in the folders it takes pictures from, by its own rule (TextureReplacement::Rescan): .dds and .png files named
// with 16 hex digits, each name once. `largest` is the most bytes that one needs on the graphics card, 4 for each dot.
struct PicturesThere {
    size_t found = 0;
    uint64_t largest = 0;
    size_t over_2mb = 0;  // those that Vulkan's page was too small for
};
PicturesThere LookAtPictures(const std::vector<std::filesystem::path>& folders);

// Where a Windows program that is in memory keeps the address of a function it takes from a DLL, so that another one can be put there.
// `image` is the program's start. nullptr when it isn't such a program or doesn't take that function.
void** ImportSlot(uint8_t* image, std::string_view dll, std::string_view function);

// What was counted. `counted` is false where we can't look: with Direct3D 12, and when the engine isn't as expected.
struct PicturesShown {
    bool counted = false;
    unsigned shown = 0, failed = 0;
    size_t page = 0;  // the page's size in bytes, once the first picture came
};

// One line for the log, the Esc menu and the report: "Vulkan, 570 found, 34 shown in this session, 0 failed". `why_not` says why the
// engine wasn't given them, such as "switched off"; empty when it was.
std::string PicturesLine(bool vulkan, std::string_view why_not, const PicturesThere& there, const PicturesShown& shown);

}  // namespace sf3tsoereborn::video
