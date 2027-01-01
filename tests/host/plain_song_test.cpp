// Songs as plain sound under the game's .xma names: the file byte by byte, the change of rate, and a loop that closes without a click.
// All sound here is made up: tones.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <numbers>
#include <vector>

#include "check.h"
#include "menu/music_length.h"
#include "menu/plain_song.h"

using namespace sf3tsoereborn::menu;

namespace {

constexpr double kTwoPi = 2 * std::numbers::pi;

// A tone, a little different left and right
Sound Tone(size_t samples, double rate, double pitch, double loud = 12000, double begin = 0)
{
    Sound sound(samples * 2);
    for (size_t i = 0; i < samples; ++i) {
        const double at = kTwoPi * pitch * (begin + double(i)) / rate;
        sound[2 * i] = int16_t(std::lround(loud * std::sin(at))), sound[2 * i + 1] = int16_t(std::lround(loud * std::cos(at)));
    }
    return sound;
}

// A file's samples again, as the game's XAudio2 reads them: the high byte first
Sound Read(const std::vector<uint8_t>& file)
{
    Sound sound;
    for (size_t at = kPlainHead; at + 1 < file.size(); at += 2) sound.push_back(int16_t(uint16_t(file[at] << 8 | file[at + 1])));
    return sound;
}

// What's heard: the pieces from the first on, and then the repeating ones `rounds` times more
Sound Heard(const PlainSong& song, int rounds)
{
    Sound heard;
    const auto add = [&](uint32_t piece) { const Sound one = Read(song.pieces[piece]); heard.insert(heard.end(), one.begin(), one.end()); };
    for (uint32_t piece = 0; piece <= song.last; ++piece) add(piece);
    for (int round = 0; round < rounds; ++round)
        for (uint32_t piece = song.first; piece <= song.last; ++piece) add(piece);
    return heard;
}

// The biggest step from one sample to the next, left channel: a click is a step far bigger than the tone's own
int Step(const Sound& sound)
{
    int most = 0;
    for (size_t i = 2; i < sound.size(); i += 2) most = std::max(most, std::abs(sound[i] - sound[i - 2]));
    return most;
}

double Loudest(const Sound& sound, size_t from, size_t to)
{
    double most = 0;
    for (size_t i = from * 2; i < to * 2 && i < sound.size(); ++i) most = std::max(most, std::abs(double(sound[i])));
    return most;
}

void TestFile()
{
    const Sound sound = {0x1234, -2, 0x7FFF, -32768, 5, 6, 7};  // the odd one at the end is left out
    const std::vector<uint8_t> file = PlainFile(sound);
    CHECK(file.size() == 80 + 12 && kPlainHead == 80);
    const uint8_t head[] = {'R', 'I', 'F', 'F', 84, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 0x34, 0, 0, 0,
                            1, 0, 2, 0, 0x44, 0xAC, 0, 0, 0x10, 0xB1, 2, 0, 4, 0, 16, 0, 0, 0};
    CHECK(!std::memcmp(file.data(), head, sizeof head));
    // Nothing else in the 0x34 bytes but the number of samples at +0x24; +0x30 is 0, or the game plays only a part
    for (size_t at = 38; at < 72; ++at) CHECK(file[at] == (at == 56 ? 3 : 0));
    CHECK(!std::memcmp(file.data() + 72, "data", 4) && file[76] == 12 && !file[77] && !file[78] && !file[79]);
    const uint8_t samples[] = {0x12, 0x34, 0xFF, 0xFE, 0x7F, 0xFF, 0x80, 0x00, 0, 5, 0, 6};
    CHECK(!std::memcmp(file.data() + 80, samples, sizeof samples));
    CHECK(Read(file) == Sound(sound.begin(), sound.begin() + 6));
    CHECK(PlainSamples(file) == 3u && !PlainSamples(std::span(file).first(40)) && !PlainSamples(std::vector<uint8_t>(100)));
    CHECK(PlainFile({}).size() == 80 && PlainSamples(PlainFile({})) == 0u);

    // The menu's lengths know it, and still know the game's own kind
    const std::vector<uint8_t> second = PlainFile(Tone(kSongRate * 3 / 2, kSongRate, 440));
    CHECK(XmaSeconds(std::span(second).first(kXmaHead)) == 1.5);
    std::vector<uint8_t> other = second;
    other[20] = 2;  // some other kind of sound
    CHECK(!XmaSeconds(other));
    other = second, other[34] = 8;
    CHECK(!XmaSeconds(other));
    CHECK(PieceName(0) == "_00" && PieceName(10) == "_0A" && PieceName(26) == "_1A" && kMostPieces == 27);
}

void TestRate()
{
    // The same rate: a copy, also of a part, and silence outside
    const Sound tone = Tone(1000, 44100, 1000);
    CHECK(Resampled(tone, 0, 1000, 1000) == tone);
    const Sound part = Resampled(tone, 990, 1010, 20);
    CHECK(part.size() == 40 && part[0] == tone[1980] && part[19] == tone[1999] && part[20] == 0 && part[39] == 0);
    CHECK(Resampled({}, 0, 10, 10) == Sound(20) && Resampled(tone, 5, 5, 0).empty());

    // Up, as from a Dreamcast disc: the same tone comes out, to within 3 of 12000 (inside, away from the ends)
    for (const double rate : {37000.0, 22050.0, 48000.0, 96000.0}) {
        const size_t have = size_t(rate / 2), count = kSongRate / 2;
        const Sound in = Tone(have, rate, 1000), out = Resampled(in, 0, double(have), count), want = Tone(count, kSongRate, 1000);
        int worst = 0;
        for (size_t i = 200; i < (count - 200) * 2; ++i) worst = std::max(worst, std::abs(out[i] - want[i]));
        CHECK(out.size() == count * 2 && worst <= 3);
    }
    // Down: what the lower rate can't hold is gone and doesn't come back as another tone
    const Sound high = Tone(48000, 96000, 30000), gone = Resampled(high, 0, 48000, 22050);
    CHECK(Loudest(gone, 200, 21800) <= 2);
    // A steady level stays one at every fraction, and the loudest sound doesn't wrap round
    const Sound level(4000, 20000), same = Resampled(level, 0, 2000, 2383);
    CHECK(std::all_of(same.begin() + 200, same.end() - 200, [](int16_t v) { return v == 20000; }));
    // The loudest square wave: what goes over the top is held there and doesn't come out at the bottom
    Sound square(4000);
    for (size_t i = 0; i < square.size(); ++i) square[i] = i / 40 % 2 ? 32767 : -32768;
    const Sound held = Resampled(square, 0, 2000, 2383);
    for (size_t n = 100; n < 2283; ++n)
    {
        const double at = double(n) * 2000 / 2383;  // 20 samples up, 20 down; away from the edges
        const bool up = size_t(at) / 20 % 2 == 1;
        if (std::fmod(at, 20) > 4 && std::fmod(at, 20) < 16) CHECK((held[2 * n] > 20000) == up && std::abs(held[2 * n]) > 20000);
    }
}

void TestLoop()
{
    // 0.9 s before the loop, a loop of 2.5 s that holds whole waves of the tone, and behind the loop's end a loud noise that must never be heard
    // (on the discs a song's file goes on behind its loop point).
    for (const double rate : {37000.0, 44100.0}) {
        const uint64_t from = uint64_t(rate * 0.9) + 7, length = uint64_t(rate * 2.5) + 3, to = from + length;
        const double pitch = 500 * rate / double(length);  // 500 waves in the loop, about 200 a second
        Sound in = Tone(size_t(to), rate, pitch);
        for (int i = 0; i < 20000; ++i) in.push_back(int16_t(i % 2 ? 30000 : -30000));
        const auto song = PlainPieces(in, rate, Loop{from, to});
        CHECK(song && song->first == 1 && song->last == 1 && song->pieces.size() == 2);
        if (!song) continue;
        const uint32_t before = uint32_t(std::lround(double(from) * kSongRate / rate));
        const uint32_t round = uint32_t(std::lround(double(length) * kSongRate / rate));
        CHECK(song->samples == before + round);
        // The start is under a second, so one round of the loop is written behind it
        CHECK(PlainSamples(song->pieces[0]) == before + round && PlainSamples(song->pieces[1]) == round);
        const Sound heard = Heard(*song, 3);
        CHECK(heard.size() == size_t(before + 5 * round) * 2);
        // No click anywhere: no step bigger than the tone's own, and never louder than the tone. (Not the first samples: there the right channel
        // comes in from silence at its loudest, which is a click of the made-up sound's own.)
        const int own = int(12000 * kTwoPi * pitch / kSongRate) + 8;
        const Sound inside(heard.begin() + 800, heard.end());
        CHECK(Step(inside) <= own && Loudest(inside, 0, inside.size()) <= 12003);
        // And it's the tone all the way through: each part has a whole number of samples, so its pitch is off by less than half a sample in all,
        // and five rounds later it's still in step
        const double waves = double(from) * pitch / rate;  // before the loop
        const Sound start = Tone(before, kSongRate, waves * kSongRate / before);
        const double in_loop = 500.0 * kSongRate / round;
        const Sound rest = Tone(size_t(5) * round, kSongRate, in_loop, 12000, waves * kSongRate / in_loop);
        int worst = 0;
        for (size_t i = 400; i < start.size(); ++i) worst = std::max(worst, std::abs(heard[i] - start[i]));
        for (size_t i = 0; i < rest.size(); ++i) worst = std::max(worst, std::abs(heard[start.size() + i] - rest[i]));
        CHECK(worst <= 6);
    }
}

void TestPieces()
{
    // No loop: the whole song repeats; 25 s are three pieces, none over 10 s
    const Sound song = Tone(25 * 44100, 44100, 300);
    const auto plain = PlainPieces(song, 44100);
    CHECK(plain && plain->pieces.size() == 3 && plain->first == 0 && plain->last == 2 && plain->samples == 25 * 44100u);
    if (plain) {
        for (const auto& piece : plain->pieces) CHECK(*PlainSamples(piece) == 25 * 44100u / 3);
        CHECK(Heard(*plain, 0) == song);
    }
    // A loop that makes no sense is no loop
    for (const Loop loop : {Loop{5, 5}, Loop{9, 2}, Loop{0, 25 * 44100u + 1}}) {
        const auto same = PlainPieces(song, 44100, loop);
        CHECK(same && plain && same->pieces == plain->pieces && same->first == 0);
    }
    // A loop from the very start has nothing before it
    const auto whole = PlainPieces(song, 44100, Loop{0, 20 * 44100u});
    CHECK(whole && whole->first == 0 && whole->last == 1 && whole->samples == 20 * 44100u);
    // 12 s, then 21 s round and round: 2 pieces and 3
    const auto two = PlainPieces(Tone(40 * 22050, 22050, 300), 22050, Loop{12 * 22050u, 33 * 22050u});
    CHECK(two && two->first == 2 && two->last == 4 && two->samples == 33 * 44100u);
    // A very short loop is written out to a second
    const auto tiny = PlainPieces(Tone(44100, 44100, 441), 44100, Loop{1000, 1100});
    CHECK(tiny && tiny->first == 1 && tiny->last == 1 && tiny->samples == 1100);
    if (tiny) CHECK(*PlainSamples(tiny->pieces[1]) == 44100 && *PlainSamples(tiny->pieces[0]) >= 44100);
    if (tiny) CHECK(Step(Heard(*tiny, 2)) <= int(12000 * kTwoPi * 441 / 44100) + 8);
    // A long song: never more pieces than the game has names for
    const Sound quiet(size_t(300) * 44100 * 2);
    const auto longest = PlainPieces(quiet, 44100, Loop{60 * 44100u, 300 * 44100u});
    CHECK(longest && longest->pieces.size() <= kMostPieces && longest->first >= 1 && longest->samples == 300 * 44100u);
    if (longest) {
        uint64_t all = 0;
        for (const auto& piece : longest->pieces) all += *PlainSamples(piece);
        CHECK(all == 300 * 44100u);
    }
    CHECK(!PlainPieces({}, 44100) && !PlainPieces(song, 0) && !PlainPieces(song, -5) && !PlainPieces(std::span(song).first(1), 44100));
}

}  // namespace

int main()
{
    TestFile();
    TestRate();
    TestLoop();
    TestPieces();
    if (g_failed) return std::printf("%d failed\n", g_failed), 1;
    std::printf("plain_song_test: ok\n");
    return 0;
}
