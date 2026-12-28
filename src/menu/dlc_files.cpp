#include "menu/dlc_files.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <utility>

namespace sf3tsoereborn::menu {
namespace {

using Bytes = std::vector<uint8_t>;
using View = std::span<const uint8_t>;
namespace fs = std::filesystem;

constexpr uint32_t kGame = 0x58410B16, kAddOn = 2;
constexpr const char* kShared = "0000000000000000";  // what every player on the PC can use
constexpr const char* kGameName = "58410B16";
constexpr const char* kAddOnName = "00000002";

uint32_t Big(View data, size_t at, int bytes = 4)
{
    uint32_t value = 0;
    for (int i = 0; i < bytes; ++i) value = value << 8 | (at + size_t(i) < data.size() ? data[at + size_t(i)] : 0u);
    return value;
}
uint32_t Little(View data, size_t at, int bytes)
{
    uint32_t value = 0;
    for (int i = 0; i < bytes; ++i) value |= (at + size_t(i) < data.size() ? uint32_t(data[at + size_t(i)]) : 0u) << (8 * i);
    return value;
}
void PutBig(Bytes& data, uint32_t value)
{
    for (int shift = 24; shift >= 0; shift -= 8) data.push_back(uint8_t(value >> shift));
}

Bytes ReadFile(const fs::path& path, size_t most = size_t(-1))
{
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    in.seekg(0, std::ios::end);
    const auto size = in.tellg();
    if (size <= 0) return {};
    Bytes data(std::min(size_t(size), most));
    in.seekg(0);
    in.read(reinterpret_cast<char*>(data.data()), std::streamsize(data.size()));
    if (!in) return {};
    return data;
}
bool WriteFile(const fs::path& path, View data)
{
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
    out.close();
    return bool(out);
}

// ---- The package: blocks of 4 KB, with tables between them that say which block comes after which ----

constexpr size_t kTypeAt = 0x344, kTitleIdAt = 0x360, kHeaderSizeAt = 0x340, kVolumeAt = 0x379, kVolumeTypeAt = 0x3A9, kNameAt = 0x411;
constexpr size_t kNameSize = 0x100, kHead = kNameAt + kNameSize;

bool IsPackage(View head)
{
    if (head.size() < kHead) return false;
    const std::string_view magic(reinterpret_cast<const char*>(head.data()), 4);
    return (magic == "CON " || magic == "LIVE" || magic == "PIRS") && Big(head, kTitleIdAt) == kGame && Big(head, kTypeAt) == kAddOn;
}

// 16-bit letters, the first byte the higher one, to UTF-8
std::string Text(View letters)
{
    std::string out;
    for (size_t at = 0; at + 1 < letters.size(); at += 2) {
        const uint32_t c = Big(letters, at, 2);
        if (!c) break;
        if (c < 0x80) out += char(c);
        else if (c < 0x800) out += {char(0xC0 | c >> 6), char(0x80 | (c & 63))};
        else out += {char(0xE0 | c >> 12), char(0x80 | (c >> 6 & 63)), char(0x80 | (c & 63))};
    }
    return out;
}
std::string TitleOf(View head, const fs::path& file)
{
    std::string title = Text(head.subspan(kNameAt, kNameSize));
    return title.empty() ? file.filename().string() : title;
}

class Package {
public:
    explicit Package(Bytes data) : data_(std::move(data))
    {
        if (Big(data_, kVolumeTypeAt)) throw std::runtime_error("it's a kind of package that isn't known here");
        flags_ = data_.at(kVolumeAt + 2);
        tables_ = flags_ & 1 ? 1 : 2;
        steps_[0] = 170 + tables_;
        steps_[1] = 170 * 170 + 171 * tables_;
        start_ = (size_t(Big(data_, kHeaderSizeAt)) + 0xFFF) / 0x1000 * 0x1000;
        blocks_ = Big(data_, kVolumeAt + 0x1C);
    }

    struct File {
        fs::path path;
        Bytes data;
    };
    std::vector<File> Files() const
    {
        struct Row { std::string name; bool folder; uint32_t first, size, parent; };
        std::vector<Row> rows;
        uint32_t block = Little(data_, kVolumeAt + 5, 3);
        for (uint32_t i = Little(data_, kVolumeAt + 3, 2); i > 0 && block != kEnd; --i) {
            const View table = Block(block);
            for (size_t at = 0; at + 0x40 <= table.size() && table[at]; at += 0x40) {
                const uint8_t about = table[at + 0x28];
                rows.push_back({{table.begin() + std::ptrdiff_t(at), table.begin() + std::ptrdiff_t(at + std::min(about & 63, 40))}, (about & 0x80) != 0,
                                Little(table, at + 0x2F, 3), Big(table, at + 0x34), Big(table, at + 0x32, 2)});
            }
            block = Next(block);
        }
        std::vector<File> files;
        for (const Row& row : rows) {
            if (row.folder) continue;
            fs::path path = Safe(row.name);
            uint32_t parent = row.parent;
            for (int depth = 0; parent != 0xFFFF; ++depth) {
                if (parent >= rows.size() || depth > 8) throw std::runtime_error(kDamaged);
                path = Safe(rows[parent].name) / path;
                parent = rows[parent].parent;
            }
            files.push_back({std::move(path), Read(row.first, row.size)});
        }
        return files;
    }

private:
    static constexpr uint32_t kEnd = 0xFFFFFF;
    static constexpr const char* kDamaged = "the file isn't complete. Copy or download it again";

