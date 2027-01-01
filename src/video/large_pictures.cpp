#include "video/large_pictures.h"

#include <cstring>
#include <fstream>
#include <set>
#include <system_error>

namespace sf3tsoereborn::video {

namespace {

uint32_t Little(const uint8_t* at) { return uint32_t(at[0]) | uint32_t(at[1]) << 8 | uint32_t(at[2]) << 16 | uint32_t(at[3]) << 24; }
uint32_t Big(const uint8_t* at) { return uint32_t(at[0]) << 24 | uint32_t(at[1]) << 16 | uint32_t(at[2]) << 8 | uint32_t(at[3]); }

// Width times height times 4, from the file's first bytes. 0 when it's neither a DDS nor a PNG.
uint64_t BytesOnCard(const std::filesystem::path& file)
{
    uint8_t start[32] = {};
    std::ifstream in(file, std::ios::binary);
    in.read(reinterpret_cast<char*>(start), sizeof start);
    if (in.gcount() < 24) return 0;
    if (!std::memcmp(start, "DDS ", 4)) return uint64_t(Little(start + 12)) * Little(start + 16) * 4;
    if (!std::memcmp(start, "\x89PNG\r\n\x1a\n", 8)) return uint64_t(Big(start + 16)) * Big(start + 20) * 4;
    return 0;
}

bool Same(std::string_view a, std::string_view b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if ((a[i] | 0x20) != (b[i] | 0x20) && a[i] != b[i]) return false;
    return true;
}

}  // namespace

PicturesThere LookAtPictures(const std::vector<std::filesystem::path>& folders)
{
    PicturesThere there;
    std::set<std::string> names;  // the first folder's picture counts, as in the engine
    for (const auto& folder : folders) {
        std::error_code error;
        for (std::filesystem::directory_iterator each(folder, error), end; !error && each != end; each.increment(error)) {
            std::error_code none;
            if (!each->is_regular_file(none)) continue;
            const auto kind = each->path().extension();
            if (kind != ".dds" && kind != ".png") continue;
            std::string name = each->path().stem().string();
            if (name.size() < 16) continue;
            name.resize(16);
            bool hex = true;
            for (char& letter : name) {
                hex = hex && ((letter >= '0' && letter <= '9') || ((letter | 0x20) >= 'a' && (letter | 0x20) <= 'f'));
                letter = char(letter | 0x20);
            }
            if (!hex || !names.insert(name).second) continue;
            ++there.found;
            const uint64_t bytes = BytesOnCard(each->path());
            if (bytes > there.largest) there.largest = bytes;
            there.over_2mb += bytes > (uint64_t(2) << 20);
        }
    }
    return there;
}

void** ImportSlot(uint8_t* image, std::string_view dll, std::string_view function)
{
    // The headers of a 64-bit Windows program. Every place is checked against the program's size, as a wrong one would be read from anywhere.
    if (!image || image[0] != 'M' || image[1] != 'Z') return nullptr;
    const uint32_t header = Little(image + 0x3C);
    if (header > 0x1000 || std::memcmp(image + header, "PE\0\0", 4)) return nullptr;
    const uint8_t* const optional = image + header + 24;
    if ((optional[0] | optional[1] << 8) != 0x20B) return nullptr;  // not 64-bit
    const uint32_t size = Little(optional + 56), tables = Little(optional + 108);
    if (tables < 2) return nullptr;
    const uint32_t imports = Little(optional + 112 + 8), length = Little(optional + 112 + 12);
    const auto inside = [size](uint64_t at, uint64_t bytes) { return at && at + bytes <= size; };
    const auto text = [&](uint32_t at) -> std::string_view {
        if (!inside(at, 1)) return {};
        const void* const end = std::memchr(image + at, 0, size - at);
        return end ? std::string_view(reinterpret_cast<const char*>(image + at), size_t(static_cast<const uint8_t*>(end) - (image + at))) : std::string_view{};
    };
    for (uint32_t row = imports; inside(row, 20) && row + 20 <= imports + length; row += 20) {
        const uint32_t names = Little(image + row), name = Little(image + row + 12), slots = Little(image + row + 16);
        if (!name || !slots) break;
        if (!names || !Same(text(name), dll)) continue;
        for (uint32_t i = 0; inside(names + uint64_t(i) * 8, 8) && inside(slots + uint64_t(i) * 8, 8); ++i) {
            const uint8_t* const entry = image + names + i * 8;
            const uint32_t low = Little(entry), high = Little(entry + 4);
            if (!low && !high) break;
            if (high) continue;  // by number, or not a place in the program
            if (text(low + 2) == function) return reinterpret_cast<void**>(image + slots + i * 8);
        }
    }
    return nullptr;
}

std::string PicturesLine(bool vulkan, std::string_view why_not, const PicturesThere& there, const PicturesShown& shown)
{
    std::string line = std::string(vulkan ? "Vulkan" : "Direct3D 12") + ", " + std::to_string(there.found) + " found";
    if (!why_not.empty()) return line + ", not in use: " + std::string(why_not);
    if (shown.counted)
        return line + ", " + std::to_string(shown.shown) + " shown in this session, " + std::to_string(shown.failed) + " failed";
    if (vulkan && there.over_2mb) return line + ", " + std::to_string(there.over_2mb) + " of them too large for Vulkan here: pick Direct3D 12";
    return line + (vulkan ? ", shown ones can't be counted here" : ", shown ones can't be counted with Direct3D 12");
}

}  // namespace sf3tsoereborn::video
