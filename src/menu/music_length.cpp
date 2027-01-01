#include "menu/music_length.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>

#include "menu/plain_song.h"

namespace sf3tsoereborn::menu {
namespace {

namespace fs = std::filesystem;

std::optional<double> FileSeconds(const std::vector<fs::path>& folders, const std::string& name)
{
    for (const fs::path& folder : folders) {
        std::ifstream in(folder / "Sound" / "BGM" / (name + ".xma"), std::ios::binary);
        std::array<uint8_t, kXmaHead> head{};
        if (in && in.read(reinterpret_cast<char*>(head.data()), std::streamsize(head.size()))) return XmaSeconds(head);
    }
    return {};
}

// In one file, or all its pieces from the first to the last one that repeats: once through
std::optional<double> Seconds(const std::vector<fs::path>& folders, const Song& song)
{
    if (song.kind != 1) return FileSeconds(folders, song.name);
    double all = 0;
    for (uint32_t piece = 0; piece <= song.last && piece < 256; ++piece) {
        char number[8];
        std::snprintf(number, sizeof number, "_%02X", unsigned(piece));
        const auto one = FileSeconds(folders, song.name + number);
        // Some songs begin with the piece that repeats and have none before it.
        if (!one && piece >= song.first) return {};
        all += one.value_or(0);
    }
    return all;
}

}  // namespace

std::optional<double> XmaSeconds(std::span<const uint8_t> head)
{
    const auto number = [&](size_t at) { return uint32_t(head[at]) | uint32_t(head[at + 1]) << 8 | uint32_t(head[at + 2]) << 16 | uint32_t(head[at + 3]) << 24; };
    if (head.size() < kXmaHead || std::memcmp(head.data(), "RIFF", 4) || std::memcmp(head.data() + 8, "WAVEfmt ", 8)) return {};
    // XMA2WAVEFORMATEX: samples a second, and how many are played
    const uint32_t kind = head[20] | head[21] << 8, rate = number(24), samples = number(56);
    if (rate < 8000 || rate > 192000) return {};
    // A song that this PC made from a disc is plain sound (menu/plain_song.h); it has its samples at the same place.
    if (kind == 1 && PlainSamples(head)) return double(samples) / rate;
    if (kind != 0x166) return {};
    return double(samples) / rate;
}

SongLengths LengthsOf(const std::map<int, std::vector<Song>>& packs, const std::vector<fs::path>& folders)
{
    SongLengths lengths;
    for (const auto& [set, songs] : packs)
        for (const Song& song : songs) {
            if (lengths.contains(song.name)) continue;
            if (const auto seconds = Seconds(folders, song); seconds && *seconds >= 0.5) lengths[song.name] = int(std::lround(*seconds));
        }
    return lengths;
}

}  // namespace sf3tsoereborn::menu
