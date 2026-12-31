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
constexpr size_t kTiles = size_t(kLayers) * kTilesOfLayer;

constexpr int kStillGoingOn = 4;   // for so many shown pictures without a step of the fight, which can be late
constexpr int kDark = 2;           // shown pictures until a new round's is in place. The game leaves the screen dark for five.
constexpr double kLongest = 0.1;   // seconds between two that count, so that a stop of the whole game isn't made up for

uint32_t Read(const uint8_t* base, uint32_t address)
{
    const auto* at = rex::memory::GuestPtr<const uint8_t*>(const_cast<uint8_t*>(base), address);
    return uint32_t(at[0]) << 24 | uint32_t(at[1]) << 16 | uint32_t(at[2]) << 8 | at[3];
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
    const uint32_t lines = Read(base, tile.texture + kHow), place = Read(base, tile.texture + kHow + 4), size = Read(base, tile.texture + kHow + 8);
    // A texture, 8 times 32 dots from line to line, in plain lines; a byte a dot, none swapped; 128 by 128
    if ((lines & 0xFFC00003) != (8u << 22 | 2) || (place & 0xFF) != 2 || size != (uint32_t(kTileSide - 1) << 13 | uint32_t(kTileSide - 1))) return {};
    tile.dots = place & ~(kPage - 1);
    auto* memory = REX_KERNEL_MEMORY();
    const uint32_t physical = memory->GetPhysicalAddress(tile.dots);
    if (physical == UINT32_MAX) return {};
    tile.memory = memory->TranslatePhysical(physical);
    return tile;
}

// Reads moving.bin and puts the pictures together, in a thread of its own that is never waited for. Whoever has it last lets it go.
class Maker {
public:
    enum State { kBusy, kReady, kBad, kNone };  // the last: there's no moving.bin

