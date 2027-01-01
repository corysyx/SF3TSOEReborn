// Online play takes frames back and plays them again (0x821FBE58, once for each). The game's music step (0x822AA4B0) is in those frames, so the song
// of a round stopped and began anew when its first frame came back. While frames are played again, the step's six calls to the sound player are only
// noted down; after the last one, what's left to do is done once. The step's own numbers are saved with the fight, and only it writes them. They can
// differ between two PCs with other songs, as they always could: nothing but the music's own code reads them.
// Without a match online every call goes straight through.

#include "menu/music_rewind_hook.h"

#ifdef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

bool sf3tsoereborn::menu::FirstSongOfMatch() { return true; }
bool sf3tsoereborn::menu::FramePlayedAgain() { return false; }

#else

#include <optional>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/xmemory.h>

#include "menu/music_rewind.h"

REX_EXTERN(__imp__sub_821FBE58);  // (0, the newest frame, -, the frame that this one leads to) plays a frame again
REX_EXTERN(__imp__sub_82334538);  // a match begins
REX_EXTERN(__imp__sub_82215BC8);  // makes the session of a match online
REX_EXTERN(__imp__sub_822AA4B0);  // the music's step, last in each frame
REX_EXTERN(__imp__sub_82487678);  // (player, sound*) stops a sound
REX_EXTERN(__imp__sub_821E0258);  // (sound*, number, by the player's set) starts a song that goes round
REX_EXTERN(__imp__sub_821E0A10);  // the same, one that's heard once
REX_EXTERN(__imp__sub_82487598);  // (player, sound) holds it
REX_EXTERN(__imp__sub_82487610);  // (player, sound) lets it play
REX_EXTERN(__imp__sub_821E0AE8);  // (sound, the song's volume, the player's) how loud
REX_EXTERN(__imp__sub_82487A68);  // (player, sound) does it play?

namespace {

using namespace sf3tsoereborn::menu;

constexpr uint32_t kSession = 0x833585D4;  // of a match online, or 0
constexpr uint32_t kFrame = 0x82EF9678;    // the frame that was saved last: the one that's about to be played
constexpr uint32_t kSound = 0x82E3C1A4;    // the fight's song, for the sound player; -1: none
constexpr uint32_t kPlayer = 0x83358A00;
constexpr uint32_t kGoesRound = 0x82EF8AC0, kGoesRoundWords = 4;  // what's started again at its end: sound*, piece, number, by the player's set
constexpr uint32_t kNone = 0xFFFFFFFF, kPretended = 0xFFFFFFFE;   // the game's own numbers for sounds have 16 bits

// Only the game's own thread sets these. The sound player calls some of the functions on its own thread too, and there they mean nothing.
thread_local std::optional<int> t_again;  // the frame that's played again
thread_local bool t_step = false;         // the music's step is running, and none of its calls yet
MusicRewind g_music;
OncePerMatch g_match;
bool g_online = false;

uint32_t Word(const uint8_t* base, uint32_t at)
{
    const uint8_t* const b = rex::memory::GuestPtr<uint8_t*>(const_cast<uint8_t*>(base), at);
    return uint32_t(b[0]) << 24 | uint32_t(b[1]) << 16 | uint32_t(b[2]) << 8 | b[3];
}
void PutWord(uint8_t* base, uint32_t at, uint32_t value)
{
    uint8_t* const b = rex::memory::GuestPtr<uint8_t*>(base, at);
    for (int i = 0; i < 4; ++i) b[i] = uint8_t(value >> (24 - 8 * i));
}

// The game's functions, on a copy of the registers and further down the stack
void Run(const PPCContext& ctx, uint8_t* base, PPCFunc* function, uint64_t a, uint64_t b, uint64_t c = 0)
{
    PPCContext call = ctx;
    call.r1.u64 = (ctx.r1.u32 - 0x200) & ~0xFu;
    call.r3.u64 = a, call.r4.u64 = b, call.r5.u64 = c;
    function(call, base);
}

MusicVoice HeardNow(const uint8_t* base)
{
    MusicVoice voice;
    if (Word(base, kSound) == kNone) return voice;
    const bool round = Word(base, kGoesRound) == kSound;
    voice.song = round ? int(Word(base, kGoesRound + 8)) : MusicVoice::kUnknown;
    voice.once = !round;
    return voice;
}

// One call of the step's. True: it's noted down, and that's all for now. The function's own calls to the others aren't the step's.
template <typename Note>
bool Noted(PPCContext& ctx, uint8_t* base, PPCFunc* original, Note note)
{
    if (!t_step) return false;
    note();
    if (t_again) return true;
    t_step = false;
    original(ctx, base);
    t_step = true;
    return true;
}

// After the last frame that was played again
void Settle(const PPCContext& ctx, uint8_t* base)
{
    const auto left = g_music.Settle();
    if (!left.Any()) return;
    const uint32_t player = Word(base, kPlayer);
    const MusicVoice& voice = left.voice;
    REXLOG_INFO("[music] frames were played again: {}{}, song {}",
                left.stop ? "stopped" : left.start ? "" : "goes on", left.start ? " begun" : "", voice.song);
    if (left.stop) {
        // As the step does before it stops one: its end mustn't start it again.
        if (Word(base, kGoesRound) == kSound) PutWord(base, kGoesRound, 0), PutWord(base, kGoesRound + 4, 0), PutWord(base, kGoesRound + 8, kNone);
        Run(ctx, base, &__imp__sub_82487678, player, kSound);
    }
    // A song begins as loud as was said last.
    const uint64_t level = uint64_t(int64_t(int32_t(voice.level)));
    if (left.louder) Run(ctx, base, &__imp__sub_821E0AE8, Word(base, kSound), voice.loud, level);
    if (left.start) Run(ctx, base, voice.once ? &__imp__sub_821E0A10 : &__imp__sub_821E0258, kSound, uint32_t(voice.song), 1);
    if (left.hold && Word(base, kSound) != kNone) Run(ctx, base, voice.held ? &__imp__sub_82487598 : &__imp__sub_82487610, player, Word(base, kSound));
}

}  // namespace

