#include "menu/old_music.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace sf3tsoereborn::menu {
namespace {

namespace fs = std::filesystem;

// What each number is comes from the disc's program: who asks for it, and the order of its sound test (docs/add-ons.md). The names are ours, and nobody
// has checked them by ear: where the program doesn't say clearly what a tune is for, its name is only its number. Brief: under 25 seconds.
constexpr OldSong kSongs[] = {
    {1, 0x03, "SHORT TUNE 3", true},   {1, 0x07, "SHORT TUNE 7", true},  {1, 0x06, "SHORT TUNE 6", true},   {1, 0x04, "WINNER 1", true},
    {1, 0x05, "WINNER 2", true},       {1, 0x09, "CONTINUE", true},      {1, 0x14, "ENDING 1", false},      {1, 0x15, "ENDING 2", false},
    {1, 0x16, "ENDING 3", true},       {1, 0x17, "ENDING 4", false},     {1, 0x18, "ENDING 5", true},       {1, 0x19, "ENDING 6", false},
    {1, 0x1A, "ENDING 7", true},       {1, 0x1F, "ENDING 8", false},     {1, 0x1B, "STAFF ROLL", false},    {1, 0x0A, "SHORT TUNE 10", true},
    {1, 0x1C, "SHORT TUNE 28", true},  {1, 0x08, "SHORT TUNE 8", true},  {1, 0x1E, "SHORT TUNE 30", true},  {1, 0x20, "SHORT TUNE 32", true},
    {2, 0x07, "SHORT TUNE 7", true},   {2, 0x06, "SHORT TUNE 6", true},  {2, 0x04, "WINNER 1", true},       {2, 0x05, "WINNER 2", true},
    {2, 0x09, "CONTINUE", true},       {2, 0x25, "SHIN AKUMA", false},   {2, 0x29, "BONUS GAME", true},     {2, 0x14, "ENDING 1", false},
    {2, 0x15, "ENDING 2", false},      {2, 0x16, "ENDING 3", true},      {2, 0x17, "ENDING 4", false},      {2, 0x18, "ENDING 5", true},
    {2, 0x19, "ENDING 6", false},      {2, 0x1A, "ENDING 7", true},      {2, 0x1F, "ENDING 8", false},      {2, 0x1B, "STAFF ROLL", false},
    {2, 0x0A, "SHORT TUNE 10", true},  {2, 0x1C, "SHORT TUNE 28", true}, {2, 0x08, "SHORT TUNE 8", true},   {2, 0x1E, "SHORT TUNE 30", true},
};

// Yamaha's ADPCM, as the Dreamcast's sound chip has it: four bits a sample, the step grows with the big ones
constexpr int kSteps[8] = {230, 230, 230, 230, 307, 409, 512, 614};
struct Channel {
    int value = 0, step = 127;
    int16_t Next(int bits)
    {
        const int change = (step * (2 * (bits & 7) + 1)) >> 3;
        value = std::clamp(bits & 8 ? value - change : value + change, -32768, 32767);
        step = std::clamp((step * kSteps[bits & 7]) >> 8, 127, 24576);
        return int16_t(value);
    }
};

uint32_t Small(std::span<const uint8_t> bytes, size_t at) { return uint32_t(bytes[at]) | uint32_t(bytes[at + 1]) << 8 | uint32_t(bytes[at + 2]) << 16 | uint32_t(bytes[at + 3]) << 24; }
// The disc's program is loaded here, and its list has addresses
constexpr uint32_t kLoaded = 0x8C010000;
// Of a song in the list: where it repeats from, its last byte, 0xFF when it repeats, its name's address. Then how the decoder stands at the start of
// the repeat, which we work out ourselves by decoding up to there.
constexpr size_t kStart = 4, kEnd = 8, kRepeats = 12, kName = 16, kRecord = 36;

constexpr const char* kList = "songs.bin";  // the same kind of list as a music pack's (dlc_files.h)
constexpr const char* kDropped = "delete-me";  // in the songs' folder
constexpr size_t kLeast = 4000;             // bytes, a tenth of a second: the shortest song has thirty times that
constexpr uint32_t kVolume = 90;            // as the packs have theirs, 80 to 100; Louder has made the songs as loud as those

bool Write(const fs::path& file, std::span<const uint8_t> bytes)
{
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    out.close();
    return bool(out);
}

std::vector<uint8_t> Read(const fs::path& file, size_t most)
{
    std::ifstream in(file, std::ios::binary);
    std::vector<uint8_t> bytes(most);
    in.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(most));
    bytes.resize(size_t(std::max<std::streamsize>(in.gcount(), 0)));
    return bytes;
}