    static std::shared_ptr<Maker> Start(const std::filesystem::path& folder, const OldStageFiles& files)
    {
        auto maker = std::make_shared<Maker>();
        const auto name = folder.filename().u8string();
        maker->name_.assign(name.begin(), name.end());
        std::thread([maker, folder, files] { maker->Run(folder, files); }).detach();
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
    void Ask(uint32_t tick, int round)
    {
        {
            const std::lock_guard hold(lock_);
            tick_ = tick, round_ = round, state_ = kBusy, asked_ = true;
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
    const std::string& Words() const { return words_; }  // once it isn't busy: what's wrong, or what there is

private:
    void Run(const std::filesystem::path& folder, const OldStageFiles& files)
    {
        try {
            const auto start = Clock::now();
            std::error_code error;
            const auto path = folder / "moving.bin";
            std::string wrong;
            if (!std::filesystem::exists(path, error)) {
                const std::lock_guard hold(lock_);
                state_ = kNone;
                return;
            }
            if (const auto size = std::filesystem::file_size(path, error); error || size > kMostOfMoving) {
                wrong = "it's too big";
            } else {
                std::vector<uint8_t> bytes(size_t(size), 0);
                // Closed at once: on Windows the stage's folder can't be renamed while it's open, and making the stages again does that
                const bool read = bool(std::ifstream(path, std::ios::binary).read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size())));
                if (read) pictures_ = MovingPictures::Read(bytes, files.pictures, files.colours, wrong);
                else wrong = "it can't be read";
            }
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
            const uint32_t tick = tick_;
            const int round = round_;
            hold.unlock();
            std::string wrong;
            try {
                if (again) pictures_->Again();
                if (go) pictures_->Go(tick, round);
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

    std::string name_, words_;
    std::optional<MovingPictures> pictures_;
    std::mutex lock_;
    std::condition_variable wake_;
    State state_ = kBusy;
    bool asked_ = false, again_ = false, stop_ = false;
    uint32_t tick_ = 0;
    int round_ = 0;
};

struct Shown {
    std::mutex lock;  // for all of this but what's at the end
    std::shared_ptr<Maker> maker;
    const uint8_t* base = nullptr;
    std::array<std::optional<Tile>, kTiles> tiles;
    bool made = false, begun = false, asked = false;
    uint32_t tick = 0, asked_tick = 0;
    int round = 0, asked_round = 0, dark = 0, quiet = 0;
    double owed = 0;
    Clock::time_point last;
    uint32_t pictures = 0, squares = 0;  // for the log
    double longest = 0;

    std::atomic<bool> any = false;      // there may be something to do
    std::atomic<bool> stepped = false;  // the fight went on since the last picture
    std::atomic<int> round_now = 0;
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
    if (all.maker) all.maker->Stop();
    all.maker.reset();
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
        if (!touched[i]) continue;
        if (!all.tiles[i]) return false;
        const auto wanted = all.maker->Pictures().Tile(int(i / kTilesOfLayer), int(i % kTilesOfLayer));
        for (size_t y = 0; y < size_t(kTileSide); ++y)
            if (std::memcmp(all.tiles[i]->memory + y * kPitch, &wanted[y * kTileSide], kTileSide)) return false;
    }
    return true;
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
    auto* memory = REX_KERNEL_MEMORY();
    for (size_t i = 0; i < kTiles; ++i) {
        if (!lines[i]) continue;
        const uint32_t first = uint32_t(std::countr_zero(lines[i])), last = uint32_t(std::bit_width(lines[i]));
        memory->TriggerPhysicalMemoryCallbacks(rex::thread::global_critical_region::AcquireDirect(), all.tiles[i]->dots + first * kPage, (last - first) * kPage, true, true);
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

void LoadMoving(const std::filesystem::path& folder, const OldStageFiles& files)
{
    std::shared_ptr<Maker> maker;
    try {
        maker = Maker::Start(folder, files);
    } catch (const std::system_error& problem) {
        REXLOG_ERROR("[stages] nothing moves: {}", problem.what());
    }
    Shown& all = All();
    const std::lock_guard hold(all.lock);
    Still(all, "another match is loaded");
    NoMaker(all);
    all.maker = std::move(maker);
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
    all.maker->Again();
    all.base = base;
    all.tick = 0, all.owed = 0, all.last = Clock::now(), all.quiet = kStillGoingOn, all.dark = 0;
    all.pictures = all.squares = 0, all.longest = 0;
    all.round_now = all.round = *rex::memory::GuestPtr<const uint8_t*>(const_cast<uint8_t*>(base), kRound);
    all.made = true;
    all.any = true;
}

void PictureGoes(uint32_t number)
{
    Shown& all = All();
    if (!all.any) return;
    const std::lock_guard hold(all.lock);
    if (!number || std::ranges::any_of(all.tiles, [&](const auto& tile) { return tile && tile->number == number; })) Still(all, "the game lets go of its tiles");
}

void StageIsDrawn(const uint8_t* base)
{
    Shown& all = All();
    if (all.any && !(*rex::memory::GuestPtr<const uint8_t*>(const_cast<uint8_t*>(base), kPaused) & 0x80)) all.stepped = true;
}

void RoundBegins(const uint8_t* base) { All().round_now = *rex::memory::GuestPtr<const uint8_t*>(const_cast<uint8_t*>(base), kRound); }

void OnShownPicture()
{
    Shown& all = All();
    if (!all.any) return;
    const std::lock_guard hold(all.lock);
    if (!all.made || !all.maker) return;
    ++all.pictures;
    GoOn(all);
    // Online the game can take back a few frames and play them again, so a round may begin twice. That's while it's dark.
    if (const int now = all.round_now; now == all.round) {
        all.dark = 0;
    } else if (++all.dark > kDark) {
        all.round = now, all.dark = 0;
        REXLOG_INFO("[stages] {} is in round {}", all.maker->Name(), now + 1);
    }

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
        if (all.asked_tick == all.tick && all.asked_round == all.round) return;
    }
    all.asked = true, all.asked_tick = all.tick, all.asked_round = all.round;
    all.maker->Ask(all.tick, all.round);
}

}  // namespace sf3tsoereborn::menu

#else

namespace sf3tsoereborn::menu {
void OnShownPicture() {}
}  // namespace sf3tsoereborn::menu

#endif
