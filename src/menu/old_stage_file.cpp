#include "menu/old_stage_file.h"

#include <algorithm>
#include <fstream>
#include <string_view>
#include <system_error>

namespace sf3tsoereborn::menu {
namespace {

constexpr std::string_view kPiece = "pTEX", kEnd = "pEND", kMark = "oSTG";

uint32_t Big(std::span<const uint8_t> file, size_t at)
{
    return uint32_t(file[at]) << 24 | uint32_t(file[at + 1]) << 16 | uint32_t(file[at + 2]) << 8 | file[at + 3];
}
bool Is(std::span<const uint8_t> file, size_t at, std::string_view word)
{
    return at + word.size() <= file.size() && std::ranges::equal(file.subspan(at, word.size()), word, {}, {}, [](char c) { return uint8_t(c); });
}

std::optional<std::vector<uint8_t>> Read(const std::filesystem::path& path, size_t most)
{
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    if (error || !size || size > most) return {};
    std::vector<uint8_t> bytes(size_t(size), 0);
    std::ifstream in(path, std::ios::binary);
    if (!in.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size()))) return {};
    return bytes;
}

}  // namespace

std::array<uint8_t, kFarMark> FarMark(FarSpeed speed, uint8_t front)
{
    std::array<uint8_t, kFarMark> mark{};
    std::ranges::copy(kMark, mark.begin());
    for (size_t i = 0; i < 4; ++i) {
        mark[4 + i] = uint8_t(uint32_t(speed.x) >> (24 - 8 * i));
        mark[8 + i] = uint8_t(uint32_t(speed.y) >> (24 - 8 * i));
    }
    mark[12] = front;
    return mark;
}

FarStep FarShift(FarSpeed speed, FarStep now, FarStep began)
{
    if (!began.across) return {};  // not a fight
    constexpr FarSpeed kOwn;
    const auto apart = [](int way, int32_t ours, int32_t own) { return int((int64_t(way) * ours >> 16) - (int64_t(way) * own >> 16)); };
    return {apart(now.across - began.across, speed.x, kOwn.x), apart(now.up - began.up, speed.y, kOwn.y)};
}

std::optional<StagePictures> LookThrough(std::span<const uint8_t> file)
{
    StagePictures found;
    size_t at = 0;
    for (; Is(file, at, kPiece); ++found.tiles) {
        if (file.size() - at < 8) return {};
        const uint64_t size = (uint64_t(Big(file, at + 4)) + 3) / 4 * 4;
        if (size < 16 || size > file.size() - at) return {};
        found.starts.push_back(uint32_t(at));
        at += size_t(size);
    }
    if (!Is(file, at, kEnd)) return {};
    at += kEnd.size();
    if (Is(file, at, kMark) && file.size() - at >= kFarMark) {
        found.speed = FarSpeed{int32_t(Big(file, at + 4)), int32_t(Big(file, at + 8))};
        found.front = file[at + 12];
    }
    return found;
}

bool IsWhole(const StagePictures& pictures)
{
    // A depth that the game has no place for, or one behind the fighters, isn't one of ours
    if (pictures.front >= kFightersDepth) return false;
    return pictures.tiles == (pictures.front ? kAllTiles + kFrontTiles : kAllTiles);
}

std::optional<OldStageFiles> ReadOldStage(const std::filesystem::path& folder, std::string& wrong)
{
    auto pictures = Read(folder / "Stage" / "stage13.ppg", kPicturesRoom);
    auto colours = Read(folder / "Colors" / "bg130.bin", kColoursRoom);
    if (!pictures || !colours) {
        wrong = pictures ? "no colours, or too many" : "no pictures, or too big";
        return {};
    }
    const auto found = LookThrough(*pictures);
    if (!found || (!IsWhole(*found) && found->tiles != kOwnTiles) || colours->size() != kColoursRoom) {
        wrong = !found ? "the pictures have no end" : colours->size() != kColoursRoom ? "colours are missing" : "not the tiles that the game asks for";
        return {};
    }
    return OldStageFiles{std::move(*pictures), std::move(*colours)};
}

}  // namespace sf3tsoereborn::menu
