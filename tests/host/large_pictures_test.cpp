// Large HD pictures on Vulkan: the page's size, what the engine will find, and where a Windows program keeps a function's address.
// With a path to the engine's rexgpu-xenos.dll it also looks for the two functions there.
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.h"
#include "video/large_pictures.h"

using namespace sf3tsoereborn::video;
namespace fs = std::filesystem;

namespace {

void Put(std::vector<uint8_t>& image, size_t at, uint32_t value)
{
    for (int i = 0; i < 4; ++i) image[at + size_t(i)] = uint8_t(value >> (8 * i));
}
void Put(std::vector<uint8_t>& image, size_t at, const char* text) { std::memcpy(image.data() + at, text, std::strlen(text) + 1); }

// The least of a 64-bit Windows program: it takes two functions from one.dll and one from Two.DLL.
std::vector<uint8_t> Program()
{
    std::vector<uint8_t> image(0x1000);
    image[0] = 'M', image[1] = 'Z';
    Put(image, 0x3C, 0x80);
    Put(image, 0x80, "PE");
    const size_t optional = 0x80 + 24;
    image[optional] = 0x0B, image[optional + 1] = 0x02;
    Put(image, optional + 56, uint32_t(image.size()));
    Put(image, optional + 108, 16);
    Put(image, optional + 112 + 8, 0x200);
    Put(image, optional + 112 + 12, 60);
    // one.dll: names at 0x300, addresses at 0x500
    Put(image, 0x200, 0x300), Put(image, 0x20C, 0x400), Put(image, 0x210, 0x500);
    Put(image, 0x400, "one.dll");
    Put(image, 0x300, 0x600), Put(image, 0x308, 0x620);
    Put(image, 0x602, "?First@@YAXXZ"), Put(image, 0x622, "?Second@@YAXXZ");
    // Two.DLL: names at 0x340, addresses at 0x540; the first one is taken by its number
    Put(image, 0x214, 0x340), Put(image, 0x220, 0x410), Put(image, 0x224, 0x540);
    Put(image, 0x410, "Two.DLL");
    Put(image, 0x340, 7), Put(image, 0x344, 0x80000000u), Put(image, 0x348, 0x640);
    Put(image, 0x642, "?Second@@YAXXZ");
    return image;
}

// The file as Windows lays it out in memory
std::vector<uint8_t> Loaded(const fs::path& file)
{
    std::ifstream in(file, std::ios::binary);
    const std::vector<uint8_t> raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const auto at = [&](size_t place) { return place + 4 <= raw.size() ? uint32_t(raw[place]) | uint32_t(raw[place + 1]) << 8 | uint32_t(raw[place + 2]) << 16 | uint32_t(raw[place + 3]) << 24 : 0u; };
    const size_t header = at(0x3C), sections = header + 24 + (at(header + 20) & 0xFFFF);
    std::vector<uint8_t> image(at(header + 24 + 56));
    if (image.size() < 0x400 || image.size() > (size_t(1) << 30)) return {};
    std::memcpy(image.data(), raw.data(), std::min<size_t>(at(header + 24 + 60), image.size()));
    for (size_t i = 0; i < (at(header + 6) & 0xFFFF); ++i) {
        const size_t row = sections + 40 * i, to = at(row + 12), bytes = at(row + 16), from = at(row + 20);
        if (to + bytes <= image.size() && from + bytes <= raw.size()) std::memcpy(image.data() + to, raw.data() + from, bytes);
    }
    return image;
}

void Write(const fs::path& file, const std::string& bytes)
{
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << bytes;
}
std::string Dds(uint32_t width, uint32_t height)
{
    std::string head(128, '\0');
    head.replace(0, 4, "DDS ");
    for (int i = 0; i < 4; ++i) head[size_t(12 + i)] = char(height >> (8 * i)), head[size_t(16 + i)] = char(width >> (8 * i));
    return head;
}
std::string Png(uint32_t width, uint32_t height)
{
    std::string head("\x89PNG\r\n\x1a\n\0\0\0\rIHDR", 16);
    for (int i = 3; i >= 0; --i) head += char(width >> (8 * i));
    for (int i = 3; i >= 0; --i) head += char(height >> (8 * i));
    return head + std::string(8, '\0');
}

}  // namespace

