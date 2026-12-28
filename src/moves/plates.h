// Which version of a fighter is played: chosen on the plates of the Super Arts, after he is picked. What each plate says, how the choice
// is kept in the game's own two variables, and which pieces of the game's own lettering make up the names.
// Standard library only.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "moves/move_list.h"

namespace sf3tsoereborn::moves {

// The new moves, one bit each. By fighter: Ryu's and Ken's Hadoken in the air, Sean's Hadoken; Ryu's lightning, Ken's fire, Sean's
// Shoryuken; and Ryu's Super Arts: the Shinku Hadoken in the air, the Shinku Tatsumaki Senpukyaku.
enum Choice : uint32_t { kFirstMove = 1, kSecondMove = 2, kAirSuper = 4, kSpin = 8, kEveryMove = 15,
                         kRyusExMoves = 1, kKensExMoves = 2,  // Akuma's, who has none of his own
                         kDiveFlip = 16, kTornado = 32, kRyuubikyaku = 64, kDragonSmash = 128,  // somebody else's, see Taken in versions.h
                         kSpinKick = 32, kTwoFireballs = 16,
                         // Super Arts of the four, for the other three; the same bit for all of them. kShinSmash is new, and Sean's.
                         kShinShoryuken = 1 << 8, kDenjin = 1 << 9, kShoryuReppa = 1 << 10, kHadouBurst = 1 << 11, kShoryuCannon = 1 << 12,
                         kGoushoryu = 1 << 13, kShinSmash = 1 << 14, kShinkuu = 1 << 15, kShinryuKen = 1 << 16, kGouhadou = 1 << 17, kGourasen = 1 << 18 };

// The plates of a fighter: his original self, then each version of him that the player made (move_list.h).
struct Plate {
    int custom = 0;  // 0: the original; 1 to 5
    std::string name;
};
std::vector<Plate> PlatesOf(const std::array<Custom, kSlots>& customs);  // none when he has no versions: there's nothing to choose

// The choice while it's being made. The game keeps the row of the Super Art in two bytes for each player and uses three values of
// them, so the rest is in there too: that way it's saved, and online wound back, with everything else.
struct Choosing {
    int art = 0;    // the Super Art that's really picked
    int row = 0;    // of the game's three plates, the one in front
    int plate = 0;  // of ours
};
bool IsOurs(uint16_t kept);  // or the game's own, picking a Super Art
uint16_t Keep(const Choosing& now);
Choosing Kept(uint16_t kept);

// The same after it's made: with the last Super Art picked, one byte for each player.
bool HasChoice(uint8_t kept);
uint8_t KeepChoice(int art, int custom);
int ArtOf(uint8_t kept);
int ChoiceOf(uint8_t kept);  // Plate::custom

// What each player picked last. A rematch starts over without picking, and the game has cleared the byte above by then.
class LastPicks {
public:
    void Picked(int player, int fighter, int custom) { picks_[size_t(player & 1)] = {fighter, custom}; }
    void Forget(int player) { picks_[size_t(player & 1)] = {}; }
    int Of(int player, int fighter) const  // 0, the original, when that's not who he picked
    {
        const Pick& pick = picks_[size_t(player & 1)];
        return pick.fighter == fighter ? pick.custom : 0;
    }

private:
    struct Pick {
        int fighter = -1, custom = 0;
    };
    std::array<Pick, 2> picks_;
};

void Moved(Choosing& now, int row, int plates);        // the game went to this row; `plates`: how many there are
int PlateAt(const Choosing& now, int row, int plates);  // which one is on one of the game's three

// A piece of the game's lettering, and where it goes on a plate: from its middle, in dots of a 1280 x 720 screen, right and down.
struct Piece {
    int sheet, x, y, wide, high;  // sheet 0: hirez_loc/sa_names1f, 1: sa_names2f
    float left, top, size_wide, size_high;
};
std::vector<Piece> Words(std::string_view name);  // capitals, digits, spaces and -

}  // namespace sf3tsoereborn::moves
