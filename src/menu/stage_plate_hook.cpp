// The old stages on the game's STAGE SELECT page (stage_choice.h), of a Local Match and of a match online. Online the page is part of what both PCs
// play with the same buttons, and wind back and play again: the byte with the stage is among what the game saves for that (0x821F8128). So a step
// here goes by that byte and by what both said when they connected, never by what only this PC knows. The same goes for what RANDOM draws: online
// it's made of the number that both games drew, which is saved too.

#include "menu/stage_choice.h"

#include <algorithm>
#include <atomic>
#include <bit>
#include <memory>
#include <mutex>
#include <utility>

#include <rex/logging.h>

namespace {

using namespace sf3tsoereborn::menu;

std::mutex g_mutex;
std::shared_ptr<const std::vector<StageChoice>> g_choices = std::make_shared<std::vector<StageChoice>>(WithRedMoon({}));

std::shared_ptr<const std::vector<StageChoice>> Choices()
{
    const std::lock_guard lock(g_mutex);
    return g_choices;
}

std::optional<size_t> PlaceOf(const std::vector<StageChoice>& choices, int number)
{
    const auto found = std::ranges::find_if(choices, [&](const StageChoice& choice) { return NumberOf(choice.id) == number; });
    return found == choices.end() ? std::nullopt : std::optional(size_t(found - choices.begin()));
}

}  // namespace

void sf3tsoereborn::menu::SetStageChoices(std::vector<StageChoice> choices)
{
    choices = WithRedMoon(std::move(choices));
    for (const StageChoice& choice : choices) {
        if (!NumberOf(choice.id)) REXLOG_WARN("[stages] {} has no number in stage_choice.cpp, so it can't be picked", choice.id);
        for (const std::string& line : choice.plate)
            if (!CanWrite(line)) REXLOG_WARN("[stages] the page has no letters for all of \"{}\"", line);
    }
    const std::lock_guard lock(g_mutex);
    g_choices = std::make_shared<std::vector<StageChoice>>(std::move(choices));
}

uint64_t sf3tsoereborn::menu::StagesHere() { return StageBits(*Choices()); }

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

#include <array>
#include <cstring>
#include <random>

#include <rex/hook.h>

#include "online/play_online.h"
#include "rules/rules_hook.h"

REX_EXTERN(__imp__sub_822DF760);  // left or right on the page, one step of either player's
REX_EXTERN(__imp__sub_822DF960);  // the stage of the fight that's being made
REX_EXTERN(__imp__sub_823700D8);  // (object) one frame of a piece of lettering on the page

namespace {

constexpr uint32_t kStage = 0x8343650A, kButtons = 0x83435DB4, kMode = 0x83435412;
constexpr uint32_t kLeft = 4, kRight = 8;
constexpr uint8_t kVersus = 1, kOnline = 2;  // the others have no such page: training takes the home of a fighter

// Sharp pictures: how many this frame, whose each is, and each one's corners, part of the sheet and colour
constexpr uint32_t kSharp = 0x82EFC698, kSharpOwners = kSharp + 4, kSharpFirst = kSharp + 0x404, kSharpSize = 0x38, kMostSharp = 230;
constexpr uint32_t kFromLeft = 0x00, kFromTop = 0x04, kToRight = 0x0C, kToBottom = 0x10, kPartLeft = 0x18, kPartTop = 0x1C, kPartRight = 0x20, kPartBottom = 0x24;
constexpr uint32_t kKind = 4;            // of an object: 0 a player's handicap, 1 the stage
constexpr uint8_t kStageName = 1;
// RANDOM: online the game starts its generator from this number, which the host sent, and leaves its draw (up to 0x7FFFFFFF) there for the next
// one (0x8222D380). It's saved and wound back like the stage's byte. On one PC it draws from another generator, and this stays as it is.
constexpr uint32_t kDrawn = 0x83358A68;
constexpr uint32_t kStep = 0x83435DA0;  // of the screen with this page: 3 from the moment the stage is decided until it's loaded (0x822DE4B0, 0x822DE608)
constexpr uint8_t kLoads = 3;

std::atomic<int> g_picked = -1;                    // the number of an old stage
std::atomic<int> g_drawn = -1;                     // what RANDOM came to, as the byte would have it, while the page still shows; -1: nothing
std::optional<uint8_t> g_last;                     // the stage of the last match on this PC alone, so RANDOM gives another. The game's thread
std::atomic<const uint8_t*> g_memory = nullptr;  // the game's

uint32_t Half(const uint8_t* base, uint32_t at) { return uint32_t(base[at]) << 8 | base[at + 1]; }
uint32_t Word(const uint8_t* base, uint32_t at) { return Half(base, at) << 16 | Half(base, at + 2); }
void PutWord(uint8_t* base, uint32_t at, uint32_t value)
{
    for (uint32_t i = 0; i < 4; ++i) base[at + i] = uint8_t(value >> (24 - 8 * i));
}
float Real(const uint8_t* base, uint32_t at)
{
    const uint32_t word = Word(base, at);
    float value;
    std::memcpy(&value, &word, 4);
    return value;
}
void PutReal(uint8_t* base, uint32_t at, float value)
{
    uint32_t word;
    std::memcpy(&word, &value, 4);
    PutWord(base, at, word);
}

// Those that the page has now. Online only what both have, and in player matches: ranked ones and tournaments are as the game has them.
uint64_t StagesThere(const uint8_t* base)
{
    if (base[kMode] == kVersus) return StagesHere();
    if (base[kMode] != kOnline || !sf3tsoereborn::rules::ExtrasOnline()) return 0;
    const auto both = sf3tsoereborn::online::SharedStages();
    return both ? both->ours & both->theirs : 0;
}

// A number for RANDOM on one PC
uint32_t OwnNumber()
{
    static std::mt19937 numbers{std::random_device{}()};
    return uint32_t(numbers());
}

}  // namespace

