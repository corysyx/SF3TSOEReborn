// The old games' music, made from a disc: the decoder, the change of speed, where a song repeats, the files and the list. All with made-up data.
#include "menu/old_music.h"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>

#include "check.h"
#include "menu/music_length.h"
#include "menu/plain_song.h"

using namespace sf3tsoereborn::menu;

namespace {
using Bytes = std::vector<uint8_t>;

void PutSmall(Bytes& to, uint32_t value)
{
    for (int i = 0; i < 4; ++i) to.push_back(uint8_t(value >> (8 * i)));
}
// A program with the list's line for one song, as the disc's has it
Bytes Program(const char* name, uint32_t start, uint32_t last, uint32_t repeats)
{
    Bytes program(64, 0x11);
    program.back() = 0;  // the name before it ends here
    const uint32_t name_at = uint32_t(program.size());
    program.insert(program.end(), name, name + std::strlen(name) + 1);
    program.resize(128, 0);
    for (const uint32_t word : {0u, start, last, repeats, 0x8C010000u + name_at, 127u, 127u, 0u, 0u}) PutSmall(program, word);
    program.resize(program.size() + 40, 0x22);
    return program;
}
// A tone as the disc would have it: each sample the nearest step of the decoder itself
Bytes Tone(size_t samples, double every)
{
    static constexpr int kSteps[8] = {230, 230, 230, 230, 307, 409, 512, 614};
    Bytes file;
    int value = 0, step = 127;
    for (size_t i = 0; i < samples; ++i) {
        const int want = int(8000 * std::sin(2 * 3.14159265358979 * double(i) / every));
        int bits = std::min(7, std::abs(want - value) * 4 / step / 2);
        const int change = (step * (2 * bits + 1)) >> 3;
        if (want < value) value = std::max(value - change, -32768), bits |= 8;
        else value = std::min(value + change, 32767);
        step = std::clamp((step * kSteps[bits & 7]) >> 8, 127, 24576);
        file.push_back(uint8_t(bits << 4 | bits));
    }
    return file;
}
void Save(const std::filesystem::path& path, const Bytes& bytes)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
}
}  // namespace

