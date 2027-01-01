// "Custom Combo": both mediums spend a stored Super Art, and while the Super Arts Gauge runs empty that fighter's moves cancel into
// each other, like V-ism in Street Fighter Alpha 3. The cancelling is the game's own: every fighter carries a copy of the dip switches at +0x398
// that chains and cancels are decided by, so those switches go on for one fighter and off again after. The shadows that hit are the game's too.
// They only do again what the fighter's body does, so the fireballs that they throw as well are ours (ShadowThrows).
//
// It can be started out of a normal or special move that has hit or was blocked, so that all of it is one combo, and a Super Art can end it.
//
// What has to be remembered is kept at the end of the fighter's record, in bytes the game never touches. The fight's rollback saves the
// whole record (0x821F8128), so replayed frames agree. Works on the game's memory alone, so tests/host can run it.
#pragma once

#include <cstdint>

namespace sf3tsoereborn::rules {

inline constexpr uint32_t kFighters = 0x82F073C0, kFighterSize = 0x474;  // two of them
inline constexpr int kStartStop = 50;  // frames that the fight stops for as a combo starts, like a Super Art's

// For each value of the switch; 0 = off.
int ComboFrames(uint8_t value);

// A fighter's record starts at `fighter`; `frames` is how long a combo lasts in this fight.
bool InAir(const uint8_t* base, uint32_t fighter);
int ComboLeft(const uint8_t* base, uint32_t fighter);
void ResetCombo(uint8_t* base, uint32_t fighter);
// Before each frame of the fighter. Tells how a combo ended in this one. kNever: he was hit or thrown in the very frame that it began in, so
// it never did, and the stock is back. Hit later while the fight still stops for the start, it's over and so is the stop, for everybody.
enum class End { kNot, kTime, kHit, kOver, kNever };
End StepCombo(uint8_t* base, uint32_t fighter, int frames);
// Before that. True: a combo starts out of the attack that the fighter was in. He's about to stand now; the caller has the game do the first
// frame of it, and stops the fight if the combo is still there after it: a Super Art may have come out of that frame and ended it.
bool CancelCombo(uint8_t* base, uint32_t fighter, int frames);
// A Super Art's flash goes on for as long as its fighter attacks. True: this one was a combo's, whose start was taken back, so it's over.
bool FlashOver(const uint8_t* base, uint32_t flash);
// An attack got to whoever it was for: a fighter's own, or something that he threw.
void Touched(uint8_t* base, uint32_t attack);
// The game asks whether a fireball of this command is still out, as another one can't be thrown then. In a combo one that has hit and only
// fades away doesn't count.
bool StillOut(const uint8_t* base, uint32_t fighter, uint32_t command);

// The game made a fireball of this record (its number in the table at 0x820CCCF0) for `thrower`. In a combo his two shadows throw one too, as
// each of them gets to where he is now.
void Threw(uint8_t* base, uint32_t thrower, uint32_t record);
void ThrewAnother(uint8_t* base, uint32_t thrower);  // the second one of the same throw, as weak as the first
// After the game has noted where both fighters are in this frame (0x822C0E38), for each `shadow`, 0 or 1. The record to throw, plus one; 0: none.
uint32_t ShadowThrows(const uint8_t* base, uint32_t fighter, int shadow);
// Around the game's own function that makes a fireball, called for the fighter: it starts from where he is, so for as long he's at his
// shadow's place. The things that he has out are as before after it, so that he can throw his own next one just the same.
class ShadowThrow {
public:
    ShadowThrow(uint8_t* base, uint32_t fighter, int shadow);
    ~ShadowThrow();
    void Made();
    ShadowThrow(const ShadowThrow&) = delete;
    ShadowThrow& operator=(const ShadowThrow&) = delete;

private:
    uint8_t* base_;
    uint32_t fighter_, thrown_;
    uint8_t own_place_[8], own_side_, own_things_[16], own_thrown_[4];
};
// An object has taken in a hit of its animation. That of a shadow's fireball gets as weak as the other hits of shadows.
void WeakenHit(uint8_t* base, uint32_t object);
// A Super Art stops the other fighter for so many frames, and with him the things that he has out (0x822CC430). His shadows' fireballs too.
void StopShots(uint8_t* base, uint32_t fighter, uint32_t frames);
// Fireballs in the combo that runs or was the last one: his own, and those of his shadows.
struct Shots { int own, shadows; };
Shots ShotsOf(const uint8_t* base, uint32_t fighter);

// The game has just looked whether somebody is down (0x822C1378). True: it's a K.O. by a fighter whose combo runs, and not by a Super Art, which has a
// finish already. The same burst of light is for this one, in purple: MarkBurst right after the game has made its object, if it had one left.
bool FinishedByCombo(const uint8_t* base);
bool MarkBurst(uint8_t* base);

// The game asks whether both mediums make an overhead now, or, in the air, what a jumping fighter does. kStarted: a combo starts, and the caller has the game stop the fight for it.
// kSwallowed: one just did, by the same press. Neither makes an overhead.
enum class Press { kNothing, kSwallowed, kStarted };
Press PressCombo(uint8_t* base, uint32_t fighter, int frames);

// While the game asks whether a Super Art comes out now, the combo is over for as long, so that the gauge is what it was before it but for
// the stocks. When none came out it goes on as if nothing had been asked.
class SuperInCombo {
public:
    SuperInCombo(uint8_t* base, uint32_t fighter);
    ~SuperInCombo();
    // True: a combo ended by it.
    bool CameOut();
    SuperInCombo(const SuperInCombo&) = delete;
    SuperInCombo& operator=(const SuperInCombo&) = delete;

private:
    static constexpr uint32_t kGaugeSize = 0x2C;
    uint8_t* base_;
    uint32_t fighter_ = 0, gauge_ = 0, flash_ = 0;  // 0: nothing to put back
    uint8_t own_gauge_[kGaugeSize], own_flags_[4], own_left_[2], own_flash_[2], own_trail_[2], own_start_ = 0;
};

}  // namespace sf3tsoereborn::rules
