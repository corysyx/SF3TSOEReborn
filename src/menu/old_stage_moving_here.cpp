// Where the dots of a tile are, and why they can be written there.
//
// Each tile of the stage is a texture of its own, 128 by 128 with a byte a dot, in plain lines of 256 bytes (0x82370F40 makes it). Its number is in a table of the picture
// it's on, and by that number the game's list of textures has it. The dots are in the console's memory for good, until the game lets go of the texture.
//
// They're written by the thread that draws, right after it has shown a picture. All drawing of that one is done then, and none of the next has begun, so no
// picture ever has half of a change. It's also the thread that takes the dots to the graphics card, so it can't be doing that at the same time: a write during it would
// be missed for good, as the engine only looks at memory again that it has seen a write to. The engine is told of each write by hand, which spares the detour by a
// forbidden write, and with the exact place: by itself it would take everything around it, up to 256 KB, for changed too.
//
// The game's own thread says when the tiles come and go. Both only touch them under one lock.
//
// Another place between two rounds is everything that loading its files would have made, put in place of what's there while the screen is dark:
//   - by the game's own thread: the file with the pictures, in the same room. The game reads the rows of colours of each square from it every time that it draws.
//     And its list of all rows of colours, which is only read when somebody puts rows on the graphics card.
//   - by the thread that draws, like all else: the dots of all tiles, and the 64 rows of the graphics card. Each row is a texture of its own.
// Its files are read and unpacked as the match is loaded. When they aren't ready by then, or can't be used, the round is where the last one was.
//
// Nothing here is kept for a match online, and what's shown only follows what is: the number of the round and how far the fight has come. That can be taken back online
// for a few frames, so what depends on the end of a round waits until it has stayed the same for a few pictures.
#include "menu/old_stage_moving_here.h"

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <exception>
#include <fstream>
#include <iterator>
#include <mutex>
#include <optional>
#include <system_error>
#include <thread>
#include <utility>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>
#include <rex/thread/mutex.h>

#include "menu/old_stage_moving_file.h"