int main()
{
    // The list: 40 songs, 20 of each game, no number twice, and none of those that the packs have (the stages', the opening, the character select)
    std::set<int> places;
    std::set<std::string> files;
    int first = 0;
    for (const OldSong& song : OldSongs()) {
        places.insert(OldSongPlace(song));
        files.insert(OldSongFile(song));
        first += song.game == 1;
        CHECK(OldSongPlace(song) > 63 && OldSongPlace(song) < 200 && OldSongAt(OldSongPlace(song)) == &song);
        const bool in_pack = song.number <= 2 || (song.number >= 0x0B && song.number <= 0x13) || song.number == 0x1D || (song.game == 2 && song.number >= 0x20 && song.number <= 0x24);
        CHECK(!in_pack && song.number <= (song.game == 1 ? 0x20 : 0x29));
    }
    CHECK(OldSongs().size() == 40 && places.size() == 40 && files.size() == 40 && first == 20 && !OldSongAt(60) && !OldSongAt(101));
    CHECK(OldSongFile(OldSongs()[0]) == "OLD_NG_03" && OldSongOnDisc(OldSongs()[0]) == "SFNG/M103.ADP" && OldSongOnDisc(*OldSongAt(140 + 0x1B)) == "SFNG2/M21B.ADP");
    CHECK(std::string(OldGameName(1)) == "New Generation" && std::string(OldGameName(2)) == "2nd Impact");
    // Named as the disc's own sound test names them: the list of numbers and the list of names beside it, both in the order that OldSongs() has.
    // Up to 2027-01-01 nine of these were "SHORT TUNE 6" and the like. The numbers are what players' files have, and stay.
    {
        constexpr const char* kFirst[] = {"VERSUS", "JUDGEMENT", "A NEW CHALLENGER", "A WINNER", "A WINNER (10 WINS)", "CONTINUE"};
        constexpr int kNumbers[] = {0x03, 0x07, 0x06, 0x04, 0x05, 0x09};
        constexpr const char* kLast[] = {"STAFF ROLL", "GAME OVER", "NAME ENTRY", "RANKING", "CAPCOM LOGO"};
        constexpr int kLastNumbers[] = {0x1B, 0x0A, 0x1C, 0x08, 0x1E};
        for (const int game : {1, 2}) {
            const int from = game == 1 ? 100 : 140;
            for (size_t i = game == 1 ? 0 : 1; i < std::size(kFirst); ++i)  // 2nd Impact's VERSUS isn't on the disc
                CHECK(OldSongAt(from + kNumbers[i]) && OldSongAt(from + kNumbers[i])->name == std::string(kFirst[i]) && OldSongAt(from + kNumbers[i])->brief);
            for (size_t i = 0; i < std::size(kLast); ++i) CHECK(OldSongAt(from + kLastNumbers[i]) && OldSongAt(from + kLastNumbers[i])->name == std::string(kLast[i]));
            for (int ending = 1; ending <= 8; ++ending)
                CHECK(OldSongAt(from + (ending < 8 ? 0x13 + ending : 0x1F))->name == "ENDING " + std::to_string(ending));
        }
        CHECK(!OldSongAt(140 + 0x03) && OldSongAt(140 + 0x25)->name == std::string("SHIN AKUMA") && OldSongAt(140 + 0x29)->name == std::string("BONUS GAME"));
        CHECK(OldSongAt(100 + 0x20)->name == std::string("SHORT TUNE 32"));  // in neither list of the disc
        // No two of one game have the same name: the menu shows them under their game's tab.
        for (const OldSong& one : OldSongs())
            for (const OldSong& other : OldSongs()) CHECK(&one == &other || one.game != other.game || std::string(one.name) != other.name);
    }

    // The decoder: the left channel is the high half. 0x70 is the biggest step up on the left and the smallest on the right.
    const auto two = DecodeDiscSong(Bytes{0x70, 0x70, 0x8F});
    CHECK(two.size() == 6 && two[0] == 127 * 15 / 8 && two[1] == 127 / 8);
    CHECK(two[2] == two[0] + (127 * 614 / 256) * 15 / 8 && two[3] == two[1] + 127 / 8);  // the left one's step has grown, the right one's hasn't
    CHECK(two[4] < two[2] && two[5] < two[3] - 100);  // 8: down by the smallest; F: down by the biggest
    const auto loud = DecodeDiscSong(Bytes(400, 0x7F));
    CHECK(loud[398 * 2] == 32767 && loud[399 * 2 + 1] == -32768);  // it stops at the ends and doesn't wrap round

    // Where a song repeats from
    const Bytes program = Program("m114.adp", 1000, 4999, 0xFF);
    CHECK(LoopOnDisc(program, "m114.adp", 5000) == DiscLoop{1000});
    CHECK(!LoopOnDisc(program, "m114.adp", 5001));   // another file than the list knows
    CHECK(!LoopOnDisc(program, "114.adp", 5000));    // the end of a longer name
    CHECK(!LoopOnDisc(program, "m115.adp", 5000) && !LoopOnDisc({}, "m114.adp", 5000));
    CHECK(!LoopOnDisc(Program("m104.adp", 0, 4999, 0), "m104.adp", 5000));       // heard once
    CHECK(!LoopOnDisc(Program("m104.adp", 6000, 4999, 0xFF), "m104.adp", 5000));  // nonsense

    // What the game gets (plain_song.h writes the files, and has its own test). Short and heard once: one file, at the game's speed.
    const Bytes tone = Tone(37296, 37296.0 / 440);
    CHECK(Louder(0) == 0 && Louder(1000) == 2000 && Louder(-12288) == -24576 && Louder(32767) > 31000 && Louder(-32768) < -31000);
    for (int sample = -32767; sample < 32767; ++sample) CHECK(Louder(int16_t(sample)) <= Louder(int16_t(sample + 1)));
    const PlainSong once = MakeOldSong(tone, {});
    CHECK(once.pieces.size() == 1 && once.first == 0 && once.last == 0 && PlainSamples(once.pieces[0]) == 44100u && once.pieces[0].size() == kPlainHead + 4 * 44100);
    CHECK(XmaSeconds(std::span(once.pieces[0]).first(kXmaHead)) == 1.0);  // the menu knows how long
    // The left channel stays left: here it alone has sound
    Bytes left_only = tone;
    for (size_t i = 0; i < left_only.size(); ++i) left_only[i] = uint8_t((left_only[i] & 0xF0) | (i & 1 ? 8 : 0));  // right: a step up, a step down
    const auto sides = MakeOldSong(left_only, {}).pieces[0];
    int left = 0, right = 0;
    for (size_t at = kPlainHead + 4000; at < kPlainHead + 8000; at += 4) left += std::abs(int16_t(sides[at] << 8 | sides[at + 1])), right += std::abs(int16_t(sides[at + 2] << 8 | sides[at + 3]));
    CHECK(left > 1000 * 1000 && right < left / 50);
    // One that repeats: pieces, with the start of the repeat on a cut
    Bytes minute(37296 * 50, 0x08);
    std::copy(tone.begin(), tone.end(), minute.begin());
    const PlainSong loops = MakeOldSong(minute, DiscLoop{37296 * 20});
    const auto samples = [](const PlainSong& song, uint32_t from, uint32_t to) {
        uint64_t all = 0;
        for (uint32_t piece = from; piece <= to; ++piece) all += *PlainSamples(song.pieces[piece]);
        return all;
    };
    CHECK(loops.pieces.size() >= 4 && loops.pieces.size() <= kMostPieces && loops.first >= 1 && loops.last == loops.pieces.size() - 1);
    CHECK(samples(loops, 0, loops.first - 1) == 20u * 44100 && samples(loops, loops.first, loops.last) == 30u * 44100);
    // A long one that's heard once: pieces that go round as a whole, never one big file
    const PlainSong long_once = MakeOldSong(minute, {});
    CHECK(long_once.pieces.size() >= 3 && long_once.first == 0 && long_once.last == long_once.pieces.size() - 1 && samples(long_once, 0, long_once.last) == 50u * 44100);
    const PlainSong twenty = MakeOldSong(std::span(minute).first(37296 * 20), {});  // as long as one file may be
    CHECK(twenty.pieces.size() == 1 && twenty.pieces[0].size() <= (3600u << 10));
    for (const PlainSong* song : {&loops, &long_once})
        for (const Bytes& piece : song->pieces) CHECK(piece.size() <= (3600u << 10));  // none bigger than the game's own biggest files
    // A repeat point that can't be: as if it had none
    CHECK(MakeOldSong(tone, DiscLoop{40000}).pieces.size() == 1);
    Song listed;
    listed.name = "OLD_NG_14", listed.kind = 1, listed.last = 11;
    CHECK(FilesOf(listed).size() == 12 && FilesOf(listed)[0] == "OLD_NG_14_00.xma" && FilesOf(listed)[10] == "OLD_NG_14_0A.xma");
    listed.kind = 0;
    CHECK(FilesOf(listed) == std::vector<std::string>{"OLD_NG_14.xma"});

    // A made-up disc with every song; two of them repeat, by the program's list
    const auto data = std::filesystem::temp_directory_path() / "sf3-old-music-test";
    std::filesystem::remove_all(data);
    CHECK(OldMusicHere(data).empty() && RemoveOldMusic(data));
    const auto folder = OldMusicFolder(data) / "Sound" / "BGM";
    Bytes list = Program("m21b.adp", 9324, uint32_t(tone.size() - 1), 0xFF);
    const Bytes more = Program("m114.adp", 0, uint32_t(tone.size() - 1), 0);
    list.insert(list.end(), more.begin(), more.end());
    size_t asked = 0, steps = 0;
    const DiscFile disc = [&](std::string_view path) {
        ++asked;
        return std::optional(path == "SFNG2/SF3_2ND.BIN" ? list : Bytes(tone.begin(), tone.begin() + (path == "SFNG2/M21B.ADP" || path == "SFNG/M114.ADP" ? 37296 : 4000)));
    };
    const auto clean = [&] {  // nothing of ours beside the songs' folder
        size_t others = 0;
        if (std::filesystem::exists(data / "music"))
            for (const auto& entry : std::filesystem::directory_iterator(data / "music")) others += entry.path().filename() != "old";
        return !others;
    };
    // No room: nothing is made, and it says how much is needed
    CHECK(AddOldMusic(disc, data, {}, ~uint64_t(0)).starts_with("Not enough room") && asked == 0 && OldMusicHere(data).empty() && clean() && !std::filesystem::exists(OldMusicFolder(data)));
    // A disc without songs, one with a song that can't be read, and stopping: nothing is there afterwards
    CHECK(!AddOldMusic([](std::string_view) { return std::optional<Bytes>(); }, data).empty() && OldMusicHere(data).empty() && clean());
    const DiscFile broken = [&](std::string_view path) { return path == "SFNG2/M21F.ADP" ? std::optional<Bytes>() : disc(path); };
    CHECK(AddOldMusic(broken, data).find("SFNG2/M21F.ADP") != std::string::npos && OldMusicHere(data).empty() && clean() && !std::filesystem::exists(OldMusicFolder(data)));
    const DiscFile no_list = [&](std::string_view path) { return path == "SFNG2/SF3_2ND.BIN" ? std::optional<Bytes>() : disc(path); };
    const DiscFile short_song = [&](std::string_view path) { return path == "SFNG/M106.ADP" ? std::optional(Bytes{1}) : disc(path); };
    CHECK(!AddOldMusic(no_list, data).empty() && !AddOldMusic(short_song, data).empty() && OldMusicHere(data).empty() && clean());
    CHECK(AddOldMusic(disc, data, [](size_t done, size_t) { return done < 30; }) == kOldMusicStopped && OldMusicHere(data).empty() && clean());
    asked = 0;
    bool in_turn = true;
    const std::string problem = AddOldMusic(disc, data, [&](size_t done, size_t all) { return in_turn &= done == steps++ && all == 40, true; });
    CHECK(problem.empty() && in_turn && asked == 41 && steps == 40 && clean());
    const auto made = OldMusicHere(data);
    CHECK(made.size() == 40);
    for (const Song& song : made) {
        CHECK((song.kind == 1) == (song.name == "OLD_2I_1B") && song.place == OldSongPlace(*OldSongAt(song.place)) && song.name == OldSongFile(*OldSongAt(song.place)));
        CHECK(song.volume <= 127 && song.id >= 1000);
    }
    const auto staff = *std::ranges::find(made, "OLD_2I_1B", &Song::name);
    CHECK(staff.first == 1 && staff.last >= 1 && std::filesystem::exists(folder / "OLD_2I_1B_00.xma") && std::filesystem::exists(folder / "OLD_2I_1B_01.xma") && !std::filesystem::exists(folder / "OLD_2I_1B.xma"));
    CHECK(std::filesystem::exists(folder / "OLD_NG_14.xma") && !std::filesystem::exists(folder / "OLD_NG_14_01.xma"));
    // The menu's lengths read them like any pack's (music_length.h)
    const auto lengths = LengthsOf({{6, made}}, {OldMusicFolder(data)});
    CHECK(lengths.size() == 2 && lengths.at("OLD_2I_1B") >= 1 && lengths.at("OLD_NG_14") == 1);  // the others are a tenth of a second here
    // Made again with a bad disc, or stopped: those from before stay, whole
    CHECK(!AddOldMusic(broken, data).empty() && OldMusicHere(data).size() == 40 && clean());
    CHECK(AddOldMusic(disc, data, [](size_t done, size_t) { return done < 3; }) == kOldMusicStopped && OldMusicHere(data).size() == 40 && clean());
    CHECK(AddOldMusic(disc, data).empty() && OldMusicHere(data).size() == 40 && clean());
    // Dropped: the files stay for the game that runs, and they aren't there for the next one. Made again, they are.
    CHECK(DropOldMusic(data) && OldMusicDropped(data) && OldMusicHere(data).empty() && std::filesystem::exists(folder / "OLD_NG_14.xma"));
    CHECK(AddOldMusic(disc, data).empty() && !OldMusicDropped(data) && OldMusicHere(data).size() == 40 && clean());
    // A song with a piece cut short or gone isn't offered; the others are
    std::filesystem::resize_file(folder / "OLD_NG_04.xma", 500);
    std::filesystem::remove(folder / "OLD_2I_1B_01.xma");
    const auto fewer = OldMusicHere(data);
    CHECK(fewer.size() == 38 && std::ranges::find(fewer, "OLD_NG_04", &Song::name) == fewer.end() && std::ranges::find(fewer, "OLD_2I_1B", &Song::name) == fewer.end());
    // A list that isn't ours: nothing
    Save(OldMusicFolder(data) / "songs.bin", Bytes{0, 0, 0, 1, 0, 0, 0, 3, 'a', 'b', 'c', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 100, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5});
    CHECK(OldMusicHere(data).empty());
    // And away with them
    CHECK(RemoveOldMusic(data) && !std::filesystem::exists(OldMusicFolder(data)) && clean() && OldMusicHere(data).empty());
    std::filesystem::remove_all(data);

    if (g_failed) return 1;
    std::printf("old_music_test: ok\n");
    return 0;
}
