// Two things that a player can change about a move in Move Edit (move_list.h) while a fight runs: the motion that it's done with, and
// whose version of it a fighter does. Ryu, Ken and Akuma each have their own Hadoken, Shoryuken and Tatsumaki Senpukyaku, with their own
// timing, path and hits, but in the same drawings. How the game does moves: docs/new-moves.md. The addresses are for the game without a
// title update. No ReXGlue code in here, so it can be tested without the game.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "moves/move_list.h"

namespace sf3tsoereborn::moves {

// What one player's fighter does differently, made from his Custom once and used every frame.
struct Plan {
    struct Change {
        int place = 0, slot = 0;  // of the move's own command, and where it's read. Those differ when the game has to look for it earlier or later
        int donor = 0;            // whose version, or 0: his own
        int ex = 0;               // Akuma's: whose with two buttons, or 0: as with one
        Input input{};            // what it's done with, or motion -1: as its own command says
        bool operator==(const Change&) const = default;
    };
    uint64_t off = 0;  // places of commands whose motion does nothing
    std::vector<Change> changes;
    struct Super {  // somebody else's, looked for before his own
        int place = 0;
        Input input{};
        bool operator==(const Super&) const = default;
    };
    std::vector<Super> supers;
    std::vector<Super> own_supers;  // his own with another input
    uint64_t turned = 0;  // places of moves that go by the buttons while they run, and are done with the other kind now. See TurnedButtons
    bool two_fireballs = false;  // Akuma's, in the air: as he has them as Shin Akuma
    bool operator==(const Plan&) const = default;
};
Plan PlanOf(int fighter, const Custom& custom);

// A move that somebody has none of at all, taken from another fighter as it is: his command, his line, his code. It's at a place among the
// fighter's commands that the game leaves free.
struct Taken {
    int fighter;
    uint32_t choice;  // plates.h
    int place;
    int donor, own;   // whose it is, and its place there
};
const Taken* TakenAt(int fighter, int place);
const Taken* TakenFor(int fighter, uint32_t choice);

// How a fighter looks in a taken move. His own drawings where he has one for it, which are the same as the other one's or close to it. For the
// others there's one that's made from the other one's, with his head and colours (colours/redrawn.h), by the other one's number; until it's there, a close one of his.
struct Look { int own; bool redrawn; };
Look LookOf(int fighter, int donor, int picture);  // counted from each one's first
// The other one's picture for what a fighter is drawn as now, or -1 when it's his own drawing.
int RedrawnNow(const uint8_t* base, uint32_t fighter);

// While the game reads a player's inputs, the commands that it reads are the ones that he chose. The game's lists are for a fighter, not for
// a player, so they're as they were right after it.
class OwnInputs {
public:
    OwnInputs(uint8_t* base, uint32_t fighter, const Plan& plan);
    ~OwnInputs();
    OwnInputs(const OwnInputs&) = delete;
    OwnInputs& operator=(const OwnInputs&) = delete;
    struct Start { int place; uint32_t command; };
    // The ones that the game is still reading as another command. It's told to begin them from the start; what's left is to make them ready.
    std::vector<Start> ToStart();

private:
    struct Put { uint32_t at, own; };
    uint8_t* base_;
    uint32_t player_, states_;
    std::vector<Put> put_;
    std::vector<Start> read_;
};

// With "All Super Arts" the game has a list of inputs of its own, in which his three have three different ones. His own keep those then.
bool HasAllSupers(const uint8_t* base, uint32_t fighter);
// Before the game looks whether one of his own Super Arts comes out: what each of them that has another input leads to, and its buttons.
void ArrangeSupers(uint8_t* base, uint32_t fighter, const Plan& plan);

// Before the game looks whether a special move comes out: what each motion leads to. The game keeps that for each player.
void Arrange(uint8_t* base, uint32_t fighter, const Plan& plan);
// After it: one came out, so its line has to be that of the move and not of the motion.
void Settle(uint8_t* base, uint32_t fighter, const Plan& plan);

// Some moves go on for as long as a button is held, or for longer when it's pressed fast: Sean's Tackle, the Denji Blast. Done with a kick they
// would still wait for a punch. So for each frame of such a move punches and kicks trade places in the fighter's inputs: held, just pressed,
// and what the game keeps count of for pressing fast. Everything that follows a move by another button, as after the Dive Flip, stays as it is.
class TurnedButtons {
public:
    TurnedButtons(uint8_t* base, uint32_t fighter, const Plan& plan);
    ~TurnedButtons();
    TurnedButtons(const TurnedButtons&) = delete;
    TurnedButtons& operator=(const TurnedButtons&) = delete;

private:
    void Trade();
    uint8_t* base_;
    uint32_t fighter_, input_ = 0;
};
// Right after such a move began: Sean's Tackle remembers which buttons it was done with.
void KeepButtons(uint8_t* base, uint32_t fighter, const Plan& plan);

// As Arrange, for one of the Super Arts that he has from somebody else. While it's there, the game finds it at a place where it takes one from,
// and that's the one that his gauge has.
class LentSuper {
public:
    LentSuper(uint8_t* base, uint32_t fighter, const Plan::Super& super);
    ~LentSuper();
    LentSuper(const LentSuper&) = delete;
    LentSuper& operator=(const LentSuper&) = delete;
    void CameOut();  // right after the game began it: it's the other one's, and nothing else that was asked for comes out after it

private:
    void Swap();
    uint8_t* base_;
    uint32_t fighter_, input_, gauge_;
    int place_, at_;
    uint8_t own_;
};

// Whose move a fighter is in the middle of, or 0 for one of his own. It's in what the game saves with its state, so it's right again when
// an online fight is wound back.
int DonorNow(const uint8_t* base, uint32_t fighter);

// Sean's new Super Art. It's the Shin Shoryuken up to its last hit, with the poses of his Dragon Smash. From there on it's one of his own
// attacks: he carries the other one up and smashes him down again. Each frame, right after his inputs are read. `go` makes the game go to a
// step, counted from 1, of one of his own animations.
void StepSmash(uint8_t* base, uint32_t fighter, const std::function<void(int animation, int step)>& go);

// Whose animation a fighter is in, or 0 for one of his own. Longer than DonorNow: also while the game holds both for a moment after a hit,
// and as he gets up from the landing, which it does outside of the move.
int AnimationOwner(const uint8_t* base, uint32_t fighter);

// Whose tables the game needs to go on in the animation that a fighter is in: the animation's owner, and the move's where that isn't one
// of the four's attacks. The two differ when a Super Art is cancelled into somebody else's right after its first hit (the game allows that
// with a stock left): the move is the new one at once, the animation the old one until the stop of the hit is over. With the new one's
// tables the old one's number led outside of them, and the game stopped.
int GoesOnAs(const uint8_t* base, uint32_t fighter);
// Who an attack belongs to: a fighter's, or something's that he threw. As it lands, the game asks for the attacker's number to look up how
// the other one flies and how much it hurts. 0: the attacker's own.
int AttackOwner(const uint8_t* base, uint32_t attacker);
// How somebody flies who is hit goes by the attacker's number, from a list that only has the paths of the two fighters who are there. This
// puts another one's in it. Without them the game reads from address 0 and stops.
void BringFlightPaths(uint8_t* base, int owner);

// For as long as the game runs a frame of the other one's move: all that belongs to him (animations, paths, boxes, hits) in place of the
// fighter's own.
class Borrowed {
public:
    Borrowed(uint8_t* base, uint32_t fighter, int donor);
    ~Borrowed();
    Borrowed(const Borrowed&) = delete;
    Borrowed& operator=(const Borrowed&) = delete;
    static constexpr size_t kTables = 24;

private:
    uint8_t* base_;
    uint32_t fighter_;
    std::array<uint32_t, kTables> own_;
};
// Right after the game has read a step of the animation: the fighter's own drawing, and none of Ken's flames.
void OwnDrawing(uint8_t* base, uint32_t fighter, int donor);
// A fireball that Akuma throws in a jump, by its record, and the second one of two, as it starts: the other one was made in the same frame and has
// started already. It flies further.
bool IsAirFireball(int fighter, uint32_t record);
bool IsSecondFireball(const uint8_t* base, uint32_t object);
void FlyFurther(uint8_t* base, uint32_t object);
uint32_t OwnVoice(const uint8_t* base, uint32_t fighter, int donor, uint32_t sound);
// Ken's Shoryuken burns. Nobody else's version of it does.
bool DoesNotBurn(const uint8_t* base, uint32_t fighter);

int PictureOf(int fighter, int donor, int picture);  // counted from each one's first

}  // namespace sf3tsoereborn::moves