namespace sf3tsoereborn::menu {
namespace {

using Clock = std::chrono::steady_clock;

// Of the stage's pictures, the far one first: where what there is about it is, 8 bytes apart. In that: its table of tiles, and the number of the first one there.
constexpr uint32_t kPictures = 0x83376C00, kTable = 0x08, kFirst = 0x0C, kFirstTile = 0x84, kTilesApart = 0x40;
// The game's list of textures: 0xB8 bytes each. There, what it made; in that, the texture; and in that, how the graphics card is told about it.
constexpr uint32_t kTextures = 0x83310C00, kTexture = 0xB8, kMade = 0x90, kMostTextures = 0x300, kHow = 0x1C;
constexpr uint32_t kPitch = 256, kPage = 0x1000;  // 16 lines are just a page
constexpr uint32_t kPaused = 0x834363D0;          // the top bit
constexpr uint32_t kRound = 0x83436208;           // from 0 on
// How far the round has come: 2 while they fight, 3 for one frame when it's decided, 4 to a draw as time is over, 5 when both are down, 6 to the winner, then to the next round (1)
constexpr uint32_t kCourse = 0x83436004, kDecided = 3, kDraw = 4, kBothDown = 5;
constexpr uint32_t kWinner = 0x83435DB2, kFighters = 0x82F073C0, kFighter = 0x474, kX = 0x64;
constexpr uint32_t kFighterOf = 0x83430FBC, kIbuki = 7;       // a byte for each player
constexpr uint32_t kNearScroll = 0x834402A4, kHalfSeen = 192;  // where the left edge of what's seen is on the near picture
// The files that the game has in its memory: where, how long, which kind, and whether the place is taken
constexpr uint32_t kFiles = 0x83389B60, kFile = 12, kPlaces = 64;
constexpr uint8_t kPicturesKind = 0x12;
// Of a picture: how many pieces its file has, a list of where each is, and the file
constexpr uint32_t kPieces = 0x10, kStarts = 0x14, kInMemory = 0x18;
// All rows of colours, 64 of 2 bytes. The number after them says whether they'd have to be changed for the graphics card, which the game never does.
constexpr uint32_t kColours = 0x833771A0, kColoursEnd = 0x833871A0, kStageRow = 300, kRows = 64, kColoursOfRow = 64;
// Of the graphics card's rows: the list of their textures' numbers, and by number what the game made
constexpr uint32_t kRowTextures = 0x83376E98, kRowsMade = 0x83333460, kRowMade = 0x4C;
constexpr size_t kTiles = size_t(kLayers) * kTilesOfLayer;

constexpr int kStillGoingOn = 4;   // for so many shown pictures without a step of the fight, which can be late
constexpr int kDark = 2;           // shown pictures until a new round's is in place. The game leaves the screen dark for five.
constexpr int kSure = 8;           // shown pictures that the end of a round has to stay the same
constexpr double kLongest = 0.1;   // seconds between two that count, so that a stop of the whole game isn't made up for

uint32_t Read(const uint8_t* base, uint32_t address)
{
    const auto* at = rex::memory::GuestPtr<const uint8_t*>(const_cast<uint8_t*>(base), address);
    return uint32_t(at[0]) << 24 | uint32_t(at[1]) << 16 | uint32_t(at[2]) << 8 | at[3];
}

void Put(uint8_t* at, uint32_t value)
{
    for (int i = 0; i < 4; ++i) at[i] = uint8_t(value >> (24 - 8 * i));
}
uint8_t* At(uint8_t* base, uint32_t address) { return rex::memory::GuestPtr<uint8_t*>(base, address); }

// How the graphics card is told about a texture. The dots' address has the format below it.
struct Told {
    uint32_t dots, format, lines, size;
};
Told HowTold(const uint8_t* base, uint32_t texture)
{
    const uint32_t place = Read(base, texture + kHow + 4);
    return {place & ~(kPage - 1), place & 0xFF, Read(base, texture + kHow), Read(base, texture + kHow + 8)};
}
uint8_t* WithoutGuard(uint32_t address)
{
    auto* memory = REX_KERNEL_MEMORY();
    const uint32_t physical = memory->GetPhysicalAddress(address);
    return physical == UINT32_MAX ? nullptr : memory->TranslatePhysical(physical);
}

struct Tile {
    uint32_t number = 0, made = 0, texture = 0, dots = 0;  // the last as the game writes to it
    uint8_t* memory = nullptr;                             // the same without the engine's guard
    bool operator==(const Tile&) const = default;
};

// Nothing unless it's a texture just as the game makes a stage's
std::optional<Tile> TileOf(const uint8_t* base, uint32_t number)
{
    if (!number || number >= kMostTextures) return {};
    Tile tile{.number = number, .made = Read(base, kTextures + kTexture * number + kMade)};
    if (!tile.made) return {};
    tile.texture = Read(base, tile.made);
    if (!tile.texture) return {};
    const Told how = HowTold(base, tile.texture);
    // A texture, 8 times 32 dots from line to line, in plain lines; a byte a dot, none swapped; 128 by 128
    if ((how.lines & 0xFFC00003) != (8u << 22 | 2) || how.format != 2 || how.size != (uint32_t(kTileSide - 1) << 13 | uint32_t(kTileSide - 1))) return {};
    tile.dots = how.dots;
    tile.memory = WithoutGuard(tile.dots);
    if (!tile.memory) return {};
    return tile;
}

// The stage's rows of colours on the graphics card: where the 64 dots of each are. Nothing unless all are as the game makes them.
struct Row {
    uint32_t dots = 0;
    uint8_t* memory = nullptr;
};
std::optional<std::array<Row, kRows>> RowsOfStage(const uint8_t* base)
{
    std::array<Row, kRows> rows;
    const uint32_t numbers = Read(base, kRowTextures);
    if (!numbers) return {};
    for (uint32_t i = 0; i < kRows; ++i) {
        const auto* number = rex::memory::GuestPtr<const uint8_t*>(const_cast<uint8_t*>(base), numbers + 2 * (kStageRow + i));
        const uint32_t made = Read(base, kRowsMade + kRowMade * uint32_t(number[0] << 8 | number[1])), texture = made ? Read(base, made) : 0;
        if (!texture) return {};
        const Told how = HowTold(base, texture);
        // 8 bits each of see-through, red, green, blue, the big end first; 256 by 1, and the game only fills the first 64
        if ((how.lines & 0xFFC00003) != (8u << 22 | 2) || how.format != 0x86 || how.size != 255) return {};
        rows[i] = {how.dots, WithoutGuard(how.dots)};
        if (!rows[i].memory) return {};
    }
    return rows;
}

// Reads a place's files and puts the pictures together, in a thread of its own that is never waited for. Whoever has it last lets it go.
class Maker {
public:
    enum State { kBusy, kReady, kBad, kNone };  // the last: there's no moving.bin