    // Names come from the package, and mustn't lead anywhere else.
    static fs::path Safe(const std::string& name)
    {
        if (name.empty() || name == "." || name == ".." || name.find_first_of("/\\:") != name.npos) throw std::runtime_error(kDamaged);
        return fs::path(name);
    }
    View Block(uint32_t number) const
    {
        size_t place = number;
        for (size_t base = 170, level = 0; level < 3; ++level, base *= 170) {
            place += (number + base) / base * tables_;
            if (number < base) break;
        }
        return At(start_ + place * 0x1000);
    }
    View At(size_t at) const
    {
        if (at + 0x1000 > data_.size()) {
            if (at >= data_.size()) throw std::runtime_error(kDamaged);
            return View(data_).subspan(at);  // the last one may be cut off
        }
        return View(data_).subspan(at, 0x1000);
    }
    // Where the table of that level is that has this block in it
    size_t Table(uint32_t number, int level) const
    {
        size_t place = 0;
        if (level == 0) {
            if (number >= 170) {
                place = number / 170 * steps_[0] + (number / (170 * 170) + 1) * tables_;
                if (number >= 170 * 170) place += tables_;
            }
        } else if (level == 1) {
            place = number < 170 * 170 ? steps_[0] : number / (170 * 170) * steps_[1] + tables_;
        } else {
            place = steps_[1];
        }
        return start_ + place * 0x1000;
    }
    uint32_t Next(uint32_t number) const
    {
        const auto about = [&](int level, size_t other, uint32_t row) { return Big(At(Table(number, level) + other), row * 0x18 + 0x14); };
        size_t other = 0;  // each table is there twice in a package that can be written to, and the level above says which one counts
        if (!(flags_ & 1)) {
            const auto pick = [](bool second) { return second ? size_t(0x1000) : size_t(0); };
            other = pick(flags_ >> 1 & 1);
            if (blocks_ > 170 * 170) other = pick(about(2, other, number / (170 * 170) % 170) & 0x40000000);
            if (blocks_ > 170) other = pick(about(1, other, number / 170 % 170) & 0x40000000);
        }
        return about(0, other, number % 170) & 0xFFFFFF;
    }
    Bytes Read(uint32_t block, size_t size) const
    {
        if (size > data_.size()) throw std::runtime_error(kDamaged);
        Bytes out;
        out.reserve(size);
        while (out.size() < size) {
            if (block == kEnd) throw std::runtime_error(kDamaged);
            const View part = Block(block);
            const size_t want = std::min(size - out.size(), size_t(0x1000));
            if (part.size() < want) throw std::runtime_error(kDamaged);
            out.insert(out.end(), part.begin(), part.begin() + std::ptrdiff_t(want));
            block = Next(block);
        }
        return out;
    }