bool sf3tsoereborn::menu::FirstSongOfMatch() { return g_match.Ask(); }
bool sf3tsoereborn::menu::FramePlayedAgain() { return t_again.has_value(); }

REX_HOOK_RAW(sub_821FBE58)
{
    const PPCContext before = ctx;
    const int newest = ctx.r4.s32, next = ctx.r6.s32;
    if (!g_online) g_online = true, g_music.Forget(HeardNow(base));
    g_music.PlayAgain(next - 1);
    // Whether there's a song is asked for in more places than the step. All see what would be there now.
    const uint32_t sound = Word(base, kSound);
    uint32_t round[kGoesRoundWords];
    for (uint32_t i = 0; i < kGoesRoundWords; ++i) round[i] = Word(base, kGoesRound + 4 * i);
    PutWord(base, kSound, g_music.Wanted().song == MusicVoice::kNothing ? kNone : g_music.Differs() || sound == kNone ? kPretended : sound);
    t_again = next - 1;
    __imp__sub_821FBE58(ctx, base);
    t_again.reset();
    PutWord(base, kSound, sound);
    for (uint32_t i = 0; i < kGoesRoundWords; ++i) PutWord(base, kGoesRound + 4 * i, round[i]);
    if (next >= newest) Settle(before, base);
}

// Its frames count from the start again, and between two sessions songs come and go outside the step. What plays is looked up again.
REX_HOOK_RAW(sub_82215BC8)
{
    g_online = false;
    g_match.Forget();
    __imp__sub_82215BC8(ctx, base);
}

REX_HOOK_RAW(sub_82334538)
{
    g_match.Begins(t_again ? t_again : Word(base, kSession) ? std::optional(int(Word(base, kFrame))) : std::nullopt);
    __imp__sub_82334538(ctx, base);
}

REX_HOOK_RAW(sub_822AA4B0)
{
    if (!Word(base, kSession)) {
        g_online = false;
        __imp__sub_822AA4B0(ctx, base);
        return;
    }
    if (!t_again) {
        if (!g_online) g_online = true, g_music.Forget(HeardNow(base));
        g_music.Play(int(Word(base, kFrame)));
    }
    t_step = true;
    __imp__sub_822AA4B0(ctx, base);
    t_step = false;
}

REX_HOOK_RAW(sub_82487678)
{
    const uint32_t at = ctx.r4.u32;
    if (at == kSound && Noted(ctx, base, &__imp__sub_82487678, [] { g_music.Stop(); })) {
        if (t_again) PutWord(base, kSound, kNone);
        return;
    }
    __imp__sub_82487678(ctx, base);
}

REX_HOOK_RAW(sub_821E0258)
{
    const int song = ctx.r4.s32;
    if (Noted(ctx, base, &__imp__sub_821E0258, [&] { g_music.Start(song, false); })) {
        if (t_again) PutWord(base, kSound, kPretended);
        return;
    }
    __imp__sub_821E0258(ctx, base);
}

REX_HOOK_RAW(sub_821E0A10)
{
    const int song = ctx.r4.s32;
    if (Noted(ctx, base, &__imp__sub_821E0A10, [&] { g_music.Start(song, true); })) {
        if (t_again) PutWord(base, kSound, kPretended);
        return;
    }
    __imp__sub_821E0A10(ctx, base);
}

REX_HOOK_RAW(sub_82487598)
{
    if (!Noted(ctx, base, &__imp__sub_82487598, [] { g_music.Hold(true); })) __imp__sub_82487598(ctx, base);
}

REX_HOOK_RAW(sub_82487610)
{
    if (!Noted(ctx, base, &__imp__sub_82487610, [] { g_music.Hold(false); })) __imp__sub_82487610(ctx, base);
}

REX_HOOK_RAW(sub_821E0AE8)
{
    const uint32_t loud = ctx.r4.u32, level = ctx.r5.u32;
    if (!Noted(ctx, base, &__imp__sub_821E0AE8, [&] { g_music.Loudness(loud, level); })) __imp__sub_821E0AE8(ctx, base);
}

REX_HOOK_RAW(sub_82487A68)
{
    if (t_again && ctx.r4.u32 == kPretended) {
        ctx.r3.u64 = 1;
        return;
    }
    __imp__sub_82487A68(ctx, base);
}

#endif