    // With `files`, it's the place that the game loads. `alone`: it's the only one of the match, so that there's nothing to do when nothing moves on it.
    static std::shared_ptr<Maker> Start(const std::filesystem::path& folder, const OldStageFiles* files, bool alone, int first_round)
    {
        auto maker = std::make_shared<Maker>();
        const auto name = folder.filename().u8string();
        maker->name_.assign(name.begin(), name.end());
        maker->alone_ = alone, maker->first_round_ = first_round, maker->loaded_ = files != nullptr;
        if (files) maker->files_ = *files;
        std::thread([maker, folder] { maker->Run(folder); }).detach();
        return maker;
    }
    void Stop()
    {
        {
            const std::lock_guard hold(lock_);
            stop_ = true;
        }
        wake_.notify_all();
    }
    State Now()
    {
        const std::lock_guard hold(lock_);
        return state_;
    }
    // Only while it's ready: until Ask() the pictures are the caller's
    const MovingPictures& Pictures() const { return *pictures_; }
    void Ask(const StageMoment& moment)
    {
        {
            const std::lock_guard hold(lock_);
            moment_ = moment, state_ = kBusy, asked_ = true;
        }
        wake_.notify_all();
    }
    // The tiles are made anew from the same files
    void Again()
    {
        {
            const std::lock_guard hold(lock_);
            if (state_ == kBad || state_ == kNone) return;
            state_ = kBusy, asked_ = false, again_ = true;
        }
        wake_.notify_all();
    }
    const std::string& Name() const { return name_; }
    const std::string& Words() const { return words_; }        // once it isn't busy: what's wrong, or what there is
    const OldStageFiles& Files() const { return files_; }      // of the place that the game loads at any time, of another once it isn't busy

private:
    void Run(const std::filesystem::path& folder)
    {
        try {
            const auto start = Clock::now();
            std::string wrong;
            if (!loaded_) {
                auto files = ReadOldStage(folder, wrong);
                if (const auto found = files ? LookThrough(files->pictures) : std::nullopt; found && found->tiles == kAllTiles) files_ = std::move(*files);
                else if (wrong.empty()) wrong = "an older one";
            }
            const bool there = wrong.empty();
            if (there) {
                std::error_code error;
                const auto path = folder / "moving.bin";
                if (std::filesystem::exists(path, error)) {
                    pictures_ = ReadMoving(path, wrong);
                } else if (alone_) {
                    const std::lock_guard hold(lock_);
                    state_ = kNone;
                    return;
                }
                // Then at least it's the right place
                if (!pictures_ && !alone_) {
                    if (!wrong.empty()) REXLOG_ERROR("[stages] nothing moves on {}: {}", name_, wrong);
                    pictures_ = MovingPictures::Read({}, files_.pictures, files_.colours, wrong);
                }
            }
            if (pictures_ && !loaded_) MakeReady();
            words_ = pictures_ ? std::to_string(pictures_->Things()) + " things that move, read in " + std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count()) + " ms" : wrong;
        } catch (const std::exception& problem) {
            pictures_.reset();
            words_ = problem.what();
        }
        std::unique_lock hold(lock_);
        while (pictures_) {
            if (!asked_ && !again_) state_ = kReady;
            wake_.wait(hold, [&] { return stop_ || asked_ || again_; });
            if (stop_) return;
            const bool again = std::exchange(again_, false), go = std::exchange(asked_, false);
            const StageMoment moment = moment_;
            hold.unlock();
            std::string wrong;
            try {
                if (again) pictures_->Again();
                if (again && !loaded_) MakeReady();
                if (go) pictures_->Go(moment);
            } catch (const std::exception& problem) {
                wrong = problem.what();
            }
            hold.lock();
            if (wrong.empty()) continue;
            words_ = wrong;
            break;
        }
        state_ = kBad;
    }
    std::optional<MovingPictures> ReadMoving(const std::filesystem::path& path, std::string& wrong) const
    {
        std::error_code error;
        const auto size = std::filesystem::file_size(path, error);
        if (error || !size || size > kMostOfMoving) {
            wrong = error || size ? "it's too big" : "it's empty";
            return {};
        }
        std::vector<uint8_t> bytes(size_t(size), 0);
        // Closed at once: on Windows the stage's folder can't be renamed while it's open, and making the stages again does that
        if (!std::ifstream(path, std::ios::binary).read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size()))) {
            wrong = "it can't be read";
            return {};
        }
        return MovingPictures::Read(bytes, files_.pictures, files_.colours, wrong);
    }
    // As it looks when its first round begins, so that it can be shown at once
    void MakeReady() { pictures_->Go(StageMoment{.round = first_round_}); }

    std::string name_, words_;
    OldStageFiles files_;
    bool alone_ = true, loaded_ = true;
    int first_round_ = 0;
    std::optional<MovingPictures> pictures_;
    std::mutex lock_;
    std::condition_variable wake_;
    State state_ = kBusy;
    bool asked_ = false, again_ = false, stop_ = false;
    StageMoment moment_;
};

