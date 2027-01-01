#include "menu/game_sets.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <string>
#include <system_error>

#include "menu/xma_pieces.h"

namespace sf3tsoereborn::menu {
namespace {

namespace fs = std::filesystem;

// The two songs of each stage, in the order of the stages: how loud, and the pieces that repeat, counted without the empty ones.
// Where one repeats was measured: the same song is there as one long file too, which goes on past the end of the pieces. The loudness
// is measured as well, so that they're about as loud as the arranged ones.
struct Arcade {
    const char* name;
    uint32_t volume, first, last;
};
constexpr Arcade kArcadeSongs[] = {
    {"o01_A_NYC", 118, 1, 14}, {"o02_B_NYC", 119, 3, 10},
    {"o04_A_Ros", 105, 5, 10}, {"o05_B_Ros", 102, 2, 9},
    {"o07_A_Gem", 106, 2, 13}, {"o08_B_Gem", 111, 10, 21},
    {"o10_A_Chi", 101, 1, 12}, {"o11_B_Chi", 109, 3, 14},
    {"o13_A_Shi", 100, 2, 13}, {"o14_B_Shi", 105, 5, 16},
    {"o16_A_Kyo", 123, 2, 9}, {"o17_B_Kyo", 127, 2, 9},
    {"o19_A_Doj", 113, 1, 12}, {"o20_B_Doj", 120, 1, 12},
    {"o22_A_Yam", 93, 1, 12}, {"o23_B_Yam", 94, 2, 13},
    {"o25_A_Afr", 121, 8, 15}, {"o26_B_Afr", 127, 1, 12},
    {"o28_A_Bra", 127, 9, 16}, {"o29_B_Bra", 124, 6, 13},
    {"o31_A_Lon", 109, 7, 18}, {"o32_B_Lon", 117, 1, 8},
    {"o34_A_Hon", 117, 2, 15}, {"o35_B_Hon", 111, 2, 13},
    {"o37_A_Fra", 114, 1, 12}, {"o38_B_Fra", 121, 3, 14},
    {"o40_A_Q", 127, 1, 16}, {"o41_B_Q", 120, 5, 16},
    {"o43_A_Mex", 114, 0, 5}, {"o44_B_Mex", 121, 2, 7},
    {"o46_A_Gre", 95, 1, 8}, {"o47_B_Gre", 100, 2, 9},
};
// The arcade's song for the character select, `o53_P_Sel.xma`: 28.4 s in one file. Its music is a phrase of 9.615 s, three times less half a
// second, and the first 4.2 s of the first time are another beginning. Measured on the decoded sound: from 7.5 s on, what's 922996 samples
// (two phrases) later is the same to r = 0.99. A piece's length goes in steps of 128 samples, so the loop has 923008, 12 samples (0.25 ms)
// more; of the 160 frames where it could begin, this one has about the smallest jump at the crossing (0.003 of full scale in the value, and in
// the slope no more than the song has from one sample to the next there). Heard: 0 to 28.063 s, then from 8.832 s again.
constexpr OneFileLoop kSelectLoop{671876, 0xE0129A8A5D9A1F70ull, 423936, 923008};
constexpr uintmax_t kEmpty = 4096;  // a piece with nothing in it has 2140 bytes, the others 40000 and more
constexpr uint32_t kSelectId = 67, kMenuId = 68, kOnlineFirst = 70, kOnlineSelect = 52, kOnlineSelectToo = 65, kOnlineMenu = 64;

fs::path Piece(const fs::path& folder, const std::string& name, uint32_t piece)
{
    char number[12];
    std::snprintf(number, sizeof number, "_%02X.xma", piece);
    return folder / "Sound" / "BGM" / (name + number);
}

// All three songs of each stage, whose place only the first says, and those of the menus
std::vector<Song> Set(std::span<const Song> game, uint32_t first, uint32_t end, uint32_t select, uint32_t main_menu)
{
    std::vector<Song> songs;
    int place = -1, part = 0;
    for (const Song& song : game) {
        if (song.id >= first && song.id < end) {
            if (song.place >= 0 && song.place != place) place = song.place, part = 0;
            if (place < 0 || place >= 16 || part++ >= 3) continue;
            songs.push_back(song);
            songs.back().place = place;
        } else if (song.id == select || song.id == main_menu) {
            songs.push_back(song);
        }
    }
    return songs;
}

std::vector<uint8_t> Read(const fs::path& file, uintmax_t size)
{
    std::vector<uint8_t> bytes(size);
    std::ifstream in(file, std::ios::binary);
    if (!in || !in.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(size))) return {};
    if (in.peek() != std::ifstream::traits_type::eof()) return {};  // it grew since its size was asked
    return bytes;
}

// True when the file has these bytes afterwards. A half-written one never has a piece's name.
bool Keep(const fs::path& file, const std::vector<uint8_t>& bytes)
{
    std::error_code error;
    if (fs::file_size(file, error) == bytes.size() && !error && Read(file, bytes.size()) == bytes) return true;
    fs::path fresh = file;
    fresh += ".new";
    {
        std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
        if (!out || !out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size())) || !out.flush()) return false;
    }
    fs::rename(fresh, file, error);
    if (error) fs::remove(fresh, error);
    return fs::file_size(file, error) == bytes.size() && !error;
}

}  // namespace

