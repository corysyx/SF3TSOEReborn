// "Custom Combo": both mediums spend a stored Super Art, and while the Super Arts Gauge runs empty that fighter's moves cancel into
// each other, like V-ism in Street Fighter Alpha 3. The cancelling is the game's own: every fighter carries a copy of the dip switches at +0x398
// that chains and cancels are decided by, so those switches go on for one fighter and off again after. The shadows that hit are the game's too.
//
// The frames left are kept at the end of the fighter's record, in bytes the game never touches. The fight's rollback saves the
// whole record (0x821F8128), so replayed frames agree. Works on the game's memory alone, so tests/host can run it.
#pragma once

#include <cstdint>

namespace sf3tsoereborn::rules {

inline constexpr uint32_t kFighters = 0x82F073C0, kFighterSize = 0x474;  // two of them

// For each value of the switch; 0 = off.
int ComboFrames(uint8_t value);

// A fighter's record starts at `fighter`; `frames` is how long a combo lasts in this fight.
bool InAir(const uint8_t* base, uint32_t fighter);
int ComboLeft(const uint8_t* base, uint32_t fighter);
void ResetCombo(uint8_t* base, uint32_t fighter);
// Before each frame of the fighter.
void StepCombo(uint8_t* base, uint32_t fighter, int frames);
// The game asks whether both mediums make an overhead now, or, in the air, what a jumping fighter does. kStarted: a combo starts, and the caller has the game stop the fight for it.
// kSwallowed: one just did, by the same press. Neither makes an overhead.
enum class Press { kNothing, kSwallowed, kStarted };
Press PressCombo(uint8_t* base, uint32_t fighter, int frames);

}  // namespace sf3tsoereborn::rules