std::optional<std::string> sf3tsoereborn::menu::PickedOldStage()
{
    const uint8_t* const base = g_memory;
    const int number = g_picked;
    // Arcade, training, trials and replays don't pick, and may come after a match that did.
    if (!base || number < 0 || (base[kMode] != kVersus && base[kMode] != kOnline)) return std::nullopt;
    const auto choices = Choices();
    const auto place = PlaceOf(*choices, number);
    return place ? std::optional((*choices)[*place].id) : std::nullopt;
}

REX_HOOK_RAW(sub_822DF760)
{
    g_drawn = -1;  // picking again: RANDOM is RANDOM
    const uint32_t buttons = Half(base, kButtons);
    const uint64_t there = StagesThere(base);
    const uint8_t now = base[kStage];
    if ((buttons != kLeft && buttons != kRight) || (!there && !IsOldStage(now))) return __imp__sub_822DF760(ctx, base);
    const bool right = buttons == kRight;
    base[kStage] = StepBefore(now, right, there).before;
    __imp__sub_822DF760(ctx, base);
    base[kStage] = StepAfter(now, right, base[kStage], there);
}

// Runs once for a match, when both have picked, and what it gives is what the game loads next. A rematch doesn't come here: it's on the same stage.
// RANDOM is drawn here too, from the game's stages and the page's others as one list: see DrawStage. The byte stays RANDOM, as the game leaves it.
REX_HOOK_RAW(sub_822DF960)
{
    const uint32_t before = Word(base, kDrawn);
    __imp__sub_822DF960(ctx, base);
    const uint8_t mode = base[kMode], games = uint8_t(ctx.r3.u32);
    const bool page = mode == kVersus || mode == kOnline;
    uint8_t kept = base[kStage];
    const uint64_t there = page && kept == kRandomStage ? StagesThere(base) : 0;
    const bool random = there != 0 && games < kGamesStages;  // not without others on the page: ranked matches are as the game has them
    if (random && mode == kVersus) kept = DrawStage(OwnNumber(), there, g_last);
    // Online the game's own draw is the number: both have the same one, and it's the same again when this is wound back and played again. If the
    // game didn't draw online, it stays with what the game says. Which stage came last isn't looked at: nothing that's saved and the same
    // on both PCs knows it.
    else if (random && Word(base, kDrawn) != before) kept = DrawStage(Word(base, kDrawn), there);
    else if (random) REXLOG_WARN("[stages] RANDOM: the game made no number for both PCs, so it's the game's own stage {}", games);
    const bool drew = kept != base[kStage], old = page && IsOldStage(kept);
    if (old) ctx.r3.u64 = GamesStageFor(OldStageOf(kept));
    else if (drew) ctx.r3.u64 = kept;
    g_memory = base;
    g_picked = old ? OldStageOf(kept) : -1;
    g_drawn = drew ? kept : -1;
    if (mode == kVersus) g_last = old || drew ? kept : games;
    if (!old) {
        if (drew) REXLOG_INFO("[stages] RANDOM: the game's stage {}, of {} with ours", kept, std::popcount(there) + kGamesStages - 1);
        return;
    }
    const auto choices = Choices();
    const auto place = PlaceOf(*choices, OldStageOf(kept));
    if (place) REXLOG_INFO("[stages] {} was {}", (*choices)[*place].id, drew ? "drawn by RANDOM" : "picked");
    else REXLOG_WARN("[stages] old stage {} was picked, and isn't on this PC: the game's own stage takes its place", OldStageOf(kept));
}

