// The new name on the title screen: ULTRA over the game's own logo and ONLINE on the small plate under it, in place of ONLINE EDITION.
// The title screen is a Flash file and its pictures in the player's own assets/zip/startscreen.wad.zip. This makes a changed copy of that
// zip as the game starts; the player's file stays as it is. The game's logo and its words "Fight for the Future" are still drawn from
// the game's own pictures, which stay the same byte for byte (so their sharp ones from mods/hd-menus still count): only the Flash file
// says where and how large. Our two pictures (menu/title_art.h, made by scripts/title_name.py) are added to the copy.
// Esc, Extras, "Title screen". Standard library only.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace sf3tsoereborn::menu {

// Scale in 65536ths; x and y in twips, 20 for one of the game's 1280 by 720 units, from the middle of the clip that holds it.
struct TitlePlace {
    int32_t scale, x, y;
};
// One of our pictures: a DDS file (DXT5) as a zip keeps it, deflated, and that as base64.
struct TitleFile {
    std::span<const std::string_view> base64;
    uint32_t packed, size, crc;  // deflated, as it is, and its zip checksum
};
// What the Flash file has to know of it. The picture is in the top left of the file; the scale of `place` is units for one dot.
struct TitlePicture {
    uint16_t width, height, used_width, used_height;
    TitlePlace place;
};
// Where everything goes: one look of the title screen.
struct TitleLook {
    TitlePlace logo;      // the game's logo in its clip: its size, and where its middle goes
    TitlePicture name;    // ULTRA, in the logo's clip, so that it flies in and flashes with the logo
    bool name_behind;     // under the logo, or over it
    TitlePicture online;  // ONLINE, in the clip of the small plate
    TitlePlace words;     // "Fight for the Future": where the left of the game's picture and the first of the rows kept go
    int words_first_row, words_end_row;  // those rows, in dots of the game's picture
    int32_t start_shift;  // "Press START button" goes this far to the side, to be in the middle
    uint64_t logo_picture, words_picture;  // Fnv() of the game's two pictures that these numbers were measured on; 0: any
};

inline constexpr std::string_view kTitleFlash = "startscreen/startscreen.gfx";
inline constexpr std::string_view kTitleLogo = "startscreen_I30.dds", kTitleWords = "startscreen_I48.dds", kTitlePlate = "startscreen_I49.dds";

// The title screen's Flash file with the new name, and what it calls our two pictures.
struct NewTitle {
    std::vector<uint8_t> flash;
    std::string name_file, online_file;
};
// `words_width` and `words_height` are the dots of the game's picture with the words. Nothing, and `why`, when the file isn't as expected.
std::optional<NewTitle> TitleWithName(std::span<const uint8_t> flash, const TitleLook& look, uint32_t words_width, uint32_t words_height,
                                      const char*& why);

// A zip with one more file, which is deflated already. Nothing when the zip isn't as expected or has a file of that name.
std::optional<std::vector<uint8_t>> AddToZip(std::span<const uint8_t> zip, std::string_view name, std::span<const uint8_t> packed, uint32_t crc,
                                             uint32_t size);
std::vector<uint8_t> FromBase64(std::span<const std::string_view> lines);
uint64_t Fnv(std::span<const uint8_t> data);

// The whole of startscreen.wad.zip with the new name. Nothing, and `why`, when anything in it isn't as expected.
std::optional<std::vector<uint8_t>> ZipWithName(std::span<const uint8_t> zip, const TitleLook& look, const TitleFile& name,
                                                const TitleFile& online, const char*& why);
// The same with the look and the pictures of menu/title_art.h.
std::optional<std::vector<uint8_t>> ZipWithNewName(std::span<const uint8_t> zip, const char*& why);

// Set once as the game starts, from the setting; the title screen is changed then.
void ShowNewName(bool on);
bool NewNameShown();

}  // namespace sf3tsoereborn::menu