// How a round was decided
struct alignas(8) End {
    int16_t loser = 0, camera = 0;  // places on the near picture, as in StageMoment
    bool decided = false, ibuki_lost = false;
};
static_assert(std::atomic<End>::is_always_lock_free);

struct Shown {
    std::mutex lock;  // for all of this but what's at the end
    std::vector<std::shared_ptr<Maker>> places;  // the first is the one that the game loads
    std::array<size_t, 3> by_round{};            // which of them it is in round 1, 2, and from 3 on
    std::atomic<size_t> drawn = 0;               // whose boxes the game draws. Only its own thread changes this, but for giving up.
    size_t place = 0;                            // whose dots the tiles have; that's soon the same
    bool new_colours = false;                    // the rows of `drawn` have to go to the graphics card
    std::shared_ptr<Maker> maker;                // of `place`
    const uint8_t* base = nullptr;
    std::array<std::optional<Tile>, kTiles> tiles;
    bool made = false, begun = false, asked = false;
    uint32_t tick = 0, asked_tick = 0;
    int round = 0, asked_round = 0, dark = 0, quiet = 0;
    uint32_t round_from = 0, decided_from = 0;  // the ticks when the round began, and when it was decided
    bool decided = false, asked_decided = false;
    int unsure = 0;
    End end;
    bool as_first = false;  // the place was picked by itself, and shows what belongs to the first round in all of them
    double owed = 0;
    Clock::time_point last;
    uint32_t pictures = 0, squares = 0;  // for the log
    double longest = 0;

    std::atomic<bool> any = false;      // there may be something to do
    std::atomic<bool> stepped = false;  // the fight went on since the last picture
    std::atomic<int> round_now = 0;
    std::atomic<uint32_t> begun_now = 0;  // goes up as a round begins, also when it has the same number, as in training after a K.O.
    uint32_t begun_before = 0;            // with the lock held
    std::atomic<End> end_now = End{};
    std::array<int, 3> where{};  // both fighters and the camera in the frame that decided the round. Only for the game's own thread.
    bool was_decided = false;    // so is this
};
// Never taken down: the thread that draws may still come by while the program ends
Shown& All()
{
    static Shown& all = *new Shown;
    return all;
}

// With the lock held
void Still(Shown& all, const char* why)
{
    if (all.made && all.begun) REXLOG_INFO("[stages] {} stands still again: {}. {} pictures long; {} squares written, at most {:.2f} ms for one picture", all.maker ? all.maker->Name() : "", why, all.pictures, all.squares, all.longest);
    all.made = all.begun = all.asked = false;
    all.any = false;
    all.tiles = {};
}
void NoMaker(Shown& all)
{
    for (const auto& maker : all.places) maker->Stop();
    all.places.clear();
    all.maker.reset();
    all.by_round = {};
    all.drawn = all.place = 0;
    all.new_colours = all.as_first = false;
}
void GiveUp(Shown& all, const std::string& why)
{
    REXLOG_ERROR("[stages] nothing moves on {}: {}", all.maker->Name(), why);
    Still(all, "it can't be shown");
    NoMaker(all);
}

// Whether the tiles have what they should, before the first change: then these are the right ones, and their dots are where we think
bool AsMade(const Shown& all)
{
    const auto touched = all.maker->Pictures().TilesTouched();
    for (size_t i = 0; i < kTiles; ++i) {
        // For another place all of them are needed. The near picture has none for its first two.
        if (!touched[i] && (all.places.size() < 2 || i == kTilesOfLayer || i == kTilesOfLayer + 1)) continue;
        if (!all.tiles[i]) return false;
        const auto wanted = all.maker->Pictures().Tile(int(i / kTilesOfLayer), int(i % kTilesOfLayer));
        for (size_t y = 0; y < size_t(kTileSide); ++y)
            if (std::memcmp(all.tiles[i]->memory + y * kPitch, &wanted[y * kTileSide], kTileSide)) return false;
    }
    return true;
}

