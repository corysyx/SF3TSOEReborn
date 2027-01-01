// Gill's Resurrection: knocked out with a full gauge he gets up again with all his health. That's for the computer's Gill, the boss at the
// end of the arcade game. A Gill that a person plays is knocked out like anybody: versus, online, arcade, and either fighter in training.
//
// Decided from the fighter's own record, which the rollback saves, and the mode, which a match never changes: both PCs agree.
#pragma once

#include <cstdint>

namespace sf3tsoereborn::rules {

// 0x822C16C0 (fighter) is the game's own test, asked as he goes down (0x8239BF28) and while he lies there (0x8239C188): Super Arts not
// switched off (+0x394), a gauge that's his alone (+8 is 3) and ready (+0x0A is 1). On yes, 0x82358C90 starts the move and spends the gauge.
// 0x822C1638 (fighter) is the same test once more, for the judge of the round (0x822C1378): its yes also takes the K.O. back, so that the round goes on.
inline constexpr uint32_t kModeAt = 0x83435412, kByPerson = 3;  // the mode; of a fighter: 1 when a person plays him, 0 for the computer
inline constexpr int kTrainingMode = 3, kParryMode = 4;          // the other modes: 0 arcade, 1 versus, 2 online, 5 replay

constexpr bool ComputerMayRevive(int mode, bool by_person) { return !by_person && mode != kTrainingMode && mode != kParryMode; }

// Whether this fighter may, when the game's own test says yes.
inline bool MayRevive(const uint8_t* base, uint32_t fighter) { return ComputerMayRevive(base[kModeAt], base[fighter + kByPerson] != 0); }

}  // namespace sf3tsoereborn::rules
