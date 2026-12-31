#include "menu/music_rewind.h"

#include <cstdlib>
#include <utility>

namespace sf3tsoereborn::menu {

void MusicRewind::Forget(const MusicVoice& now)
{
    before_ = {};
    heard_ = wanted_ = now;
    first_.reset();
    frame_ = -1;
}

void MusicRewind::Play(int frame)
{
    if (frame < 0) return;
    frame_ = frame;
    before_[size_t(frame % kKept)] = {frame, heard_};
}

void MusicRewind::PlayAgain(int frame)
{
    if (frame < 0) return;
    Before& before = before_[size_t(frame % kKept)];
    if (!first_) {
        first_ = frame;
        wanted_ = before.frame == frame ? before.voice : heard_;
    }
    frame_ = frame;
    before = {frame, wanted_};
}

void MusicRewind::Start(int song, bool once)
{
    // Loudness is asked for before it, and stays.
    wanted_ = {song, once, false, wanted_.loud, wanted_.level, frame_};
    if (!Again()) heard_ = wanted_;
}

void MusicRewind::Stop()
{
    wanted_.song = MusicVoice::kNothing;
    wanted_.once = wanted_.held = false;
    wanted_.began = -1;
    if (!Again()) heard_ = wanted_;
}

void MusicRewind::Hold(bool held)
{
    wanted_.held = held;
    if (!Again()) heard_ = wanted_;
}

void MusicRewind::Loudness(uint32_t loud, uint32_t level)
{
    wanted_.loud = loud;
    wanted_.level = level;
    if (!Again()) heard_ = wanted_;
}

bool MusicRewind::Differs() const
{
    if (wanted_.song != heard_.song || wanted_.once != heard_.once) return true;
    if (wanted_.song == MusicVoice::kNothing || !first_) return false;
    // The same song: only when it begins anew now, and didn't the first time. A few frames sooner or later don't matter.
    return wanted_.began >= *first_ && heard_.began < *first_;
}

MusicRewind::Left MusicRewind::Settle()
{
    Left left;
    if (!Again()) return left;
    const bool other = Differs();
    left.voice = wanted_;
    left.stop = other && heard_.song != MusicVoice::kNothing;
    left.start = other && wanted_.song >= 0;
    left.louder = left.start || wanted_.loud != heard_.loud || wanted_.level != heard_.level;
    left.hold = left.start ? wanted_.held : wanted_.song != MusicVoice::kNothing && wanted_.held != heard_.held;
    heard_ = wanted_;
    first_.reset();
    return left;
}

void OncePerMatch::Begins(std::optional<int> frame)
{
    // Two matches never begin within so few frames of each other: it's the same one, played again.
    constexpr int kFrames = 16;
    const bool same = frame && last_ && std::abs(*frame - *last_) < kFrames;
    last_ = frame;
    if (!same) new_ = true;
}

bool OncePerMatch::Ask() { return std::exchange(new_, false); }

}  // namespace sf3tsoereborn::menu
