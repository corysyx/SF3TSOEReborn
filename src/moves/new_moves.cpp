#include "moves/new_moves.h"

#include <algorithm>
#include <initializer_list>
#include <iterator>

namespace sf3tsoereborn::moves {
namespace {

// Lists by fighter
constexpr uint32_t kCommands = 0x82E3E598;    // address of his 56 commands; straight after those, 56 for the other set of Super Arts
constexpr uint32_t kNoCommand = 0x821062E0;
constexpr uint32_t kSteps = 0x82DF4984;       // four addresses each: Super Arts, moves, air Super Arts, air moves
constexpr uint32_t kFighterData = 0x820F92B0; // 25 addresses each, which are copied to
constexpr uint32_t kLoadedData = 0x83372D20;  // here, by
constexpr uint32_t kLoadedPlace = 0x82104F7C; // this byte
constexpr uint32_t kDataSize = 100, kAttacks = 6 * 4, kLandings = 7 * 4, kPathsAt = 11 * 4;

constexpr int kFirstMove = 28, kFirstAirMove = 46;  // among the commands
constexpr int kUppercutPlace = 33, kSeansPlace = 34, kAirPlace = 47;  // the first that they have free: after the moves that ask for more, such
                                                                     // as the tackle. Sean's Shoryuken goes before his Hadoken, as Ken's.
constexpr int kHadoken = 29, kShoryuken = 28, kAkumasAir = 46;  // Ken's, Ken's and Akuma's
constexpr int kTackle = 28;                         // Sean's
constexpr uint32_t kOwnTackle = 0x82108154, kTackleSize = 52, kOurTackleSize = 60;
constexpr uint32_t kAirNumber = 25;                 // of the move, as Akuma's
constexpr uint32_t kCommandSize = 52, kLineSize = 6;  // a line: path, animation, and one that's for other moves

// Between the game's last variable and the end of its page. Always the same address, so both PCs in an online fight agree.
constexpr uint32_t kRoom = 0x8350EC40, kRoomEnd = 0x83510000;
// Only two of the three can be in a fight. Sean's is twice as big; Ryu's goes where the other one isn't.
constexpr uint32_t kRoomEach = 0x600, kSeansRoom = 2 * kRoomEach;
static_assert(kRoom + kSeansRoom + kRoomEach <= kRoomEnd);

uint16_t Half(const uint8_t* base, uint32_t at) { return uint16_t(base[at] << 8 | base[at + 1]); }
uint32_t Word(const uint8_t* base, uint32_t at) { return uint32_t(Half(base, at)) << 16 | Half(base, at + 2); }
void PutHalf(uint8_t* base, uint32_t at, uint32_t value) { base[at] = uint8_t(value >> 8), base[at + 1] = uint8_t(value); }
void PutWord(uint8_t* base, uint32_t at, uint32_t value) { PutHalf(base, at, value >> 16), PutHalf(base, at + 2, value); }

struct Fighter {
    int number;
    uint32_t pictures;    // number of his first picture
    uint32_t animations;  // how many attacks he has
    int place;            // of the new command
    int group, moves;     // in kSteps, and how many commands that list has now
    int first;            // command of that group
};
constexpr Fighter kFighters[] = {
    {kSean, 0x3D60, 78, kSeansPlace, 1, 5, kFirstMove},
    {kRyu, 0x0A20, 72, kAirPlace, 3, 1, kFirstAirMove},
    {kKen, 0x3940, 68, kAirPlace, 3, 1, kFirstAirMove},
};
constexpr uint32_t kKensPictures = 0x3940, kAkumasPictures = 0x4760;
constexpr uint32_t kKensShoryuken = 28, kKensLanding = 22;  // among the attacks, and the landings
constexpr uint32_t kKensHadoken = 24, kAkumasAirHadoken = 68, kAkumasLanding = 55;  // among the attacks: light, medium, heavy and, for Ken, EX

constexpr uint32_t kNewAnimations = 6;  // four strengths, and for the air two landings: standing, crouching
constexpr uint32_t kUppercuts = kNewAnimations;  // Sean has six more, the same way, after his Hadoken's four and two that are nothing
bool g_ryu_and_ken = false;                      // in the same fight
uint32_t RoomOf(const Fighter& fighter) { return fighter.number == kSean || (fighter.number == kRyu && g_ryu_and_ken) ? kRoom : kRoom + kSeansRoom; }
uint32_t SizeOf(const Fighter& fighter) { return fighter.number == kSean ? kSeansRoom : kRoomEach; }
uint32_t AllAnimations(const Fighter& fighter) { return fighter.animations + kNewAnimations + (fighter.number == kSean ? kNewAnimations : 0); }
uint32_t Attacks(const uint8_t* base, int fighter) { return Word(base, kFighterData + kDataSize * uint32_t(fighter) + kAttacks); }
uint32_t Attack(const uint8_t* base, int fighter, uint32_t number)
{
    const uint32_t list = Attacks(base, fighter);
    return list + (Word(base, list + 4 * number) & ~3u);
}
// The game's own list, also while ours is in its place.
uint32_t OwnLines(const Fighter& fighter)
{
    constexpr uint32_t kLines[] = {0x82DF424C, 0x82DF4804, 0x82DF487C};
    return kLines[&fighter - kFighters];
}

// Writes one thing after another into the room.
struct Writer {
    uint8_t* base;
    uint32_t at, end;
    bool fits = true;
    void Half(uint32_t value)
    {
        if (at + 2 > end) { fits = false; return; }
        PutHalf(base, at, value);
        at += 2;
    }
    void Copy(uint32_t from, uint32_t bytes)
    {
        for (uint32_t i = 0; i < bytes; i += 2) Half(moves::Half(base, from + i));
    }
};

constexpr uint32_t kStepBytes = 24, kShortStep = 16;  // of a standing attack, which moves the feet, and of any other
constexpr uint32_t kTime = 0, kSound = 1, kPicture = 3, kBody = 5, kEffect = 7, kFeet = 10;  // halves of a step
constexpr uint32_t kHeavyFireball = 0x0274, kExFireball = 0x0275;  // what a step lets go: records 116 and 117
constexpr uint32_t kLandingSteps = 3;
constexpr uint32_t kGoTo = 4, kAlso = 5;              // steps that are commands: go on in (list, animation, step), also start (...)
constexpr uint32_t kFirstPicture = 0x100;             // the least that kTime is for a picture

// Ken's, with Sean's pictures, voice and boxes. The drawings are the same ones, stroke for stroke.
void SeansStep(Writer& out, uint32_t from, uint32_t light, uint32_t flash)
{
    const uint8_t* base = out.base;
    const auto half = [&](uint32_t n) { return uint32_t(Half(base, from + 2 * n)); };
    const uint32_t kind = half(kTime);
    for (uint32_t n = 0; n < kStepBytes / 2; ++n) {
        uint32_t value = half(n);
        if (kind == kGoTo && n == 2) value = light;
        if (kind == kAlso && n == 2) value = flash;
        if (kind >= kFirstPicture) {
            if (n == kPicture) value += 0x3D60 - kKensPictures;
            if (n == kSound && value == 0x1890) value = 0x1F50;       // "Hadoken!", as in his Super Art
            if (n == kBody && half(4) == 9) value += 0x2000;          // his boxes for these are the same, one place further
            if (n == kFeet && value) {
                // How far his feet go. Ken's eight in his own list; the last two only come to the same together.
                constexpr uint8_t kKens = 0x2E, kSeans[] = {0xD0, 0x5E, 0xD4, 0xD6, 0xD8, 0x3C, 0x44, 0x42};
                value = kSeans[(value - kKens) / 2];
            }
        }
        out.Half(value);
    }
}

// Akuma's, with pictures that Ryu and Ken both have: those of their heavy punch in a jump. `ex`: the one that he hasn't.
void AirStep(Writer& out, uint32_t from, uint32_t pictures, uint32_t light, bool ex = false)
{
    const uint8_t* base = out.base;
    const uint32_t kind = Half(base, from);
    for (uint32_t n = 0; n < kShortStep / 2; ++n) {
        uint32_t value = Half(base, from + 2 * n);
        if (kind == kGoTo && n == 2) value = light;
        if (kind == kGoTo && n == 3) value += kLandingSteps - 1;  // see LandingSteps
        if (kind >= kFirstPicture) {
            if (ex && n == kEffect && value == kHeavyFireball) value = kExFireball;
            if (n == kPicture) {
                value -= kAkumasPictures;
                switch (value) {
                    case 768: value = 577; break;                               // arms wide
                    case 769: value = 578; break;                               // drawn back
                    case 770: value = kind >> 8 == 2 ? 578 : 583; break;        // still, just before; and after it
                    case 771: value = 581; break;                               // out
                    case 772: value = 582; break;
                    default: break;                                             // in a jump they have the same numbers
                }
                value += pictures;
            }
            if (n == kSound && value == 0x2CC0) value = pictures == kKensPictures ? 0x1890 : 0x20D0;
        }
        out.Half(value);
    }
}

// Akuma's start by running a script of his that only says how he lands. Others have another script at that place (Ken: the flash of a Super
// Art), so theirs says it here: touch down as in any jump, then these, on his feet or down on one knee.
void LandingSteps(Writer& out, uint32_t standing)
{
    constexpr uint32_t kSetTouch = 0x10, kSetStanding = 0x12, kSetCrouching = 0x14, kScripts = 8, kTouch = 2, kAttackList = 5;
    const uint32_t steps[kLandingSteps][4] = {{kSetTouch, kScripts, kTouch, 1}, {kSetStanding, kAttackList, standing, 1}, {kSetCrouching, kAttackList, standing + 1, 1}};
    for (const auto& step : steps)
        for (uint32_t n = 0; n < kShortStep / 2; ++n) out.Half(n < 4 ? step[n] : 0);
}

// Ken's, with Sean's pictures and voice and none of the fire. The boxes stay Ken's: see UppercutTables.
void UppercutStep(Writer& out, uint32_t from, uint32_t light)
{
    constexpr uint32_t kScriptList = 8, kFlash = 0x1E, kSeansFlash = 0x1F, kFlames = 2;
    const uint8_t* base = out.base;
    const uint32_t kind = Half(base, from);
    for (uint32_t n = 0; n < kShortStep / 2; ++n) {
        uint32_t value = Half(base, from + 2 * n);
        if (kind == kGoTo && n == 2) value += light - kKensShoryuken;
        if (kind == kGoTo && n == 3) value += kLandingSteps - 1;
        if (kind == kAlso && n == 2 && value == kFlash && Half(base, from + 2) == kScriptList) value = kSeansFlash;
        if (kind >= kFirstPicture) {
            if (n == kPicture) value += 0x3D60 - kKensPictures;
            if (n == kSound && value == 0x18A0) value = 0x1EE0;  // as he strikes in the Shoryu Cannon
            if (n == kFlames) value = 0;
        }
        out.Half(value);
    }
}

struct Made { uint32_t attacks, command, lines, tackle, uppercut; };
Made Places(const Fighter& f)
{
    const uint32_t attacks = RoomOf(f), command = attacks + 4 * AllAnimations(f), tackle = command + kCommandSize, uppercut = tackle + kOurTackleSize;
    return {attacks, command, f.number == kSean ? uppercut + kCommandSize : tackle, tackle, uppercut};
}

bool Known(const uint8_t* base)
{
    if (Word(base, kFighterData + kDataSize * kKen + kAttacks) != 0x82DD14D0 || Word(base, kFighterData + kDataSize * kSean + kAttacks) != 0x82DC37D0)
        return false;
    const uint32_t hadoken = Attack(base, kKen, kKensHadoken), air = Attack(base, kAkuma, kAkumasAirHadoken);
    if (Half(base, hadoken - 8) != 6 || Half(base, hadoken + 6) != 0x3BE0 || Half(base, air - 8) != 4 || Half(base, air + 16 + 6) != 0x49A1) return false;
    for (const Fighter& f : kFighters)
        for (const uint32_t set : {0u, 56u}) {
            const uint32_t now = Word(base, Word(base, kCommands + 4 * uint32_t(f.number)) + 4 * (set + uint32_t(f.place)));
            if (now != kNoCommand && (now < kRoom || now >= kRoomEnd)) return false;
        }
    const uint32_t tackle = Word(base, Word(base, kCommands + 4 * uint32_t(kSean)) + 4 * uint32_t(kTackle));
    if (tackle != kOwnTackle && (tackle < kRoom || tackle >= kRoomEnd)) return false;
    return true;
}

// Fills the fighter's room: his attacks' list, longer, the new animations, the command and the lines that lead from it to them.
bool Make(uint8_t* base, const Fighter& f)
{
    const bool sean = f.number == kSean;
    const Made at = Places(f);
    const uint32_t end = RoomOf(f) + SizeOf(f), own = Attacks(base, f.number);
    // His own animations stay where they are; the list says how far away each is.
    for (uint32_t i = 0; i < f.animations; ++i) PutWord(base, at.attacks + 4 * i, Word(base, own + 4 * i) + own - at.attacks);

    const uint32_t from = Word(base, Word(base, kCommands + 4 * uint32_t(sean ? kKen : kAkuma)) + 4 * uint32_t(sean ? kHadoken : kAkumasAir));
    Writer command{base, at.command, at.lines};
    command.Copy(from, kCommandSize);
    if (!sean) {
        // With an EX one, as in their own Hadoken's command. (0x400: two buttons for the fourth strength.)
        constexpr uint32_t kFourth = 6, kFlags = 7, kFourthButtons = 11, kHasEx = 0x400, kTwoPunches = 0x13;
        PutHalf(base, at.command + 2 * kFourth, kAirNumber);
        PutHalf(base, at.command + 2 * kFlags, Half(base, at.command + 2 * kFlags) | kHasEx);
        PutHalf(base, at.command + 2 * kFourthButtons, kTwoPunches);
    }
    if (sean) {
        // His tackle is back, down, forward, with or without the diagonals, so it would also take a Hadoken shortly after a step back.
        // Its half circle has to go through down-back now, as any that's rolled does.
        constexpr uint32_t kUpToBack = 2 * 16, kDownBack = 0x800A, kFrames = 14;
        command.Copy(kOwnTackle, kUpToBack);
        for (const uint32_t half : {1u, kFrames, 0u, kDownBack}) command.Half(half);
        command.Copy(kOwnTackle + kUpToBack, kTackleSize - kUpToBack);
        command.Copy(Word(base, Word(base, kCommands + 4 * uint32_t(kKen)) + 4 * uint32_t(kShoryuken)), kCommandSize);
    }

    const uint32_t lines_end = at.lines + kLineSize * 4 * uint32_t(f.place - f.first + 1);
    Writer lines{base, at.lines, lines_end};
    lines.Copy(OwnLines(f), kLineSize * 4 * uint32_t(f.moves));
    const uint32_t akumas = Word(base, kSteps + 16 * kAkuma + 12), uppercut = f.animations + kUppercuts;
    for (uint32_t strength = 0; sean && strength < 4; ++strength) {
        const uint32_t kens = Word(base, kSteps + 16 * kKen + 4) + kLineSize * strength;  // his first, with his paths
        lines.Half(Half(base, kens));
        lines.Half(uppercut + strength);
        lines.Half(Half(base, kens + 4));
    }
    for (uint32_t strength = 0; strength < 4; ++strength) {
        lines.Half(sean ? 0 : Half(base, akumas + kLineSize * strength));
        lines.Half(f.animations + strength);
        lines.Half(0);
    }

    Writer out{base, (lines_end + 3) & ~3u, end};
    for (uint32_t strength = 0; strength < 4; ++strength) {
        // Akuma has no EX one, and his fourth is his third.
        const uint32_t source = sean ? Attack(base, kKen, kKensHadoken + strength) : Attack(base, kAkuma, kAkumasAirHadoken + (strength < 3 ? strength : 2));
        const uint32_t size = sean ? kStepBytes : kShortStep;
        out.Copy(source - 8, 8);
        PutWord(base, at.attacks + 4 * (f.animations + strength), out.at - at.attacks);
        for (uint32_t step = source;; step += size) {
            if (!sean && step == source) {
                LandingSteps(out, f.animations + 4);
                if (strength == 3)  // the flash of their EX Hadoken
                    for (const uint32_t half : {kAlso, 8u, f.number == kRyu ? 0x2Du : 0x1Du, 1u, 0u, 0u, 0u, 0u}) out.Half(half);
                continue;
            }
            if (sean) SeansStep(out, step, f.animations, 0x1F);  // the flash of his EX tackle
            else AirStep(out, step, f.pictures, f.animations, strength == 3);
            const uint32_t kind = Half(base, step);
            if (!out.fits || kind == kGoTo || kind == 1 || kind >> 8 == 0xFA) break;
        }
    }
    for (uint32_t i = 0; !sean && i < 2; ++i) {
        const uint32_t list = Word(base, kFighterData + kDataSize * kAkuma + kLandings), source = list + (Word(base, list + 4 * (kAkumasLanding + i)) & ~3u);
        out.Copy(source - 8, 8);
        PutWord(base, at.attacks + 4 * (f.animations + 4 + i), out.at - at.attacks);
        for (uint32_t step = source;; step += kShortStep) {
            AirStep(out, step, f.pictures, 0);
            if (!out.fits || Half(base, step) >> 8 == 0xFA) break;
        }
    }
    for (uint32_t strength = 0; sean && strength < 4; ++strength) {
        const uint32_t source = Attack(base, kKen, kKensShoryuken + strength);
        out.Copy(source - 8, 8);
        PutWord(base, at.attacks + 4 * (uppercut + strength), out.at - at.attacks);
        LandingSteps(out, uppercut + 4);
        for (uint32_t step = source + kShortStep;; step += kShortStep) {
            UppercutStep(out, step, uppercut);
            const uint32_t kind = Half(base, step);
            if (!out.fits || kind == kGoTo || kind == 1) break;
        }
    }
    for (uint32_t i = 0; sean && i < 2; ++i) {
        const uint32_t list = Word(base, kFighterData + kDataSize * kKen + kLandings), source = list + (Word(base, list + 4 * (kKensLanding + i)) & ~3u);
        out.Copy(source - 8, 8);
        PutWord(base, at.attacks + 4 * (uppercut + 4 + i), out.at - at.attacks);
        for (uint32_t step = source;; step += kShortStep) {
            UppercutStep(out, step, uppercut);
            if (!out.fits || Half(base, step) >> 8 == 0xFA) break;
        }
    }
    // The two places that are nothing: his Hadoken again, so that every number leads somewhere.
    for (uint32_t i = 4; sean && i < kNewAnimations; ++i) PutWord(base, at.attacks + 4 * (f.animations + i), Word(base, at.attacks + 4 * f.animations));
    return command.fits && lines.fits && out.fits;
}

}  // namespace

bool SetNewMoves(uint8_t* base, std::span<const int> fighters, bool tackle)
{
    if (!Known(base)) return false;
    const auto there = [&](int number) { return std::ranges::find(fighters, number) != fighters.end(); };
    if (there(kSean) && there(kRyu) && there(kKen)) return false;
    g_ryu_and_ken = there(kRyu) && there(kKen);
    for (const Fighter& f : kFighters)
        if (there(f.number) && !Make(base, f)) return false;
    for (const Fighter& f : kFighters) {
        const bool on = there(f.number);
        const Made made = Places(f);
        const uint32_t commands = Word(base, kCommands + 4 * uint32_t(f.number));
        for (const uint32_t set : {0u, 56u}) {
            PutWord(base, commands + 4 * (set + uint32_t(f.place)), on ? made.command : kNoCommand);
            if (f.number != kSean) continue;
            PutWord(base, commands + 4 * (set + uint32_t(kUppercutPlace)), on ? made.uppercut : kNoCommand);
            PutWord(base, commands + 4 * (set + uint32_t(kTackle)), on && tackle ? made.tackle : kOwnTackle);
        }
        PutWord(base, kSteps + 16 * uint32_t(f.number) + 4 * uint32_t(f.group), on ? made.lines : OwnLines(f));
    }
    KeepAnimations(base, fighters);
    return true;
}

void KeepAnimations(uint8_t* base, std::span<const int> fighters)
{
    for (const Fighter& f : kFighters) {
        const bool on = std::ranges::find(fighters, f.number) != fighters.end();
        const uint32_t loaded = kLoadedData + kDataSize * base[kLoadedPlace + uint32_t(f.number)] + kAttacks;
        const uint32_t now = Word(base, loaded), own = Attacks(base, f.number), ours = Places(f).attacks;
        if (now == own || (now >= kRoom && now < kRoomEnd)) PutWord(base, loaded, on ? ours : own);
    }
}

const Fireball* FireballOf(int fighter, int record, bool effect)
{
    constexpr int kRyusEx = 35, kKensEx = 53, kAkumasFire = 46;  // hits
    static constexpr Fireball kFireballs[] = {
        {kRyu, 3, 3, kElectricity},                         // EX
        {kRyu, 4, 7, kElectricity},                         // Shinku Hadoken
        {kRyu, 44, 47, kElectricity},
        {kRyu, 117, 117, kElectricity, kRyusEx, 2},         // EX in the air
        {kKen, 40, 42, kFire},                              // only to look at
        {kKen, 114, 116, kFire},
        {kKen, 43, 43, kFire, kAkumasFire, 3},              // EX: Akuma's strongest fire Hadoken
        {kKen, 117, 117, kFire, kAkumasFire, 2},
    };
    static constexpr Fireball kPlainOnes[] = {{kRyu, 117, 117, kPlain, kRyusEx, 2}, {kKen, 117, 117, kPlain, kKensEx, 2}};
    if (!effect) {
        const auto plain = std::ranges::find_if(kPlainOnes, [&](const Fireball& each) { return each.fighter == fighter && record == each.first; });
        return plain == std::end(kPlainOnes) ? nullptr : plain;
    }
    const auto found = std::ranges::find_if(kFireballs, [&](const Fireball& each) { return each.fighter == fighter && record >= each.first && record <= each.last; });
    return found == std::end(kFireballs) ? nullptr : found;
}

int NewCommand(int fighter, int which)
{
    if (which == 1) return fighter == kSean ? kUppercutPlace : 0;
    for (const Fighter& f : kFighters)
        if (f.number == fighter) return f.place;
    return 0;
}

int ReplacedCommand(int fighter) { return fighter == kSean ? 29 : 0; }  // the Dragon Smash

bool InUppercut(const uint8_t* base, uint32_t fighter)
{
    constexpr uint32_t kNumber = 0x39C, kState = 0x26, kAttacking = 4, kLine = 0x3C8;
    if (Half(base, fighter + kNumber) != kSean || Half(base, fighter + kState) != kAttacking) return false;
    const uint32_t first = Places(kFighters[0]).lines + 4 * kLineSize * uint32_t(kUppercutPlace - kFirstMove), line = Word(base, fighter + kLine);
    return line >= first && line < first + 4 * kLineSize;
}

UppercutTables::UppercutTables(uint8_t* base, uint32_t fighter) : base_(base), fighter_(fighter)
{
    for (size_t i = 0; i < kTables.size(); ++i) {
        own_[i] = Word(base, fighter + kTables[i].at);
        PutWord(base, fighter + kTables[i].at, Word(base, kFighterData + kDataSize * kKen + 4 * kTables[i].number));
    }
}

UppercutTables::~UppercutTables()
{
    for (size_t i = 0; i < kTables.size(); ++i) PutWord(base_, fighter_ + kTables[i].at, own_[i]);
}

uint32_t CommandAt(const uint8_t* base, int fighter, int place) { return Word(base, Word(base, kCommands + 4 * uint32_t(fighter)) + 4 * uint32_t(place)); }

bool InAirHadoken(const uint8_t* base, uint32_t fighter)
{
    constexpr uint32_t kMove = 0x28;
    return Half(base, fighter + kMove) == kAirNumber;
}

uint32_t AkumasPaths(const uint8_t* base) { return Word(base, kFighterData + kDataSize * kAkuma + kPathsAt); }

}  // namespace sf3tsoereborn::moves
