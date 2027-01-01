// Where the burst's colours are, and how they're changed.
//
// The burst is three tiles from Stage/Ake3rd.ppg, with three rows of 64 colours of their own in that file. 0x822E68D8 makes a texture of each row as
// a match is loaded (0x823714A0: 256 by 1), and keeps their numbers with the burst's pictures at 0x83376DE0. 0x822CF620 draws it, called only when
// layer 3 is drawn; the burst's object (0x8233F310) turns that layer on.
//
// The game's own thread only takes note, as it draws: the textures' numbers, and whether an object of the burst that's in use has the mark. The
// thread that draws writes the dots right after it has shown a picture, as menu/old_stage_moving_here.cpp does for the stage's rows and for the same
// reasons. So the first picture of a burst can still have the colours of the last one. That isn't seen: the object's first five frames put an opaque
// white over all of the screen (0x822E47F0 with the colours at 0x820F7F50, each for as long as 0x820F7E24 says), in front of the burst (depth 0x45,
// the burst's is 0x46).
//
// Writing the dots was chosen over giving the game other textures' numbers for the time of the draw. That would be right from the first picture on,
// but the game would have to make three more textures for each match and let go of them again, in its own memory and its own list. This way nothing
// of the game's is made or changed, and it's the way that the old stages go already.
//
// Each change is 3 textures of 256 dots, so with texture_dump_enabled a K.O. saves at most three small pictures more. No reason to leave it out.
#include "rules/combo_finish_look.h"

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

#include <atomic>
#include <mutex>

#include <rex/hook.h>
#include <rex/logging.h>

#include "menu/colour_rows.h"

namespace sf3tsoereborn::rules {
namespace {

using menu::WordAt;

// The burst: a pointer to its pictures, then one to its rows of colours. Of those: whether they're made, how many (2 bytes), and the list of their
// textures' numbers.
constexpr uint32_t kBurst = 0x83376DE0, kItsRows = 4, kMade = 0, kCount = 2, kNumbers = 4;
constexpr uint32_t kObjects = 0x8338B680, kObjectSize = 0x700, kObjectCount = 128, kType = 0x08, kBurstType = 0x85;

// What the game's own thread saw when it last drew the burst: the three numbers, 16 bits each, and above them these. Nothing once it's looked at.
constexpr uint64_t kDrawn = 1ull << 63, kOfCombo = 1ull << 62;
std::atomic<uint64_t> g_drawn = 0;
std::atomic<const uint8_t*> g_base = nullptr;
// Held while the textures are looked for and written. The game's thread takes it before it lets go of one, so that never happens in the middle.
std::mutex g_lock;
BurstLook g_look;          // with the lock held
bool g_told_wrong = false; // so is this: one line in the log, not one for each picture

uint32_t HalfAt(const uint8_t* base, uint32_t address)
{
    const auto* at = rex::memory::GuestPtr<const uint8_t*>(const_cast<uint8_t*>(base), address);
    return uint32_t(at[0] << 8 | at[1]);
}

bool MarkedBurst(const uint8_t* base)
{
    for (uint32_t i = 0; i < kObjectCount; ++i) {
        const uint8_t* object = rex::memory::GuestPtr<const uint8_t*>(const_cast<uint8_t*>(base), kObjects + kObjectSize * i);
        if (object[0] && HalfAt(base, kObjects + kObjectSize * i + kType) == kBurstType && object[kBurstOfCombo] == 1) return true;
    }
    return false;
}

void Wrong(const char* what)
{
    if (!g_told_wrong) REXLOG_ERROR("[combo] the K.O. burst stays orange: {}", what);
    g_told_wrong = true;
}

}  // namespace

void ShowComboFinishLook()
{
    if (!g_drawn.load(std::memory_order_relaxed)) return;  // nearly always
    const std::lock_guard hold(g_lock);
    const uint64_t drawn = g_drawn.exchange(0);
    const uint8_t* base = g_base;
    if (!drawn || !base) return;
    std::array<menu::Row, kBurstRows> rows;
    for (int i = 0; i < kBurstRows; ++i) {
        const auto row = menu::RowOfColours(base, uint32_t(drawn >> (16 * i) & 0xFFFF));
        if (!row) return Wrong("its colours aren't textures as the game makes them");
        rows[size_t(i)] = *row;
    }
    BurstRows there;
    for (int i = 0; i < kBurstRows; ++i)
        for (int k = 0; k < kBurstColours; ++k) {
            const uint8_t* at = rows[size_t(i)].memory + 4 * k;
            there[size_t(i)][size_t(k)] = uint32_t(at[0]) << 24 | uint32_t(at[1]) << 16 | uint32_t(at[2]) << 8 | at[3];
        }
    const BurstRows* wanted = g_look.Drawn(there, drawn & kOfCombo);
    if (!wanted) return;
    for (int i = 0; i < kBurstRows; ++i) {
        menu::TellOfWrite(rows[size_t(i)].dots, 4 * kBurstColours);
        for (int k = 0; k < kBurstColours; ++k) {
            const uint32_t colour = (*wanted)[size_t(i)][size_t(k)];
            uint8_t* at = rows[size_t(i)].memory + 4 * k;
            at[0] = uint8_t(colour >> 24), at[1] = uint8_t(colour >> 16), at[2] = uint8_t(colour >> 8), at[3] = uint8_t(colour);
        }
    }
    g_told_wrong = false;
    REXLOG_INFO("[combo] the K.O. burst is {}", drawn & kOfCombo ? "purple, for a custom combo" : "orange again");
}

}  // namespace sf3tsoereborn::rules

// (): draws the K.O. burst. Only 0x822CE294 calls it.
REX_EXTERN(__imp__sub_822CF620);

REX_HOOK_RAW(sub_822CF620)
{
    using namespace sf3tsoereborn::rules;
    // The game is about to use these itself, so they're good to read now. Later they may be gone.
    const uint32_t rows = WordAt(base, kBurst + kItsRows), numbers = rows ? WordAt(base, rows + kNumbers) : 0;
    if (numbers && *rex::memory::GuestPtr<const uint8_t*>(base, rows + kMade) && HalfAt(base, rows + kCount) == uint32_t(kBurstRows)) {
        uint64_t drawn = kDrawn | (MarkedBurst(base) ? kOfCombo : 0);
        for (int i = 0; i < kBurstRows; ++i) drawn |= uint64_t(HalfAt(base, numbers + 2 * uint32_t(i))) << (16 * i);
        g_base = base;
        g_drawn = drawn;
    }
    __imp__sub_822CF620(ctx, base);
}

// (number): lets go of a row's texture. Whoever writes to one finishes first, and doesn't look for any again until the burst is drawn the next time.
REX_EXTERN(__imp__sub_82371618);

REX_HOOK_RAW(sub_82371618)
{
    {
        const std::lock_guard hold(sf3tsoereborn::rules::g_lock);
        sf3tsoereborn::rules::g_drawn = 0;
    }
    __imp__sub_82371618(ctx, base);
}

#else

namespace sf3tsoereborn::rules {
void ShowComboFinishLook() {}
}  // namespace sf3tsoereborn::rules

#endif