// Whole: as long as its own head says. One that was cut short would end in noise, or the game would read past its end.
bool Whole(const fs::path& file)
{
    const auto samples = PlainSamples(Read(file, kPlainHead));
    std::error_code error;
    const auto size = fs::file_size(file, error);
    return samples && !error && size == kPlainHead + uint64_t(*samples) * 4;
}

}  // namespace

std::span<const OldSong> OldSongs() { return kSongs; }

const char* OldGameName(int game) { return game == 1 ? "New Generation" : "2nd Impact"; }

const OldSong* OldSongAt(int place)
{
    const auto found = std::ranges::find_if(kSongs, [&](const OldSong& song) { return OldSongPlace(song) == place; });
    return found == std::end(kSongs) ? nullptr : &*found;
}

std::string OldSongFile(const OldSong& song)
{
    char name[16];
    std::snprintf(name, sizeof name, "OLD_%s_%02X", song.game == 1 ? "NG" : "2I", unsigned(song.number));
    return name;
}

std::string OldSongOnDisc(const OldSong& song)
{
    char name[24];
    std::snprintf(name, sizeof name, "%s/M%d%02X.ADP", song.game == 1 ? "SFNG" : "SFNG2", song.game, unsigned(song.number));
    return name;
}

std::vector<int16_t> DecodeDiscSong(std::span<const uint8_t> file)
{
    std::vector<int16_t> stereo;
    stereo.reserve(file.size() * 2);
    Channel left, right;
    for (const uint8_t both : file) {
        stereo.push_back(left.Next(both >> 4));
        stereo.push_back(right.Next(both & 15));
    }
    return stereo;
}

int16_t Louder(int16_t sample)
{
    constexpr double kBend = 24576, kLeft = 32767 - kBend;
    const double twice = 2.0 * sample, size = std::abs(twice);
    if (size <= kBend) return int16_t(twice);
    return int16_t(std::copysign(kBend + kLeft * (1 - std::exp((kBend - size) / kLeft)), twice));
}

std::optional<DiscLoop> LoopOnDisc(std::span<const uint8_t> program, std::string_view file, size_t size)
{
    if (file.empty() || program.size() < kRecord) return {};
    // The name, with the zero that ends it and not in the middle of a longer one
    std::string name(file);
    name.push_back('\0');
    const auto begin = program.begin(), end = program.end();
    for (auto found = std::search(begin, end, name.begin(), name.end()); found != end; found = std::search(found + 1, end, name.begin(), name.end())) {
        const size_t at = size_t(found - begin);
        if (at && program[at - 1]) continue;
        // Who points at it is its line of the list
        std::array<uint8_t, 4> address{};
        for (int i = 0; i < 4; ++i) address[size_t(i)] = uint8_t((kLoaded + uint32_t(at)) >> (8 * i));
        for (auto line = std::search(begin, end, address.begin(), address.end()); line != end; line = std::search(line + 1, end, address.begin(), address.end())) {
            const size_t name_at = size_t(line - begin);
            if (name_at < kName || name_at - kName + kRecord > program.size()) continue;
            const size_t record = name_at - kName;
            const uint32_t start = Small(program, record + kStart), last = Small(program, record + kEnd), repeats = Small(program, record + kRepeats);
            if (uint64_t(last) + 1 != size) continue;
            if (repeats != 0xFF || start >= last) return {};
            return DiscLoop{start};
        }
    }
    return {};
}

PlainSong MakeOldSong(std::span<const uint8_t> file, const std::optional<DiscLoop>& loop)
{
    auto sound = DecodeDiscSong(file);
    std::ranges::transform(sound, sound.begin(), Louder);
    const size_t samples = sound.size() / 2;
    if (loop && loop->start < samples) {
        if (auto song = PlainPieces(sound, kDiscRate, Loop{loop->start, samples})) return std::move(*song);
    } else if (samples > kOnceSeconds * kDiscRate) {
        if (auto song = PlainPieces(sound, kDiscRate)) return std::move(*song);
    }
    PlainSong song;
    const size_t made = size_t(uint64_t(samples) * kSongRate / kDiscRate);
    song.pieces.push_back(PlainFile(Resampled(sound, 0, double(samples), made)));
    song.samples = uint32_t(made);
    return song;
}

std::vector<std::string> FilesOf(const Song& song)
{
    if (song.kind != 1) return {song.name + ".xma"};
    std::vector<std::string> files;
    for (uint32_t piece = 0; piece <= song.last && piece < kMostPieces; ++piece) files.push_back(song.name + PieceName(piece) + ".xma");
    return files;
}

fs::path OldMusicFolder(const fs::path& data) { return data / "music" / "old"; }