int main(int count, char** words)
{
    constexpr size_t kMb = size_t(1) << 20;
    // The engine's page is 2 MB. The largest of our pictures is 5400 by 6300 dots.
    static_assert(PageFor(2 * kMb, 2 * kMb) == 0 && PageFor(2 * kMb, 100) == 0 && PageFor(0, 100) == 0);
    static_assert(PageFor(2 * kMb, 2 * kMb + 4) == 4 * kMb);
    static_assert(PageFor(2 * kMb, uint64_t(5400) * 6300 * 4) == 130 * kMb);
    static_assert(PageFor(2 * kMb, uint64_t(20000) * 20000 * 4) == kLargestPage);  // not more than that
    static_assert(PageFor(3 * kMb, 255 * kMb + 1) == 255 * kMb);                   // whole pages, under the most
    static_assert(PageFor(200 * kMb, 300 * kMb) == 0);                             // nothing to win

    std::vector<uint8_t> program = Program();
    void** const second = ImportSlot(program.data(), "ONE.dll", "?Second@@YAXXZ");
    CHECK(second == reinterpret_cast<void**>(program.data() + 0x508));
    CHECK(ImportSlot(program.data(), "one.dll", "?First@@YAXXZ") == reinterpret_cast<void**>(program.data() + 0x500));
    CHECK(ImportSlot(program.data(), "two.dll", "?Second@@YAXXZ") == reinterpret_cast<void**>(program.data() + 0x548));
    CHECK(!ImportSlot(program.data(), "two.dll", "?First@@YAXXZ") && !ImportSlot(program.data(), "three.dll", "?First@@YAXXZ"));
    CHECK(!ImportSlot(program.data(), "one.dll", "?Second") && !ImportSlot(nullptr, "one.dll", "?First@@YAXXZ"));
    // Broken ones are left alone: places outside of the program, another kind, no list
    std::vector<uint8_t> broken = program;
    Put(broken, 0x300, 0x7FFFFFF0u);
    CHECK(!ImportSlot(broken.data(), "one.dll", "?First@@YAXXZ") && ImportSlot(broken.data(), "one.dll", "?Second@@YAXXZ") == reinterpret_cast<void**>(broken.data() + 0x508));
    broken = program;
    Put(broken, 0x80 + 24 + 112 + 8, 0xFFFFFFF0u);
    CHECK(!ImportSlot(broken.data(), "one.dll", "?First@@YAXXZ"));
    broken = program;
    broken[0x80 + 24] = 0x0B, broken[0x80 + 25] = 0x01;  // 32-bit
    CHECK(!ImportSlot(broken.data(), "one.dll", "?First@@YAXXZ"));
    broken = program;
    Put(broken, 0x3C, 0x7FFFFFFFu);
    CHECK(!ImportSlot(broken.data(), "one.dll", "?First@@YAXXZ"));

    if (count > 1) {  // the engine's own DLL
        std::vector<uint8_t> engine = Loaded(words[1]);
        CHECK(!engine.empty());
        void** const make = ImportSlot(engine.data(), "rexruntime.dll", "??0VulkanUploadBufferPool@vulkan@ui@rex@@QEAA@PEBVVulkanDevice@123@I_K@Z");
        void** const request = ImportSlot(engine.data(), "rexruntime.dll", "?Request@VulkanUploadBufferPool@vulkan@ui@rex@@QEAAPEAE_K00AEAPEAUVkBuffer_T@@AEA_K@Z");
        CHECK(make && request && make != request);
        if (make && request)
            std::printf("in %s: the pool's address is kept at +0x%zX, the request's at +0x%zX\n", words[1],
                        size_t(reinterpret_cast<uint8_t*>(make) - engine.data()), size_t(reinterpret_cast<uint8_t*>(request) - engine.data()));
    }

    // What the engine finds: names of 16 hex digits, .dds and .png, each name once, and not what's in a folder below
    const fs::path folder = fs::temp_directory_path() / "large_pictures_test", first = folder / "a" / "textures", other = folder / "b" / "textures";
    fs::remove_all(folder);
    Write(first / "0123456789abcdef.dds", Dds(724, 724));              // 2,096,704 bytes: fits a 2 MB page
    Write(first / "0123456789ABCDEF_768x768_name.png", Png(9, 9));     // the same name once more, whatever follows it
    Write(first / "1123456789abcdef.dds", Dds(5400, 6300));
    Write(first / "2123456789abcdef.png", Png(725, 724));
    Write(first / "2123456789abcde.dds", Dds(9000, 9000));             // too short
    Write(first / "g123456789abcdef.dds", Dds(9000, 9000));            // no hex digit
    Write(first / "3123456789abcdef.txt", Dds(9000, 9000));
    Write(first / "deeper" / "4123456789abcdef.dds", Dds(9000, 9000));
    Write(first / "5123456789abcdef.dds", "short");                    // found, but no size to be read
    Write(other / "1123456789abcdef.dds", Dds(9000, 9000));            // the first folder's one counts
    Write(other / "6123456789abcdef.dds", Dds(16, 16));
    const PicturesThere there = LookAtPictures({first, other, folder / "missing"});
    CHECK(there.found == 5 && there.over_2mb == 2);
    CHECK(there.largest == uint64_t(5400) * 6300 * 4);
    CHECK(LookAtPictures({}).found == 0 && LookAtPictures({folder / "missing"}).found == 0);
    fs::remove_all(folder);

    // The line for the log, the menu and the report
    const PicturesThere many{570, 136080000, 196};
    CHECK(PicturesLine(true, "", many, {true, 34, 0, 0}) == "Vulkan, 570 found, 34 shown in this session, 0 failed");
    CHECK(PicturesLine(true, "", many, {true, 381, 196, 0}) == "Vulkan, 570 found, 381 shown in this session, 196 failed");
    CHECK(PicturesLine(true, "", many, {}) == "Vulkan, 570 found, 196 of them too large for Vulkan here: pick Direct3D 12");
    CHECK(PicturesLine(true, "", {12, 1000, 0}, {}) == "Vulkan, 12 found, shown ones can't be counted here");
    CHECK(PicturesLine(false, "", many, {}) == "Direct3D 12, 570 found, shown ones can't be counted with Direct3D 12");
    CHECK(PicturesLine(true, "switched off", many, {true, 0, 0, 0}) == "Vulkan, 570 found, not in use: switched off");

    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