void TellOfWrite(uint32_t address, uint32_t length)
{
    REX_KERNEL_MEMORY()->TriggerPhysicalMemoryCallbacks(rex::thread::global_critical_region::AcquireDirect(), address, length, true, true);
}

bool Write(Shown& all)
{
    const auto& pictures = all.maker->Pictures();
    const auto changed = pictures.Changed();
    if (changed.empty()) return true;
    const auto start = Clock::now();
    const auto tile_of = [](uint16_t square) { return size_t(square / kSquaresOfLayer * kTilesOfLayer + square % kSquaresOfLayer / 512 * 8 + square % kSquaresAcross / 8); };
    const auto line_of = [](uint16_t square) { return uint32_t(square / kSquaresAcross % 8); };
    std::array<uint8_t, kTiles> lines{};  // of squares, a bit for each of the 8 in a tile
    for (const uint16_t square : changed) lines[tile_of(square)] |= uint8_t(1 << line_of(square));
    for (size_t i = 0; i < kTiles; ++i)
        if (lines[i] && (!all.tiles[i] || TileOf(all.base, all.tiles[i]->number) != all.tiles[i])) return false;
    for (size_t i = 0; i < kTiles; ++i) {
        if (!lines[i]) continue;
        const uint32_t first = uint32_t(std::countr_zero(lines[i])), last = uint32_t(std::bit_width(lines[i]));
        TellOfWrite(all.tiles[i]->dots + first * kPage, (last - first) * kPage);
    }
    for (const uint16_t square : changed) {
        const uint8_t* from = pictures.Square(square);
        uint8_t* to = all.tiles[tile_of(square)]->memory + line_of(square) * kPage + size_t(square % 8) * kSquareSide;
        for (int y = 0; y < kSquareSide; ++y, from += kLayerWide, to += kPitch) std::memcpy(to, from, kSquareSide);
    }
    all.squares += uint32_t(changed.size());
    all.longest = std::max(all.longest, std::chrono::duration<double, std::milli>(Clock::now() - start).count());
    return true;
}

// All dots of a place that's ready
bool WriteAll(Shown& all, const MovingPictures& pictures)
{
    for (const auto& tile : all.tiles)
        if (tile && TileOf(all.base, tile->number) != tile) return false;
    for (size_t i = 0; i < kTiles; ++i) {
        if (!all.tiles[i]) continue;
        TellOfWrite(all.tiles[i]->dots, kTileSide * kPitch);
        const uint8_t* from = pictures.Square(uint16_t(i / kTilesOfLayer * kSquaresOfLayer + i % kTilesOfLayer / 8 * 512 + i % 8 * 8));
        uint8_t* to = all.tiles[i]->memory;
        for (int y = 0; y < kTileSide; ++y, from += kLayerWide, to += kPitch) std::memcpy(to, from, kTileSide);
    }
    return true;
}

// The rows of colours for the graphics card, as the game makes them (0x8230B7C8)
void WriteColours(const uint8_t* base, const OldStageFiles& files)
{
    const auto rows = RowsOfStage(base);
    if (!rows) {
        REXLOG_ERROR("[stages] the colours' textures have gone");
        return;
    }
    for (uint32_t i = 0; i < kRows; ++i) {
        const Row& row = (*rows)[i];
        TellOfWrite(row.dots, 4 * kColoursOfRow);
        const uint8_t* from = &files.colours[2 * kColoursOfRow * i];
        for (uint32_t k = 0; k < kColoursOfRow; ++k, from += 2) {
            const uint32_t own = uint32_t(from[0] | from[1] << 8);
            Put(row.memory + 4 * k, (own & 0x8000 ? 0xFF000000 : 0) | (own >> 10 & 31) << 19 | (own >> 5 & 31) << 11 | (own & 31) << 3);
        }
    }
}

