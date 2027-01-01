// What an old stage needs from the game while it's in place of the jungle (stage 13). Pictures only: nothing here touches the fight, or anything
// that the game keeps for a match online.
//
// Its two files. The game reads them anew for every match, one after the other, when the stage has been picked; it gets ours instead of its own.
//
// The jungle has one more picture standing between its two (from Stage/bg07.bin), and in the colours of another stage that's a scrap of odd dots.
// The object stays, with its number and all that it does, since online both PCs keep the same list; only its drawing is left out.
//
// The far picture has five tiles more than the jungle's that it takes the place of. The game's table of which there are is in the part of
// its memory that can't be written to, so that is opened for as long as the stage loads.
//
// Some stages are another place from the second round on (old_stage_moving_here.cpp): then the pictures' file in the game's memory is that place's.
//
// The red moon (red_moon.h) is the game's stage 14 and needs only its colours changed, as they're copied (colours/colour_hook.cpp). Here is just when.
//
// What an old stage has in front of the fighters (a railing, a post, rain) is a third picture, on tiles of its own right after the near one's in the same file.
// The jungle has two, so the game is told of one more while it makes the tiles, and while it draws: which pictures there are, how deep each is and where
// each is on the screen are all kept for a match online, so they're the jungle's again as soon as the drawing is done. The third one goes wherever the
// near one is, and is there whenever that is.
//
// And the far picture has a speed of its own. The game's table of speeds is copied into the part of its memory that's kept for a match online, with the
// place of the far picture that comes of it, so both stay the jungle's. The picture is moved for as long as it's drawn and then put back.

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

#include <cstdint>
#include <cstring>
#include <string_view>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include "menu/old_stage_file.h"
#include "menu/old_stage_moving_here.h"
#include "menu/old_stages_here.h"
#include "menu/red_moon.h"
#include "menu/stage_choice.h"