// The name of the stage. The game draws all of it for each of the page's three lines, three times over itself, and so are ours, letter by letter from
// the same picture. It isn't changed, so a sharper one from scripts/hd_menus.py still takes its place.
// While the stage loads, RANDOM's place has the name of what was drawn.
REX_HOOK_RAW(sub_823700D8)
{
    const uint8_t byte = base[kStage];
    const int drawn = g_drawn;
    const uint8_t kept = byte == kRandomStage && drawn >= 0 && base[kStep] == kLoads ? uint8_t(drawn) : byte;
    if (base[ctx.r3.u32 + kKind] != kStageName || (!IsOldStage(kept) && kept == byte)) return __imp__sub_823700D8(ctx, base);
    const uint32_t before = Word(base, kSharp);
    base[kStage] = IsOldStage(kept) ? kPlaceOfOldStages : kept;
    __imp__sub_823700D8(ctx, base);
    base[kStage] = byte;
    if (!IsOldStage(kept)) return;

    const auto choices = Choices();
    const auto place = PlaceOf(*choices, OldStageOf(kept));
    if (!place || Word(base, kSharp) != before + 1 || Word(base, kSharpOwners + 4 * before) != 0) return;  // nothing of it this frame, as when it flashes
    const auto pieces = PlatePieces((*choices)[*place].plate);
    if (pieces.empty()) return;
    if (before + pieces.size() > kMostSharp) return PutWord(base, kSharp, before);  // no room for all of it: rather one of the three less than Urien's

    std::array<uint8_t, kSharpSize> plate;
    std::copy_n(base + kSharpFirst + kSharpSize * before, plate.size(), plate.begin());
    const uint8_t* const own = plate.data();
    const float left = Real(own, kFromLeft), top = Real(own, kFromTop), part_left = Real(own, kPartLeft), part_top = Real(own, kPartTop);
    const float dot_wide = (Real(own, kPartRight) - part_left) / kPlateWide, dot_high = (Real(own, kPartBottom) - part_top) / kPlateHigh;
    // Where the game's piece is in the picture
    constexpr uint32_t kName = 0x82E6A9CC + 0x8C * kPlaceOfOldStages, kPlaceInPicture = 0x44;
    const float x = float(Word(base, kName + kPlaceInPicture)), y = float(Word(base, kName + kPlaceInPicture + 4));
    uint32_t at = before;
    for (const PlatePiece& piece : pieces) {
        const uint32_t drawn = kSharpFirst + kSharpSize * at;
        std::ranges::copy(plate, base + drawn);
        PutReal(base, drawn + kFromLeft, left + piece.left);
        PutReal(base, drawn + kFromTop, top + piece.top);
        PutReal(base, drawn + kToRight, left + piece.left + float(piece.wide) * piece.size);
        PutReal(base, drawn + kToBottom, top + piece.top + float(piece.high) * piece.size);
        PutReal(base, drawn + kPartLeft, part_left + (float(piece.x) - x) * dot_wide);
        PutReal(base, drawn + kPartTop, part_top + (float(piece.y) - y) * dot_high);
        PutReal(base, drawn + kPartRight, part_left + (float(piece.x + piece.wide) - x) * dot_wide);
        PutReal(base, drawn + kPartBottom, part_top + (float(piece.y + piece.high) - y) * dot_high);
        PutWord(base, kSharpOwners + 4 * at, 0);
        ++at;
    }
    PutWord(base, kSharp, at);
}

#else

std::optional<std::string> sf3tsoereborn::menu::PickedOldStage() { return std::nullopt; }

#endif