// What the game reads of a place while it draws, by its own thread: the file, and its list of colours
void PutFiles(uint8_t* base, std::span<uint8_t> room, const OldStageFiles& files)
{
    std::ranges::copy(files.pictures, room.begin());
    std::ranges::fill(room.subspan(files.pictures.size()), uint8_t(0));  // as when it's loaded
    uint8_t* to = At(base, kColours + 2 * kColoursOfRow * kStageRow);
    for (size_t i = 0; i < files.colours.size(); i += 2) to[i] = files.colours[i + 1], to[i + 1] = files.colours[i];
}

// Changes to another place. Nothing at all is touched unless all of it can be.
bool GoTo(Shown& all, uint8_t* base, size_t next, std::string& wrong)
{
    const auto no = [&](const char* why) { wrong = why; return false; };
    if (!all.made || !all.begun) return no("the stage isn't there yet");
    Maker& maker = *all.places[next];
    if (next != all.place) {
        const auto state = maker.Now();
        if (state != Maker::kReady) return no(state == Maker::kBusy ? "it isn't read yet" : maker.Words().c_str());
    }
    const OldStageFiles& files = maker.Files();
    const auto room = PicturesInMemory(base);
    const auto now = LookThrough(room), then = LookThrough(files.pictures);
    if (!now || !then || now->tiles != kAllTiles || then->tiles != kAllTiles || files.pictures.size() > room.size() || files.colours.size() != 2 * kRows * kColoursOfRow)
        return no("the files don't fit");
    // The size of a tile and how its dots are packed: what the game took over from the file when it made them
    for (size_t i = 0; i < now->starts.size(); ++i)
        if (!std::ranges::equal(room.subspan(now->starts[i] + 8, 4), std::span(files.pictures).subspan(then->starts[i] + 8, 4))) return no("the tiles are of another kind");
    std::array<uint32_t, kLayers> lists{};
    for (uint32_t layer = 0; layer < uint32_t(kLayers); ++layer) {
        const uint32_t about = Read(base, kPictures + 8 * layer);
        if (!about || At(base, Read(base, about + kInMemory)) != room.data() || Read(base, about + kPieces) >> 16 != now->starts.size()) return no("the game has another file");
        lists[layer] = Read(base, about + kStarts);
        if (!lists[layer]) return no("the game has no list of the tiles");
    }
    if (Read(base, kColoursEnd) || !RowsOfStage(base)) return no("the colours aren't where they should be");

    PutFiles(base, room, files);
    for (const uint32_t list : lists)
        for (size_t i = 0; i < then->starts.size(); ++i) Put(At(base, list + 4 * uint32_t(i)), then->starts[i]);
    all.drawn = next;
    all.new_colours = true;
    return true;
}

StageMoment MomentOf(const Shown& all)
{
    StageMoment moment{.tick = all.tick, .round = all.as_first ? 0 : all.round, .in_round = all.tick - all.round_from};
    moment.loser = all.end.loser, moment.camera = all.end.camera, moment.ibuki_lost = all.end.ibuki_lost;
    if (all.decided) moment.decided = all.tick - all.decided_from;
    return moment;
}

void BeginRound(Shown& all, int round)
{
    all.round = round, all.dark = 0, all.begun_before = all.begun_now;
    all.round_from = all.tick;
    all.decided = false, all.unsure = 0;
    REXLOG_INFO("[stages] {} is in round {}", all.maker->Name(), round + 1);
}

// How far the round has come, by the game's own thread as it draws
void LookAtFight(Shown& all, uint8_t* base)
{
    const uint32_t course = *At(base, kCourse);
    const bool decided = course >= kDecided;
    if (decided && !all.was_decided) {
        const auto place = [&](uint32_t address) { const uint8_t* at = At(base, address); return int(int16_t(at[0] << 8 | at[1])); };
        all.where = {place(kFighters + kX), place(kFighters + kFighter + kX), place(kNearScroll) + int(kHalfSeen)};
    }
    all.was_decided = decided;
    if (!decided) {
        all.end_now = End{};
        return;
    }
    const bool nobody = course == kDraw || course == kBothDown;
    const uint32_t loser = (*At(base, kWinner) & 1) ^ 1;
    const auto on_picture = [](int x) { return int16_t(std::clamp(x, 0, kLayerWide - 1)); };
    all.end_now = End{on_picture(nobody ? (all.where[0] + all.where[1]) / 2 : all.where[loser]), on_picture(all.where[2]), true, !nobody && *At(base, kFighterOf + loser) == kIbuki};
}

