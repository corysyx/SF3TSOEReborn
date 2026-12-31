// A song goes on while online play takes frames back and plays them again. The game asks for its songs inside the fight's own step, so each time
// the frame with a round's start was played again, the song stopped and began anew. Here: what the music did in each of the last frames, and what's left to
// do once the frames have been played again. Standard library only; the game's side is in music_rewind_hook.cpp.
#pragma once

#include <array>
#include <cstdint>
#include <optional>

namespace sf3tsoereborn::menu {

struct MusicVoice {
    static constexpr int kNothing = -1, kUnknown = -2;  // unknown: it began before we looked, by something else than a number
    int song = kNothing;    // the number that the game asked for, never which song that is on this PC
    bool once = false;      // heard once, and not from its beginning again
    bool held = false;      // it's there, and waits
    uint32_t loud = 0, level = 0;  // the two that the game's own function for it gets
    int began = -1;         // in which frame
    bool operator==(const MusicVoice&) const = default;
};

class MusicRewind {
public:
    struct Left {  // to be done, in this order
        bool stop = false, start = false, louder = false, hold = false;
        MusicVoice voice;
        bool Any() const { return stop || start || louder || hold; }
    };

    void Forget(const MusicVoice& now);     // no frame before this one can come back
    void Play(int frame);                   // a frame for the first time: what's asked for is heard at once
    void PlayAgain(int frame);              // one that was taken back: nothing is heard until Settle
    void Start(int song, bool once);
    void Stop();
    void Hold(bool held);
    void Loudness(uint32_t loud, uint32_t level);
    Left Settle();                          // after the last of them

    bool Again() const { return first_.has_value(); }
    const MusicVoice& Wanted() const { return wanted_; }
    bool Differs() const;                   // what's wanted now isn't what's heard

private:
    static constexpr int kKept = 32;  // the game goes back 14 frames at most
    struct Before {
        int frame = -1;
        MusicVoice voice;
    };
    std::array<Before, kKept> before_;
    MusicVoice heard_, wanted_;
    std::optional<int> first_;  // the first frame that's played again
    int frame_ = -1;
};

// A playlist moves on once for each match, however often the frame in which it begins is played.
class OncePerMatch {
public:
    void Begins(std::optional<int> frame);  // online: its number
    void Forget() { last_.reset(); }        // another session, which counts its frames from the start again
    bool Ask();                             // the first time that this match asks for a song

private:
    bool new_ = false;
    std::optional<int> last_;
};

}  // namespace sf3tsoereborn::menu