namespace {

constexpr uint32_t kStage = 0x83388E63;     // a byte
constexpr uint32_t kFarTiles = 0x8210226C;  // of stage 13, a bit for each of the 32, the first on top; then the near picture's, then a third one's
constexpr uint32_t kOfTheJungle = 0xFFFFFF38, kAll = 0xFFFFFFFF, kNearOfTheJungle = 0x3FFFFFFF, kThirdTiles = kFarTiles + 8;
constexpr uint32_t kPicturesMade = 0x83388E71;  // a byte: of how many pictures the tiles are made. 2 for the jungle.
// While it draws: a bit for each picture that's shown (two bytes), and the depth of each (a byte)
constexpr uint32_t kShown = 0x8338B34A, kDepths = 0x8338B350;
constexpr uint32_t kNearBit = 2, kThirdBit = 4, kThird = 2;
constexpr uint8_t kPicturesOfTheJungle = 2;

// Everything that's loaded for a stage is asked for at once, as a group with the stage's number and 20
constexpr uint32_t kFirstGroup = 20, kGroupOfTheJungle = kFirstGroup + 13, kStages = 22;
constexpr std::string_view kPicturesName = "Stage/stage13.ppg", kColoursName = "Colors/bg130.bin";
// Of what reads a file in the background: done, where to, how long
constexpr uint32_t kDone = 0x1C, kWhere = 0x20, kLong = 0x24;

// Where the two pictures are on the screen, across and up, two bytes each; the far one first
constexpr uint32_t kScroll = 0x834402A0;
// Of the near picture: where it is and where it began. While the game moves the picture by itself it uses another place for it.
constexpr uint32_t kMovedByItself = 0x83388E79, kNear = 0x83388E60 + 0x90;
constexpr uint32_t kUp = 0x54, kAcross = 0x58, kOtherAcross = 0x90, kOtherUp = 0x94, kBeganAcross = 0x80, kBeganUp = 0x82;

// Of an object
constexpr uint32_t kGroup = 8, kNumber = 9;
constexpr uint8_t kScenery = 0, kStandingPicture = 5;
constexpr uint32_t kStoreInUse = 0x83389F00;  // which of the places for drawn pictures is in use, and within one where that begins
constexpr uint32_t kPicturesOfStage = 0x83376C00;  // those of the stage's pictures, 8 bytes each
constexpr uint32_t kStoreStart = 0x48;

// Only the game's own thread uses these.
std::optional<sf3tsoereborn::menu::OldStageFiles> g_files;  // for the stage that's being loaded
bool g_old = false;  // an old stage is on the screen
bool g_red = false;  // the stage that's being loaded, or was last, is the red moon
std::optional<sf3tsoereborn::menu::FarSpeed> g_far;  // and this is how fast its far picture moves, when that isn't the jungle's speed
uint8_t g_front = 0;  // and this is how deep its picture in front of the fighters is; 0: it has none

uint8_t* At(uint8_t* base, uint32_t address) { return rex::memory::GuestPtr<uint8_t*>(base, address); }
uint32_t Read(const uint8_t* at) { return uint32_t(at[0]) << 24 | uint32_t(at[1]) << 16 | uint32_t(at[2]) << 8 | at[3]; }
void Put(uint8_t* at, uint32_t value)
{
    for (int i = 0; i < 4; ++i) at[i] = uint8_t(value >> (24 - 8 * i));
}
int16_t Short(const uint8_t* at) { return int16_t(at[0] << 8 | at[1]); }
void PutShort(uint8_t* at, int value) { at[0] = uint8_t(value >> 8), at[1] = uint8_t(value); }

// Looked for in what the game has loaded and not in the file, so that the tiles and the speed are always those of the picture that's shown.
std::optional<sf3tsoereborn::menu::StagePictures> Loaded(uint8_t* base)
{
    const auto file = sf3tsoereborn::menu::PicturesInMemory(base);
    return file.empty() ? std::nullopt : sf3tsoereborn::menu::LookThrough(file);
}

// The third picture only if the game made its tiles: another place of the same match can't bring one along.
void TakeSpeed(const std::optional<sf3tsoereborn::menu::StagePictures>& loaded, bool first = false)
{
    g_far.reset();
    if (loaded && loaded->speed && *loaded->speed != sf3tsoereborn::menu::FarSpeed{}) g_far = loaded->speed;
    const uint8_t front = loaded && sf3tsoereborn::menu::IsWhole(*loaded) ? loaded->front : 0;
    g_front = first || g_front ? front : 0;
}

bool Write(uint8_t* base, uint32_t far_one, uint32_t third)
{
    constexpr uint32_t kSize = kThirdTiles + 4 - kFarTiles;
    auto* heap = REX_KERNEL_MEMORY()->LookupHeap(kFarTiles);
    if (!heap || !heap->Protect(kFarTiles, kSize, rex::memory::kMemoryProtectRead | rex::memory::kMemoryProtectWrite)) return false;
    Put(At(base, kFarTiles), far_one);
    Put(At(base, kThirdTiles), third);
    heap->Protect(kFarTiles, kSize, rex::memory::kMemoryProtectRead);
    return true;
}

}  // namespace

bool sf3tsoereborn::menu::RedMoonLoads() { return g_red; }

// (group): asks for all files of a stage. The game does so for every match, also when it's the stage of the last one. Both of ours are read
// here and at once, so they can't be of two stages, and a stage with half of its files is never shown.
REX_EXTERN(__imp__sub_8230DC30);