std::vector<Song> OldMusicHere(const fs::path& data)
{
    const fs::path folder = OldMusicFolder(data);
    const auto list = ReadSongs(Read(folder / kList, 1 << 16));
    std::vector<Song> songs;
    if (!list || OldMusicDropped(data)) return songs;
    for (const Song& song : *list) {
        const OldSong* const old = OldSongAt(song.place);
        // Only what we made ourselves, as we make it
        if (!old || song.name != OldSongFile(*old) || song.last >= kMostPieces || song.first > song.last || std::ranges::find(songs, song.place, &Song::place) != songs.end()) continue;
        const auto files = FilesOf(song);
        if (std::ranges::all_of(files, [&](const std::string& file) { return Whole(folder / "Sound" / "BGM" / file); })) songs.push_back(song);
    }
    return songs;
}

std::string AddOldMusic(const DiscFile& disc, const fs::path& data, const std::function<bool(size_t done, size_t all)>& go_on, uint64_t room)
{
    const fs::path folder = OldMusicFolder(data), fresh = data / "music" / "old.new", old = data / "music" / "old.gone";
    std::error_code error;
    fs::remove_all(fresh, error);
    fs::remove_all(old, error);
    const auto leave = [&](std::string why) {
        std::error_code none;
        fs::remove_all(fresh, none);
        return why;
    };
    fs::create_directories(fresh / "Sound" / "BGM", error);
    if (error) return leave("The folder for the songs couldn't be made.");
    if (const auto space = fs::space(fresh, error); !error && space.available < room)
        return leave("Not enough room on the disk: the songs need about " + std::to_string(room >> 20) + " MB, and " + std::to_string(space.available >> 20) + " MB are free.");
    const auto program = disc("SFNG2/SF3_2ND.BIN");
    if (!program || program->size() < kRecord) return leave("That disc's own list of its songs couldn't be read. Nothing was changed.");
    std::vector<Song> list;
    const size_t all = std::size(kSongs);
    for (size_t i = 0; i < all; ++i) {
        const OldSong& one = kSongs[i];
        if (go_on && !go_on(i, all)) return leave(kOldMusicStopped);
        const std::string path = OldSongOnDisc(one);
        const auto file = disc(path);
        if (!file || file->size() < kLeast) return leave("The song " + path + " on that disc couldn't be read. Nothing was changed.");
        std::string name = path.substr(path.find('/') + 1);
        std::ranges::transform(name, name.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; });
        const PlainSong made = MakeOldSong(*file, LoopOnDisc(*program, name, file->size()));
        Song song;
        song.name = OldSongFile(one);
        song.kind = made.pieces.size() > 1 ? 1 : 0;
        song.place = OldSongPlace(one);
        song.volume = kVolume;
        song.first = made.first, song.last = made.last;
        song.id = uint32_t(1000 + song.place);  // none of the game's list: there it only ever takes another song's place
        const auto files = FilesOf(song);
        for (size_t piece = 0; piece < files.size(); ++piece)
            if (!Write(fresh / "Sound" / "BGM" / files[piece], made.pieces[piece])) return leave("The songs couldn't be written. Is the disk full? Nothing was changed.");
        list.push_back(std::move(song));
    }
    if (!Write(fresh / kList, WriteSongs(list))) return leave("The songs couldn't be written. Is the disk full? Nothing was changed.");
    if (fs::exists(folder, error)) {
        fs::rename(folder, old, error);
        if (error) return leave("The songs from before are in use. Restart the game and make them again.");
    }
    fs::rename(fresh, folder, error);
    if (error) {
        std::error_code none;
        fs::rename(old, folder, none);
        return leave("The songs couldn't be put in their place. Nothing was changed.");
    }
    fs::remove_all(old, error);
    return "";
}

bool DropOldMusic(const fs::path& data)
{
    std::error_code error;
    return !fs::exists(OldMusicFolder(data), error) || Write(OldMusicFolder(data) / kDropped, std::vector<uint8_t>{1});
}

bool OldMusicDropped(const fs::path& data)
{
    std::error_code error;
    return fs::exists(OldMusicFolder(data) / kDropped, error);
}

bool RemoveOldMusic(const fs::path& data)
{
    const fs::path folder = OldMusicFolder(data), old = data / "music" / "old.gone";
    std::error_code error;
    if (!fs::exists(folder, error)) return true;
    // Away in one step, or not at all: while one of them plays Windows lets nothing of it go
    fs::remove_all(old, error);
    fs::rename(folder, old, error);
    if (error) return false;
    fs::remove_all(old, error);
    return true;
}

}  // namespace sf3tsoereborn::menu
