// Add-ons: a small package made here, and the songs of a music pack in the game's list.
//   dlc_files_test [folder with real packages] [the game's files]
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.h"
#include "menu/dlc_files.h"

using namespace sf3tsoereborn::menu;
namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

namespace {

void Put(Bytes& data, size_t at, uint32_t value, int bytes, bool big = true)
{
    if (data.size() < at + size_t(bytes)) data.resize(at + size_t(bytes));
    for (int i = 0; i < bytes; ++i) data[at + size_t(i)] = uint8_t(value >> 8 * (big ? bytes - 1 - i : i));
}
void Text(Bytes& data, size_t at, const std::string& text)
{
    if (data.size() < at + text.size()) data.resize(at + text.size());
    std::copy(text.begin(), text.end(), data.begin() + std::ptrdiff_t(at));
}
struct File { std::string name; Bytes data; };

// A package as the console has them: a head, a table of what comes after what, a block with the names, then the files.
Bytes Make(const std::vector<File>& files, const std::string& title)
{
    constexpr size_t kStart = 0xB000, kBlock = 0x1000;
    Bytes data;
    Text(data, 0, "LIVE");
    Put(data, 0x340, 0xAD0E, 4);
    Put(data, 0x344, 2, 4);
    Put(data, 0x360, 0x58410B16, 4);
    data.resize(kStart);
    data[0x379 + 2] = 1;
    Put(data, 0x379 + 3, 1, 2, false);
    Put(data, 0x379 + 5, 0, 3, false);
    for (size_t i = 0; i < title.size(); ++i) data[0x411 + 2 * i + 1] = uint8_t(title[i]);
    const auto place = [&](size_t block) { return kStart + (block + 1) * kBlock; };
    const auto next = [&](size_t block, uint32_t to) { Put(data, kStart + block * 0x18 + 0x14, to, 4); };
    data.resize(place(1));
    next(0, 0xFFFFFF);
    size_t block = 1, row = 0;
    for (const File& file : files) {
        const size_t at = place(0) + 0x40 * row++;
        Text(data, at, file.name);
        data[at + 0x28] = uint8_t(file.name.size());
        Put(data, at + 0x2F, uint32_t(block), 3, false);
        Put(data, at + 0x32, 0xFFFF, 2);
        Put(data, at + 0x34, uint32_t(file.data.size()), 4);
        const size_t blocks = (file.data.size() + kBlock - 1) / kBlock;
        data.resize(place(block + blocks));
        std::copy(file.data.begin(), file.data.end(), data.begin() + std::ptrdiff_t(place(block)));
        for (size_t i = 0; i < blocks; ++i) next(block + i, i + 1 == blocks ? 0xFFFFFF : uint32_t(block + i + 1));
        block += blocks;
    }
    return data;
}
void Save(const fs::path& path, const Bytes& data)
{
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
}
Bytes Load(const fs::path& path)
{
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

std::vector<Song> GameSongs()
{
    std::vector<Song> songs;
    for (int stage = 0; stage < 16; ++stage)
        for (int part = 0; part < 3; ++part) songs.push_back({"G" + std::to_string(stage), 1, part ? -1 : stage, 60, 1, 8, uint32_t(songs.size())});
    songs.push_back({"over", 0, -1, 60, 0, 0, 48});
    songs.push_back({"select", 1, 16, 60, 1, 8, 49});
    songs.push_back({"versus", 1, 17, 60, 1, 8, 50});
    songs.push_back({"menu", 2, 18, 60, 0, 0, 51});
    return songs;
}

}  // namespace

int main(int count, char** words)
{
    const auto root = fs::temp_directory_path() / "sf3-dlc-test";
    fs::remove_all(root);
    const fs::path from = root / "from", data = root / "data", game = root / "game";

    // The list of songs
    const auto songs = GameSongs();
    CHECK(ReadSongs(WriteSongs(songs)) == songs);
    Bytes cut = WriteSongs(songs);
    cut.pop_back();
    CHECK(!ReadSongs(cut) && !ReadSongs({}) && !ReadSongs(Bytes{0, 0, 0, 0}));
    const std::vector<Song> pack = {{"P_A", 1, 2, 80, 1, 1, 116}, {"P_B", 1, 2, 70, 1, 1, 117}, {"P_A", 1, 2, 80, 1, 1, 118},
                                    {"P_SEL", 2, 16, 50, 0, 0, 119}, {"P_MENU", 2, 18, 40, 0, 0, 120}};
    const auto mixed = WithPack(songs, pack);
    CHECK(mixed.size() == songs.size());
    for (size_t i = 0; i < mixed.size(); ++i) {
        CHECK(mixed[i].id == songs[i].id && mixed[i].place == songs[i].place);
        const std::string want = i == 6 || i == 8 ? "P_A" : i == 7 ? "P_B" : i == 49 || i == 50 ? "P_SEL" : i == 51 ? "P_MENU" : songs[i].name;
        CHECK(mixed[i].name == want);
    }
    CHECK(mixed[7].volume == 70 && mixed[7].last == 1);

    // An add-on
    const Bytes big(9000, 7), small{1, 2, 3};
    Save(from / "one" / "AAAA", Make({{"DLCPackInfo.inf", small}, {"big.dds", big}}, "Colours"));
    Save(from / "two" / "AAAA", Make({{"DLCPackInfo.inf", small}}, "The same name again"));
    Save(from / "readme.txt", Bytes(5000, 'x'));
    CHECK(FindDlc(from).size() == 1 && DlcTitle(from / "one" / "AAAA") == "Colours" && !DlcTitle(from / "readme.txt"));
    CHECK(FindDlc(root / "nowhere").empty() && InstalledDlc(data).empty() && MusicPacks(data).empty());
    CHECK(InstallDlc(from / "one" / "AAAA", data).kind == DlcResult::kInstalled);
    const fs::path place = data / "0000000000000000" / "58410B16" / "00000002" / "AAAA";
    CHECK(Load(place / "big.dds") == big && Load(place / "DLCPackInfo.inf") == small);
    CHECK(Load(data / "0000000000000000" / "58410B16" / "Headers" / "00000002" / "AAAA.header").size() == 0x14C);
    CHECK(InstallDlc(from / "one" / "AAAA", data).kind == DlcResult::kThere);
    CHECK(InstalledDlc(data) == std::vector<std::string>{"Colours"});

    // A broken one leaves the good one alone.
    Bytes broken = Load(from / "one" / "AAAA");
    broken.resize(broken.size() - 0x2000);
    Save(from / "three" / "AAAA", broken);
    const auto failed = InstallDlc(from / "three" / "AAAA", data);
    CHECK(failed.kind == DlcResult::kFailed && !failed.why.empty() && Load(place / "big.dds") == big);
    Save(from / "four" / "BBBB", Make({{"../out", small}}, "Bad"));
    CHECK(InstallDlc(from / "four" / "BBBB", data).kind == DlcResult::kFailed && !fs::exists(place.parent_path() / "out"));
    CHECK(InstallDlc(from / "readme.txt", data).kind == DlcResult::kFailed);

    // A music pack
    std::vector<File> music = {{"DLC_MP_01.bin", WriteSongs(pack)}, {"DLCPackInfo.inf", small}};
    for (const char* name : {"P_A_00.xma", "P_A_01.xma", "P_B_00.xma", "P_B_01.xma", "P_SEL.xma"}) music.push_back({name, small});
    Save(from / "music" / "CCCC", Make(music, "Music Pack 1"));
    Save(game / "Sound" / "MusicTable" / "Original.bin", WriteSongs(songs));
    CHECK(InstallDlc(from / "music" / "CCCC", data).kind == DlcResult::kInstalled);
    CHECK(MusicPacks(data) == std::vector<int>{1} && InstalledDlc(data).size() == 2);
    CHECK(!fs::exists(place.parent_path() / "CCCC"));    // the game itself mustn't see it
    CHECK(!MusicPack(data, 1) && !MusicPack(data, 2));   // P_MENU.xma isn't there; and no second pack
    CHECK(sf3tsoereborn::menu::GameSongs(game) == songs && sf3tsoereborn::menu::GameSongs(from).empty());
    music.push_back({"P_MENU.xma", small});
    Save(from / "music" / "CCCC", Make(music, "Music Pack 1"));
    CHECK(InstallDlc(from / "music" / "CCCC", data).kind == DlcResult::kInstalled);
    const fs::path folder = MusicFolder(data, 1), old = folder / "Sound" / "MusicTable" / "Original.bin";
    Save(old, small);  // an older build's
    CHECK(MusicPack(data, 1) == pack && !fs::exists(old));
    CHECK(Load(folder / "Sound" / "BGM" / "P_B_01.xma") == small);
    CHECK(InstallDlc(from / "music" / "CCCC", data).kind == DlcResult::kThere);

    if (count > 2) {
        for (const auto& package : FindDlc(words[1])) CHECK(InstallDlc(package, root / "real").kind == DlcResult::kInstalled);
        CHECK(MusicPacks(root / "real").size() == 2 && MusicPack(root / "real", 1) && MusicPack(root / "real", 2));
    }
    fs::remove_all(root);
    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