// The end of the round, once it's sure
void LookAtEnd(Shown& all)
{
    const End now = all.end_now;
    if (now.decided == all.decided) {
        all.unsure = 0;
    } else if (++all.unsure >= kSure) {
        all.decided = now.decided, all.unsure = 0;
        all.decided_from = all.tick;
        all.end = now;
    }
}

// Real time, in whole ticks: one for each picture at 60 a second, even when they don't come quite evenly
void GoOn(Shown& all)
{
    const auto now = Clock::now();
    const double since = std::min(std::chrono::duration<double>(now - all.last).count(), kLongest);
    all.last = now;
    all.quiet = all.stepped.exchange(false) ? 0 : all.quiet + 1;
    if (all.quiet >= kStillGoingOn) return;
    all.owed += since * 60;
    const double ticks = std::max(0.0, std::floor(all.owed + 0.5));
    all.owed -= ticks;
    all.tick += uint32_t(ticks);
}

}  // namespace

void LoadMoving(const std::filesystem::path& folder, const OldStageFiles& files, const std::vector<std::filesystem::path>& by_round)
{
    std::vector<std::shared_ptr<Maker>> places;
    std::array<size_t, 3> which{};
    std::vector<std::filesystem::path> folders{folder};
    try {
        const bool usable = by_round.size() == which.size() && by_round[0] == folder;
        if (!usable && !by_round.empty()) REXLOG_ERROR("[stages] the list of places by round is wrong");
        for (size_t round = 1; usable && round < which.size(); ++round) {
            which[round] = size_t(std::ranges::find(folders, by_round[round]) - folders.begin());
            if (which[round] == folders.size()) folders.push_back(by_round[round]);
        }
        for (size_t i = 0; i < folders.size(); ++i)
            places.push_back(Maker::Start(folders[i], i ? nullptr : &files, folders.size() == 1, int(std::ranges::find(which, i) - which.begin())));
    } catch (const std::system_error& problem) {
        REXLOG_ERROR("[stages] nothing moves: {}", problem.what());
        for (const auto& maker : places) maker->Stop();
        places.clear();
    }
    Shown& all = All();
    const std::lock_guard hold(all.lock);
    Still(all, "another match is loaded");
    NoMaker(all);
    if (places.empty()) return;
    all.places = std::move(places);
    all.by_round = which;
    all.as_first = folders.size() == 1 && by_round.size() == which.size() && by_round[0] == folder;
    all.maker = all.places[0];
}

void NothingMoves()
{
    Shown& all = All();
    const std::lock_guard hold(all.lock);
    Still(all, "another stage is loaded");
    NoMaker(all);
}

void TilesAreMade(const uint8_t* base)
{
    Shown& all = All();
    const std::lock_guard hold(all.lock);
    Still(all, "its tiles are made anew");
    if (!all.maker) return;
    if (rex::cvar::GetFlagByName("texture_dump_enabled") == "true") {
        REXLOG_INFO("[stages] nothing moves on {}, as every new picture would be saved (texture_dump_enabled)", all.maker->Name());
        return NoMaker(all);
    }
    for (uint32_t i = 0; i < kTiles; ++i) {
        const uint32_t layer = i / kTilesOfLayer, about = Read(base, kPictures + 8 * layer), table = about ? Read(base, about + kTable) : 0;
        if (!table) continue;
        const uint32_t at = table + 4 * (kFirstTile + kTilesApart * layer + i % kTilesOfLayer - Read(base, about + kFirst));
        all.tiles[i] = TileOf(base, Read(base, at) >> 16);
    }
    for (const auto& maker : all.places) maker->Again();
    all.base = base;
    all.round_from = 0, all.decided = false, all.unsure = 0, all.end_now = End{};
    all.tick = 0, all.owed = 0, all.last = Clock::now(), all.quiet = kStillGoingOn, all.dark = 0;
    all.pictures = all.squares = 0, all.longest = 0;
    all.round_now = all.round = *rex::memory::GuestPtr<const uint8_t*>(const_cast<uint8_t*>(base), kRound);
    all.made = true;
    all.any = true;
}

void BeforeTiles(uint8_t* base)
{
    Shown& all = All();
    const std::lock_guard hold(all.lock);
    if (!all.drawn) return;
    all.drawn = all.place = 0;
    all.maker = all.places[0];
    all.new_colours = true;
    if (const auto room = PicturesInMemory(base); room.size() >= all.maker->Files().pictures.size()) PutFiles(base, room, all.maker->Files());
}