    Bytes data_;
    uint8_t flags_ = 0;
    size_t tables_ = 1, steps_[2]{}, start_ = 0;
    uint32_t blocks_ = 0;
};

// ---- Where things go ----

fs::path AddOns(const fs::path& data) { return data / kShared / kGameName / kAddOnName; }
fs::path Headers(const fs::path& data) { return data / kShared / kGameName / "Headers" / kAddOnName; }
fs::path Music(const fs::path& data, int pack) { return data / "music" / ("pack-" + std::to_string(pack)); }
constexpr const char* kTitleFile = "title.txt";
constexpr const char* kList = "songs.bin";

// What the engine reads to list an add-on: a description, and then that it may be used.
Bytes Header(View package, const std::string& file)
{
    Bytes header;
    PutBig(header, 1);
    PutBig(header, kAddOn);
    header.insert(header.end(), package.begin() + kNameAt, package.begin() + kNameAt + kNameSize);
    const std::string name = file.substr(0, 42);
    header.insert(header.end(), name.begin(), name.end());
    header.resize(0x13C);
    PutBig(header, kGame);
    header.resize(0x148);
    header.insert(header.end(), 4, 0xFF);
    return header;
}

// The number of a music pack, from the name of its list: DLC_MP_01.bin
std::optional<int> MusicPackIn(const std::vector<Package::File>& files)
{
    for (const auto& file : files)
        for (const int pack : {1, 2})
            if (file.path == "DLC_MP_0" + std::to_string(pack) + ".bin") return pack;
    return {};
}

bool Same(const fs::path& folder, const std::vector<Package::File>& files)
{
    std::error_code error;
    return std::ranges::all_of(files, [&](const auto& file) {
        const auto size = fs::file_size(folder / file.path, error);
        return !error && size == file.data.size();
    });
}

// Writes the files to a new folder and then puts that in its place.
void Put(const std::vector<Package::File>& files, const fs::path& place, const fs::path& data)
{
    const fs::path fresh = data / "dlc-new", old = data / "dlc-old";
    std::error_code error;
    fs::remove_all(fresh, error);
    fs::remove_all(old, error);
    for (const auto& file : files) {
        const fs::path to = fresh / file.path;
        fs::create_directories(to.parent_path(), error);
        if (!WriteFile(to, file.data)) {
            fs::remove_all(fresh, error);
            throw std::runtime_error("it couldn't be written. Is the disk full?");
        }
    }
    fs::create_directories(place.parent_path(), error);
    if (fs::exists(place, error)) {
        fs::rename(place, old, error);
        if (error) {
            fs::remove_all(fresh, error);
            throw std::runtime_error("the game is using it. Restart the game and try again");
        }
    }
    fs::rename(fresh, place, error);
    if (error) {
        std::error_code none;
        fs::rename(old, place, none);
        fs::remove_all(fresh, none);
        throw std::runtime_error("it couldn't be put in its place");
    }
    fs::remove_all(old, error);
}

}  // namespace

std::optional<std::string> DlcTitle(const fs::path& package)
{
    const Bytes head = ReadFile(package, kHead);
    if (!IsPackage(head)) return {};
    return TitleOf(head, package);
}

std::vector<fs::path> FindDlc(const fs::path& folder)
{
    std::vector<fs::path> found;
    std::set<fs::path> names;
    std::error_code error;
    const auto look = [&](const fs::directory_entry& one) {
        std::error_code none;
        if (!one.is_regular_file(none) || names.contains(one.path().filename()) || !DlcTitle(one.path())) return;
        names.insert(one.path().filename());
        found.push_back(one.path());
    };
    for (fs::recursive_directory_iterator at(folder, fs::directory_options::skip_permission_denied, error), end; !error && at != end; at.increment(error)) look(*at);
    std::ranges::sort(found);
    return found;
}

DlcResult InstallDlc(const fs::path& package, const fs::path& data)
{
    DlcResult result;
    result.title = "A file";
    try {
        Bytes bytes = ReadFile(package);
        if (!IsPackage(bytes)) throw std::runtime_error("it isn't an add-on for this game");
        result.title = TitleOf(bytes, package);
        const std::string name = package.filename().string();
        const Bytes header = Header(bytes, name);
        std::vector<Package::File> files = Package(std::move(bytes)).Files();
        if (files.empty()) throw std::runtime_error("there's nothing in it");

        if (const auto pack = MusicPackIn(files)) {
            std::vector<Package::File> music;
            for (auto& file : files) {
                if (file.path.extension() == ".xma") music.push_back({fs::path("Sound") / "BGM" / file.path, std::move(file.data)});
                else if (file.path.extension() == ".bin") music.push_back({kList, std::move(file.data)});
            }
            music.push_back({kTitleFile, Bytes(result.title.begin(), result.title.end())});
            const auto list = std::ranges::find(music, fs::path(kList), &Package::File::path);
            if (list == music.end() || !ReadSongs(list->data)) throw std::runtime_error("its list of songs can't be read");
            result.kind = Same(Music(data, *pack), music) ? DlcResult::kThere : DlcResult::kInstalled;
            if (result.kind == DlcResult::kInstalled) Put(music, Music(data, *pack), data);
            return result;
        }

        std::error_code error;
        const fs::path place = AddOns(data) / name, about = Headers(data) / (name + ".header");
        result.kind = Same(place, files) && fs::exists(about, error) ? DlcResult::kThere : DlcResult::kInstalled;
        if (result.kind == DlcResult::kThere) return result;
        if (!Same(place, files)) Put(files, place, data);
        fs::create_directories(about.parent_path(), error);
        if (!WriteFile(about, header)) throw std::runtime_error("it couldn't be written. Is the disk full?");
    } catch (const std::exception& problem) {
        result.kind = DlcResult::kFailed;
        result.why = problem.what();
    }
    return result;
}

std::vector<std::string> InstalledDlc(const fs::path& data)
{
    std::vector<std::string> titles;
    std::error_code error;
    for (fs::directory_iterator at(Headers(data), error), end; !error && at != end; at.increment(error)) {
        const Bytes header = ReadFile(at->path());
        std::error_code none;
        if (header.size() < 0x148 || !fs::is_directory(AddOns(data) / at->path().stem(), none)) continue;
        titles.push_back(Text(View(header).subspan(8, kNameSize)));
    }
    for (const int pack : MusicPacks(data)) {
        const Bytes title = ReadFile(Music(data, pack) / kTitleFile);
        titles.emplace_back(title.begin(), title.end());
    }
    std::ranges::sort(titles);
    return titles;
}

std::vector<int> MusicPacks(const fs::path& data)
{
    std::vector<int> packs;
    std::error_code error;
    for (const int pack : {1, 2})
        if (fs::is_regular_file(Music(data, pack) / kList, error)) packs.push_back(pack);
    return packs;
}

fs::path MusicFolder(const fs::path& data, int pack) { return Music(data, pack); }

std::optional<std::vector<Song>> MusicPack(const fs::path& data, int pack)
{
    const fs::path folder = Music(data, pack);
    std::error_code error;
    // From when one pack played at a time: a changed copy of the game's list, which would still take the place of the game's own.
    fs::remove_all(folder / "Sound" / "MusicTable", error);
    auto own = ReadSongs(ReadFile(folder / kList));
    if (!own) return {};
    // A song whose files aren't there would leave a stage silent, or worse.
    const auto there = [&](const std::string& name) { return fs::is_regular_file(folder / "Sound" / "BGM" / (name + ".xma"), error); };
    for (const Song& song : *own) {
        if (song.kind != 1 && !there(song.name)) return {};
        for (uint32_t piece = 0; song.kind == 1 && piece <= song.last; ++piece)
            if ((!piece || piece >= song.first) && !there(song.name + (piece < 10 ? "_0" : "_") + std::to_string(piece))) return {};
    }
    return own;
}

std::vector<Song> GameSongs(const fs::path& game_files) { return ReadSongs(ReadFile(game_files / "Sound" / "MusicTable" / "Original.bin")).value_or(std::vector<Song>()); }

std::optional<std::vector<Song>> ReadSongs(View file)
{
    if (file.size() < 4) return {};
    std::vector<Song> songs(std::min(Big(file, 0), 1000u));
    size_t at = 4;
    for (Song& song : songs) {
        const size_t length = Big(file, at);
        if (!length || length > 50 || at + 4 + length + 24 > file.size()) return {};
        song.name.assign(file.begin() + std::ptrdiff_t(at + 4), file.begin() + std::ptrdiff_t(at + 4 + length));
        song.name.resize(std::min(song.name.find('\0'), song.name.size()));  // a pack's names end with a 0, the game's don't
        at += 4 + length;
        const auto number = [&] { return Big(file, std::exchange(at, at + 4)); };
        song.kind = number();
        song.place = int32_t(number());
        song.volume = number();
        song.first = number();
        song.last = number();
        song.id = number();
        const auto plain = [](char c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_'; };
        if (song.kind > 2 || song.last > 99 || song.volume > 127 || song.name.empty() || !std::ranges::all_of(song.name, plain)) return {};
    }
    if (songs.empty() || at != file.size()) return {};
    return songs;
}

Bytes WriteSongs(std::span<const Song> songs)
{
    Bytes out;
    PutBig(out, uint32_t(songs.size()));
    for (const Song& song : songs) {
        PutBig(out, uint32_t(song.name.size()));
        out.insert(out.end(), song.name.begin(), song.name.end());
        for (const uint32_t number : {song.kind, uint32_t(song.place), song.volume, song.first, song.last, song.id}) PutBig(out, number);
    }
    return out;
}

std::vector<Song> WithPack(std::vector<Song> game, std::span<const Song> pack)
{
    constexpr int kStages = 16;
    // The game picks a song by its number and looks at its place only to list them, so number and place stay.
    const auto put = [](Song& song, const Song& with) {
        const auto place = song.place;
        const auto id = song.id;
        song = with;
        song.place = place;
        song.id = id;
    };
    for (size_t i = 0; i < game.size(); ++i) {
        const int place = game[i].place;
        if (place < 0) continue;
        std::vector<const Song*> own;
        for (const Song& song : pack)
            if (song.place == place || (place == 17 && song.place == 16)) own.push_back(&song);  // the character select has two places
        if (own.empty()) continue;
        if (place >= kStages) {
            put(game[i], *own[0]);
            continue;
        }
        // The first of a stage's three has its place, and the other two come right after it, most of them without one.
        for (size_t part = 0; part < 3 && i + part < game.size(); ++part) put(game[i + part], *own[std::min(part, own.size() - 1)]);
        i += 2;
    }
    return game;
}

}  // namespace sf3tsoereborn::menu