REX_HOOK_RAW(sub_8230DC30)
{
    g_files.reset();
    if (uint16_t(ctx.r3.u32) == kGroupOfTheJungle) {
        if (const auto stage = sf3tsoereborn::menu::OldStageOfMatch()) {
            std::string wrong;
            g_files = sf3tsoereborn::menu::ReadOldStage(stage->folder, wrong);
            const auto name = stage->folder.filename().u8string();
            const std::string shown(name.begin(), name.end());
            if (g_files) REXLOG_INFO("[stages] {} is loaded in place of stage 13", shown);
            else REXLOG_ERROR("[stages] {} can't be used, so it's the game's own stage 13: {}", shown, wrong);
            if (g_files) sf3tsoereborn::menu::LoadMoving(stage->folder, *g_files, stage->by_round);
        }
    }
    if (const uint32_t group = uint16_t(ctx.r3.u32); group >= kFirstGroup && group < kFirstGroup + kStages) {
        if (!g_files) sf3tsoereborn::menu::NothingMoves();
        // Anew for each stage, so Akuma's own is green again in the next match, and in arcade mode always
        g_red = group == kFirstGroup + sf3tsoereborn::menu::kAkumasStage && sf3tsoereborn::menu::PickedOldStage() == sf3tsoereborn::menu::kRedMoon;
    }
    __imp__sub_8230DC30(ctx, base);
}

// (what reads it, name, where to, how long): begins to read a file in the background. The caller then asks 0x82383750 until it's done.
REX_EXTERN(__imp__sub_82383420);

REX_HOOK_RAW(sub_82383420)
{
    const auto is = [&](std::string_view name) {
        const uint8_t* own = At(base, ctx.r4.u32);
        return ctx.r4.u32 && !std::memcmp(own, name.data(), name.size()) && !own[name.size()];
    };
    const auto* ours = !g_files ? nullptr : is(kPicturesName) ? &g_files->pictures : is(kColoursName) ? &g_files->colours : nullptr;
    const uint32_t where = ctx.r5.u32, length = ctx.r6.u32;
    if (!ours || !where || ours->size() > length) return __imp__sub_82383420(ctx, base);
    // The rest is emptied, as the game says that the file is as long as its own
    uint8_t* to = At(base, where);
    std::memcpy(to, ours->data(), ours->size());
    std::memset(to + ours->size(), 0, length - ours->size());
    uint8_t* reader = At(base, ctx.r3.u32);
    Put(reader + kWhere, where);
    Put(reader + kLong, length);
    Put(reader + kDone, 1);
}

// (): takes the stage's pictures out of the file that's loaded
REX_EXTERN(__imp__sub_822CD028);

REX_HOOK_RAW(sub_822CD028)
{
    g_old = false;
    g_far.reset();
    g_front = 0;
    sf3tsoereborn::menu::PictureGoes(0);
    sf3tsoereborn::menu::BeforeTiles(base);
    if (*At(base, kStage) == 13 && Read(At(base, kFarTiles)) == kOfTheJungle && Read(At(base, kThirdTiles)) == 0) {
        if (const auto loaded = Loaded(base); loaded && sf3tsoereborn::menu::IsWhole(*loaded)) {
            g_old = true;
            TakeSpeed(loaded, true);
        }
    }
    // The third picture has the tiles that the near one has. Without the jungle's two pictures there it's left out.
    uint8_t* const made = At(base, kPicturesMade);
    if (g_front && *made != kPicturesOfTheJungle) g_front = 0;
    const bool told = g_old && Write(base, kAll, g_front ? kNearOfTheJungle : 0);
    if (told) {
        const auto speed = g_far.value_or(sf3tsoereborn::menu::FarSpeed{});
        REXLOG_INFO("[stages] an old stage, with all its tiles; the far picture moves {} across and {} up{}", speed.x / 65536.0, speed.y / 65536.0,
                    g_front ? "; it has something in front of the fighters" : "");
        if (g_front) *made = kPicturesOfTheJungle + 1;
    } else if (g_old) {
        REXLOG_ERROR("[stages] couldn't tell the game about the old stage's tiles");
        g_front = 0;
    }
    __imp__sub_822CD028(ctx, base);
    if (told && g_front) *made = kPicturesOfTheJungle;
    if (told) Write(base, kOfTheJungle, 0);
    if (told) sf3tsoereborn::menu::TilesAreMade(base);
}

// (number): lets go of a texture. What moves is written over the stage's, so it has to stop before. (0x823049F0 would let go of all, but nothing in the
// game calls it.)
REX_EXTERN(__imp__sub_823712E8);

