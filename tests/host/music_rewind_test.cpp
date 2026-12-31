#include <random>
#include <vector>

#include "check.h"
#include "menu/music_rewind.h"

using namespace sf3tsoereborn::menu;

namespace {

// What's really heard, by what it's told
struct Speaker {
    int song = -1, starts = 0, stops = 0;
    bool held = false;
    uint32_t loud = 0;
    void Do(const MusicRewind::Left& left)
    {
        if (left.stop) song = -1, ++stops;
        if (left.louder) loud = left.voice.loud;
        if (left.start) song = left.voice.song, held = false, ++starts;
        if (left.hold) held = left.voice.held;
    }
};

struct Asked {
    enum What { kStart, kStop, kHold, kLetGo, kLoud } what;
    int value = 0;
};
using Frame = std::vector<Asked>;

void Tell(MusicRewind& music, const Frame& frame, Speaker* speaker)
{
    for (const Asked& ask : frame) {
        switch (ask.what) {
        case Asked::kStart: music.Start(ask.value, false); break;
        case Asked::kStop: music.Stop(); break;
        case Asked::kHold: music.Hold(true); break;
        case Asked::kLetGo: music.Hold(false); break;
        case Asked::kLoud: music.Loudness(uint32_t(ask.value), 20); break;
        }
        if (!speaker) continue;
        if (ask.what == Asked::kStart) speaker->song = ask.value, speaker->held = false, ++speaker->starts;
        if (ask.what == Asked::kStop) speaker->song = -1, ++speaker->stops;
        if (ask.what == Asked::kHold || ask.what == Asked::kLetGo) speaker->held = ask.what == Asked::kHold;
        if (ask.what == Asked::kLoud) speaker->loud = uint32_t(ask.value);
    }
}

// Frames 0 and on as they were first, then back to `from` and again as they are now
Speaker Went(const std::vector<Frame>& first, int from, const std::vector<Frame>& then)
{
    MusicRewind music;
    Speaker speaker;
    music.Forget({});
    for (size_t i = 0; i < first.size(); ++i) music.Play(int(i)), Tell(music, first[i], &speaker);
    for (size_t i = size_t(from); i < then.size(); ++i) music.PlayAgain(int(i)), Tell(music, then[i], nullptr);
    speaker.Do(music.Settle());
    CHECK(!music.Again() && !music.Settle().Any());
    return speaker;
}

const Frame kSong5{{Asked::kStop}, {Asked::kLoud, 70}, {Asked::kStart, 5}}, kSong6{{Asked::kStop}, {Asked::kLoud, 60}, {Asked::kStart, 6}};

void OneByOne()
{
    // The same again, also a frame sooner or later: it goes on
    CHECK(Went({{}, {}, kSong5, {}}, 1, {{}, {}, kSong5, {}}).starts == 1);
    CHECK(Went({{}, {}, kSong5, {}}, 1, {{}, kSong5, {}, {}}).starts == 1);
    CHECK(Went({{}, {}, kSong5, {}}, 1, {{}, {}, {}, kSong5}).starts == 1);
    // Another one, or none at all
    const Speaker other = Went({{}, kSong5, {}}, 1, {{}, kSong6, {}});
    CHECK(other.song == 6 && other.starts == 2 && other.loud == 60);
    CHECK(Went({{}, kSong5, {}}, 1, {{}, {}, {}}).song == -1);
    // The round didn't end after all: the song from before is back
    const Speaker back = Went({kSong5, {}, kSong6, {}}, 1, {kSong5, {}, {}, {}});
    CHECK(back.song == 5 && back.loud == 70);
    // It begins anew only the second time, as for a rematch with the same song
    CHECK(Went({kSong5, {}, {}, {}}, 1, {kSong5, {}, kSong5, {}}).starts == 2);
    CHECK(Went({kSong5, {}, {}, {}}, 1, {kSong5, {}, {}, {}}).starts == 1);
    // The end of a match, and a fade
    const Speaker end = Went({kSong5, {}, {{Asked::kStop}}}, 1, {kSong5, {}, {{Asked::kLoud, 30}}});
    CHECK(end.song == 5 && end.loud == 30);
    CHECK(Went({kSong5, {{Asked::kHold}}, {}}, 1, {kSong5, {}, {{Asked::kHold}}}).held);
    CHECK(!Went({kSong5, {{Asked::kHold}}, {}}, 1, {kSong5, {}, {}}).held);
}

// Whatever comes back: in the end the right song is heard, and as loud as it should be
void AnyWay()
{
    std::minstd_rand random(7);
    const auto one = [&] {
        Frame frame;
        switch (random() % 12) {
        case 0: return kSong5;
        case 1: return kSong6;
        case 2: frame.push_back({Asked::kStop}); break;
        case 3: frame.push_back({Asked::kLoud, int(random() % 80)}); break;
        case 4: frame.push_back({random() % 2 ? Asked::kHold : Asked::kLetGo}); break;
        }
        return frame;
    };
    for (int run = 0; run < 300; ++run) {
        MusicRewind music;
        music.Forget({});
        Speaker heard, right;  // `right`: nothing ever came back
        std::vector<Speaker> was;
        std::vector<Frame> frames;
        for (int now = 0; now < 200; ++now) {
            if (now > 8 && random() % 4 == 0) {
                const int from = now - 1 - int(random() % 8);
                right = was[size_t(from)];
                for (int i = from; i < now; ++i) {
                    if (random() % 3 == 0) frames[size_t(i)] = one();
                    was[size_t(i)] = right;
                    music.PlayAgain(i);
                    Tell(music, frames[size_t(i)], nullptr);
                    Speaker next = right;
                    MusicRewind alone;
                    Tell(alone, frames[size_t(i)], &next);
                    right = next;
                }
                heard.Do(music.Settle());
                CHECK(heard.song == right.song && (right.song < 0 || (heard.loud == right.loud && heard.held == right.held)));
            }
            frames.push_back(one());
            was.push_back(right);
            music.Play(now);
            Tell(music, frames.back(), &heard);
            MusicRewind alone;
            Tell(alone, frames.back(), &right);
        }
    }
}

void Playlists()
{
    OncePerMatch match;
    CHECK(!match.Ask());
    match.Begins(100);
    CHECK(match.Ask() && !match.Ask());
    match.Begins(100);  // played again, also a bit later than the first time
    CHECK(!match.Ask());
    match.Begins(107);
    CHECK(!match.Ask());
    match.Forget();  // another session, whose first match begins at the same frame
    match.Begins(100);
    CHECK(match.Ask() && !match.Ask());
    match.Begins(160);  // a quick rematch
    CHECK(match.Ask());
    for (int i = 0; i < 3; ++i) {  // not online
        match.Begins({});
        CHECK(match.Ask() && !match.Ask());
    }
}

}  // namespace

int main()
{
    OneByOne();
    AnyWay();
    Playlists();
    if (!g_failed) std::puts("ok");
    return g_failed != 0;
}