std::span<uint8_t> PicturesInMemory(uint8_t* base)
{
    for (uint32_t i = 1; i < kPlaces; ++i) {
        const uint8_t* file = At(base, kFiles + kFile * i);
        if (!file[11] || file[10] != kPicturesKind) continue;
        const uint32_t start = Read(base, kFiles + kFile * i);
        return start ? std::span(At(base, start), Read(base, kFiles + kFile * i + 4)) : std::span<uint8_t>();
    }
    return {};
}

void PictureGoes(uint32_t number)
{
    Shown& all = All();
    if (!all.any) return;
    const std::lock_guard hold(all.lock);
    if (!number || std::ranges::any_of(all.tiles, [&](const auto& tile) { return tile && tile->number == number; })) Still(all, "the game lets go of its tiles");
}

bool StageIsDrawn(uint8_t* base)
{
    Shown& all = All();
    if (!all.any) return false;
    if (!(*At(base, kPaused) & 0x80)) all.stepped = true;
    LookAtFight(all, base);
    // The first round, also of a match that's begun anew without another one's end
    if (*At(base, kRound)) return false;
    all.round_now = 0;
    if (!all.drawn) return false;
    const std::lock_guard hold(all.lock);
    std::string wrong;
    return GoTo(all, base, 0, wrong);
}

bool RoundBegins(uint8_t* base)
{
    Shown& all = All();
    const int round = *At(base, kRound);
    all.round_now = round;
    if (*At(base, kCourse) < kDecided) ++all.begun_now;  // not for the judgement after a draw, which comes by here too
    if (!all.any) return false;
    const std::lock_guard hold(all.lock);
    const size_t next = all.by_round[size_t(std::min(round, 2))];
    if (next >= all.places.size() || next == all.drawn) return false;
    std::string wrong;
    if (GoTo(all, base, next, wrong)) return true;
    REXLOG_ERROR("[stages] round {} can't be on {}: {}", round + 1, all.places[next]->Name(), wrong);
    return false;
}

void OnShownPicture()
{
    Shown& all = All();
    if (!all.any) return;
    const std::lock_guard hold(all.lock);
    if (!all.made || !all.maker) return;
    ++all.pictures;
    GoOn(all);
    if (all.new_colours) {
        WriteColours(all.base, all.places[all.drawn]->Files());
        all.new_colours = false;
    }
    if (all.drawn != all.place) {
        // It's dark already, and the game draws the other place from now on
        const auto start = Clock::now();
        const auto next = all.places[all.drawn];
        if (!WriteAll(all, next->Pictures())) return GiveUp(all, "the game's tiles have gone");
        REXLOG_INFO("[stages] from {} to {} ({}), in {:.2f} ms", all.maker->Name(), next->Name(), next->Words(), std::chrono::duration<double, std::milli>(Clock::now() - start).count());
        all.maker = next, all.place = all.drawn, all.asked = false;
        BeginRound(all, all.round_now);
    }
    // Online the game can take back a few frames and play them again, so a round may begin twice. That's while it's dark.
    if (const int now = all.round_now; now == all.round && all.begun_now == all.begun_before) {
        all.dark = 0;
    } else if (++all.dark > kDark) {
        BeginRound(all, now);
    }
    LookAtEnd(all);

    const auto state = all.maker->Now();
    if (state == Maker::kBusy) return;
    if (state == Maker::kNone) {
        REXLOG_INFO("[stages] {} stands still: it was made without moving.bin", all.maker->Name());
        Still(all, "");
        return NoMaker(all);
    }
    if (state == Maker::kBad) return GiveUp(all, all.maker->Words());
    if (!all.begun) {
        if (!AsMade(all)) return GiveUp(all, "the game's tiles aren't where or what they should be");
        REXLOG_INFO("[stages] {} moves: {}", all.maker->Name(), all.maker->Words());
        all.begun = true;
    } else {
        if (all.asked && !Write(all)) return GiveUp(all, "the game's tiles have gone");
        all.asked = false;
        if (all.asked_tick == all.tick && all.asked_round == all.round && all.asked_decided == all.decided) return;
    }
    all.asked = true, all.asked_tick = all.tick, all.asked_round = all.round, all.asked_decided = all.decided;
    all.maker->Ask(MomentOf(all));
}

}  // namespace sf3tsoereborn::menu

#else

namespace sf3tsoereborn::menu {
void OnShownPicture() {}
}  // namespace sf3tsoereborn::menu

#endif