Song WithLoop(const Song& whole, const OneFileLoop& loop, const std::string& name, const fs::path& game_files, const fs::path& data)
{
    std::error_code error;
    const fs::path file = game_files / "Sound" / "BGM" / (whole.name + ".xma");
    if (fs::file_size(file, error) != loop.size || error) return whole;
    const auto bytes = Read(file, loop.size);
    // Another file of the same size has its music elsewhere: then it stays one file, which begins again at its start.
    if (bytes.empty() || FileMark(bytes) != loop.mark) return whole;
    const auto pieces = LoopPieces(bytes, loop.from, loop.length);
    if (!pieces) return whole;
    fs::create_directories(ArcadeFolder(data) / "Sound" / "BGM", error);
    if (!Keep(Piece(ArcadeFolder(data), name, 0), pieces->start) || !Keep(Piece(ArcadeFolder(data), name, 1), pieces->round)) return whole;
    Song song = whole;
    song.name = name, song.kind = 1, song.first = song.last = 1;
    return song;
}

bool IsOnlineEditions(const Song& song) { return song.id >= kOnlineFirst || song.id == kOnlineSelect || song.id == kOnlineSelectToo || song.id == kOnlineMenu; }
std::vector<Song> ArrangedSongs(std::span<const Song> game) { return Set(game, 0, 48, kSelectId, kMenuId); }
std::vector<Song> OnlineEditionSongs(std::span<const Song> game) { return Set(game, kOnlineFirst, 115, kOnlineSelect, kOnlineMenu); }

fs::path ArcadeFolder(const fs::path& data) { return data / "music" / "arcade"; }

std::optional<std::vector<Song>> ArcadeSongs(const fs::path& game_files, const fs::path& data)
{
    std::vector<Song> songs;
    std::error_code error;
    uint32_t id = 1000;  // not looked at: the game's list keeps its own numbers
    for (size_t i = 0; i < std::size(kArcadeSongs); ++i) {
        const Arcade& arcade = kArcadeSongs[i];
        std::vector<fs::path> pieces;
        bool empty = false;
        for (uint32_t piece = 0; piece < 32; ++piece) {
            const fs::path file = Piece(game_files, arcade.name, piece);
            const uintmax_t size = fs::file_size(file, error);
            if (error) break;
            if (size <= kEmpty) empty = true;
            else pieces.push_back(file);
        }
        if (pieces.size() != arcade.last + 1) return {};
        std::string name = arcade.name;
        if (empty) {
            name[0] = 'a';  // of our own, so it never takes the place of a file of the game
            fs::create_directories(ArcadeFolder(data) / "Sound" / "BGM", error);
            for (uint32_t piece = 0; piece < pieces.size(); ++piece) {
                const fs::path copy = Piece(ArcadeFolder(data), name, piece);
                const uintmax_t size = fs::file_size(copy, error);
                if (!error && size == fs::file_size(pieces[piece], error)) continue;
                if (!fs::copy_file(pieces[piece], copy, fs::copy_options::overwrite_existing, error)) return {};
            }
        }
        const Song song{name, 1, int32_t(i / 2), arcade.volume, arcade.first, arcade.last, id++};
        songs.push_back(song);
        if (i % 2) songs.push_back(songs[songs.size() - 2]);  // the third part of a match has the first song again, as in the Online Edition's set
    }
    // The name of our pieces begins with an a, as above.
    if (fs::is_regular_file(game_files / "Sound" / "BGM" / "o53_P_Sel.xma", error))
        songs.push_back(WithLoop({"o53_P_Sel", 0, 16, 127, 0, 0, id++}, kSelectLoop, "a53_P_Sel", game_files, data));
    return songs;
}

}  // namespace sf3tsoereborn::menu
