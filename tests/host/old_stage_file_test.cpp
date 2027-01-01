// What we look for in an old stage's files before the game gets them, with made-up ones. With <folder of a stage>: that one.
#include "menu/old_stage_file.h"

#include <algorithm>
#include <filesystem>
#include <fstream>

#include "check.h"

using namespace sf3tsoereborn::menu;

namespace {
using Bytes = std::vector<uint8_t>;

Bytes Pictures(int tiles, bool end = true)
{
    Bytes file;
    for (int i = 0; i < tiles; ++i) {
        const uint8_t size = uint8_t(17 + i % 4);  // the next piece begins at a multiple of 4
        file.insert(file.end(), {'p', 'T', 'E', 'X', 0, 0, 0, size, 8, 8, 2, 0x81, 0, 0, 0, 0});
        file.resize(file.size() + 4, uint8_t(i));
    }
    if (end) file.insert(file.end(), {'p', 'E', 'N', 'D'});
    return file;
}
void Save(const std::filesystem::path& path, const Bytes& bytes)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
}
}  // namespace

int main(int count, char** words)
{
    Bytes file = Pictures(kAllTiles);
    CHECK(LookThrough(file) && LookThrough(file)->tiles == kAllTiles && !LookThrough(file)->speed);
    const FarSpeed speed{0x1000, 0x11000};
    const auto mark = FarMark(speed);
    CHECK(mark == std::array<uint8_t, kFarMark>{'o', 'S', 'T', 'G', 0, 0, 0x10, 0, 0, 1, 0x10, 0, 0, 0, 0, 0});
    file.insert(file.end(), mark.begin(), mark.end());
    CHECK(LookThrough(file)->tiles == kAllTiles && LookThrough(file)->speed == speed);
    CHECK(LookThrough(file)->starts.size() == size_t(kAllTiles) && LookThrough(file)->starts[1] == 20 && LookThrough(file)->starts[2] == 40);
    file.resize(kPicturesRoom, 0);  // as the game has it: with nothing behind it, as long as its own
    CHECK(LookThrough(file)->speed == speed);
    CHECK(!LookThrough(std::span(file).first(Pictures(kAllTiles).size() + 15))->speed);

    // In front of the fighters: a third picture of as many tiles as the near one has, and how deep it is in the mark's 13th byte. One without the other
    // isn't a stage, and neither is one that's as deep as the fighters or deeper.
    {
        const auto with = [&](int tiles, uint8_t front) {
            Bytes all = Pictures(tiles);
            const auto its = FarMark(speed, front);
            all.insert(all.end(), its.begin(), its.end());
            return LookThrough(all);
        };
        const auto front = FarMark(speed, 20);
        CHECK(front[12] == 20 && std::ranges::equal(std::span(front).first(12), std::span(mark).first(12)) && !front[13] && !front[14] && !front[15]);
        CHECK(with(kAllTiles + kFrontTiles, 20) && with(kAllTiles + kFrontTiles, 20)->front == 20 && with(kAllTiles + kFrontTiles, 20)->speed == speed);
        CHECK(IsWhole(*with(kAllTiles + kFrontTiles, 20)) && IsWhole(*with(kAllTiles + kFrontTiles, 2)) && IsWhole(*with(kAllTiles + kFrontTiles, kFightersDepth - 1)));
        CHECK(IsWhole(*with(kAllTiles, 0)) && IsWhole(*LookThrough(Pictures(kAllTiles))));
        CHECK(!IsWhole(*with(kAllTiles, 20)) && !IsWhole(*with(kAllTiles + kFrontTiles, 0)) && !IsWhole(*with(kAllTiles + kFrontTiles, kFightersDepth)));
        CHECK(!IsWhole(*with(kOwnTiles, 0)) && !IsWhole(*with(kAllTiles + kFrontTiles + 1, 20)) && !IsWhole(*LookThrough(Pictures(kAllTiles + kFrontTiles))));
    }

    // In a fight: Ryu's waterfall goes half as far as the near picture, the jungle three quarters
    CHECK((FarShift({0x8000, 0x8000}, {612, 40}, {512, 0}) == FarStep{50 - 75, 20 - 35}) && FarShift({0x8000, 0x8000}, {512, 0}, {512, 0}) == FarStep{});
    CHECK(FarShift({}, {700, 64}, {512, 0}) == FarStep{});
    // Who won: the near one is at 512 there too, but began at 0. The winner and what he says were drawn 128 too far to the right (a third of the screen).
    for (const FarSpeed old : {FarSpeed{0x8000, 0x8000}, FarSpeed{0x1000, 0x8000}, FarSpeed{0xE000, 0x10000}}) CHECK(FarShift(old, {512, 0}, {0, 0}) == FarStep{});

    CHECK(!LookThrough({}) && !LookThrough(Pictures(5, false)) && LookThrough(Pictures(0))->tiles == 0);
    for (size_t size = 0; size < Pictures(3).size(); ++size) CHECK(!LookThrough(std::span(file).first(size)));
    Bytes bad = Pictures(3);
    bad[7] = 0;  // would never get on
    CHECK(!LookThrough(bad));
    bad[4] = 0xFF;
    CHECK(!LookThrough(bad));

    const auto folder = std::filesystem::temp_directory_path() / "old_stage_file_test";
    std::filesystem::remove_all(folder);
    std::string wrong;
    CHECK(!ReadOldStage(folder, wrong) && !wrong.empty());
    Save(folder / "Stage" / "stage13.ppg", Pictures(kAllTiles));
    CHECK(!ReadOldStage(folder, wrong));
    Save(folder / "Colors" / "bg130.bin", Bytes(100));
    CHECK(!ReadOldStage(folder, wrong));
    Save(folder / "Colors" / "bg130.bin", Bytes(kColoursRoom, 7));
    const auto stage = ReadOldStage(folder, wrong);
    CHECK(stage && stage->pictures == Pictures(kAllTiles) && stage->colours == Bytes(kColoursRoom, 7));
    {
        // With the third picture, and not with only the tiles or only the mark of it
        Bytes third = Pictures(kAllTiles + kFrontTiles), marked = third, short_one = Pictures(kAllTiles);
        const auto its = FarMark({}, 20);
        marked.insert(marked.end(), its.begin(), its.end()), short_one.insert(short_one.end(), its.begin(), its.end());
        Save(folder / "Stage" / "stage13.ppg", marked);
        CHECK(ReadOldStage(folder, wrong));
        Save(folder / "Stage" / "stage13.ppg", third);
        CHECK(!ReadOldStage(folder, wrong));
        Save(folder / "Stage" / "stage13.ppg", short_one);
        CHECK(!ReadOldStage(folder, wrong));
    }
    Save(folder / "Stage" / "stage13.ppg", Pictures(kOwnTiles));
    CHECK(ReadOldStage(folder, wrong));
    Save(folder / "Stage" / "stage13.ppg", Pictures(kAllTiles - 1));
    CHECK(!ReadOldStage(folder, wrong));
    Bytes big = Pictures(kAllTiles);
    big.resize(kPicturesRoom + 1);
    Save(folder / "Stage" / "stage13.ppg", big);
    CHECK(!ReadOldStage(folder, wrong));
    std::filesystem::remove_all(folder);

    if (count > 1) {
        const auto real = ReadOldStage(words[1], wrong);
        std::printf("%s\n", real ? "can be used" : wrong.c_str());
        CHECK(real);
    }
    if (!g_failed) std::puts("ok");
    return g_failed != 0;
}