REX_HOOK_RAW(sub_823712E8)
{
    if (ctx.r3.u32) sf3tsoereborn::menu::PictureGoes(ctx.r3.u32);
    __imp__sub_823712E8(ctx, base);
}

// (): puts the pictures back to where a round begins, once the screen is dark after the last one (0x82335C08)
REX_EXTERN(__imp__sub_8232CFB0);

REX_HOOK_RAW(sub_8232CFB0)
{
    if (sf3tsoereborn::menu::RoundBegins(base)) TakeSpeed(Loaded(base));
    __imp__sub_8232CFB0(ctx, base);
}

// (): draws the stage's pictures and works out where all that stands on them goes. Nothing in it keeps where the far picture is, so it's
// moved by as much as its own speed differs from the jungle's, and put back. The picture in front of the fighters is there for just as long. The screens after a fight are drawn by it too, while the stage's number is still
// there: FarShift leaves those alone.
REX_EXTERN(__imp__sub_822D6090);

REX_HOOK_RAW(sub_822D6090)
{
    if (sf3tsoereborn::menu::StageIsDrawn(base)) TakeSpeed(Loaded(base));
    if ((!g_far && !g_front) || *At(base, kStage) != 13) return __imp__sub_822D6090(ctx, base);
    const uint8_t moved = *At(base, kMovedByItself);
    const uint8_t* near_one = At(base, kNear);
    const sf3tsoereborn::menu::FarStep now{Short(near_one + (moved & 0x0F ? kOtherAcross : kAcross)), Short(near_one + (moved & 0xF0 ? kOtherUp : kUp))};
    const auto shift = g_far ? sf3tsoereborn::menu::FarShift(*g_far, now, {Short(near_one + kBeganAcross), Short(near_one + kBeganUp)}) : sf3tsoereborn::menu::FarStep{};
    uint8_t* scroll = At(base, kScroll);
    uint8_t* shown = At(base, kShown);
    uint8_t* depth = At(base, kDepths + kThird);
    // Whatever hides the near picture (a super art's own background) hides what's in front of the fighters with it
    const bool front = g_front && shown[1] & kNearBit && !(shown[1] & kThirdBit);
    if (shift == sf3tsoereborn::menu::FarStep{} && !front) return __imp__sub_822D6090(ctx, base);
    const uint32_t kept = Read(scroll), kept_third = Read(scroll + 4 * kThird);
    const uint8_t kept_shown = shown[1], kept_depth = *depth;
    PutShort(scroll, Short(scroll) + shift.across);
    PutShort(scroll + 2, Short(scroll + 2) + shift.up);
    if (front) {
        Put(scroll + 4 * kThird, Read(scroll + 4));
        shown[1] |= kThirdBit;
        *depth = g_front;
    }
    __imp__sub_822D6090(ctx, base);
    Put(scroll, kept);
    if (front) {
        Put(scroll + 4 * kThird, kept_third);
        shown[1] = kept_shown;
        *depth = kept_depth;
        // Which picture was drawn last is kept for a match online too: without the third it's the near one
        if (uint8_t* const last = At(base, kStoreInUse); Read(last) == kPicturesOfStage + 8 * kThird) Put(last, kPicturesOfStage + 8);
    }
}

// (place for drawn pictures, object, 0): draws a piece of scenery. Its one caller, 0x822EF190, doesn't look at what it returns.
REX_EXTERN(__imp__sub_822FFC70);

REX_HOOK_RAW(sub_822FFC70)
{
    const uint8_t* object = At(base, ctx.r4.u32);
    if (!g_old || *At(base, kStage) != 13 || object[kGroup] != kScenery || object[kNumber] != kStandingPicture) return __imp__sub_822FFC70(ctx, base);
    // The first thing that it does, and the only one that the game keeps for a match online
    const uint32_t store = ctx.r3.u32 + kStoreStart;
    Put(At(base, kStoreInUse), store);
}

#endif
