// A part of an XMA2 song as a file of its own: which frames it has, how they lie in its packets, and what its head says.
// Nothing here is sound: the "frames" are made-up bits with a length in front, laid in packets the way the game's files have them.
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <random>
#include <vector>

#include "check.h"
#include "menu/game_sets.h"
#include "menu/music_length.h"
#include "menu/xma_pieces.h"

using namespace sf3tsoereborn::menu;

namespace {

namespace fs = std::filesystem;
using Frame = std::vector<bool>;
constexpr size_t kPacket = 2048, kBits = (kPacket - 4) * 8, kBlock = 32;

void PutBits(std::vector<uint8_t>& bytes, size_t at, const Frame& bits)
{
    for (size_t i = 0; i < bits.size(); ++i, ++at) {
        const uint8_t mask = uint8_t(0x80 >> (at & 7));
        if (bits[i]) bytes[at >> 3] |= mask;
        else bytes[at >> 3] &= uint8_t(~mask);
    }
}

Frame GetBits(std::span<const uint8_t> bytes, size_t at, size_t count)
{
    Frame bits(count);
    for (size_t i = 0; i < count; ++i, ++at) bits[i] = bytes[at >> 3] >> (7 - (at & 7)) & 1;
    return bits;
}

void Number(std::vector<uint8_t>& bytes, uint32_t value, int count = 4)
{
    for (int i = 0; i < count; ++i) bytes.push_back(uint8_t(value >> (8 * i)));
}

struct Made {
    std::vector<Frame> frames;
    std::vector<uint8_t> file;
    size_t over_two = 0, split_length = 0;  // frames that go over two packets, and those whose length itself does
};

// Frames of `least` to `most` bits, in blocks of 32 packets as the game's encoder lays them: one behind the other over the packets of a block,
// the rest of a block all ones. A frame's last bit says whether another begins in the packet where it began.
Made MadeUp(size_t count, unsigned seed, uint32_t least = 300, uint32_t most = 2600, uint32_t first_heard = 384, uint8_t loops = 255, uint32_t streams = 1)
{
    std::mt19937 random(seed);
    Made made;
    std::vector<size_t> at(count);  // in the packets' contents laid end to end
    size_t here = 0;
    for (size_t i = 0; i < count; ++i) {
        const uint32_t bits = least + random() % (most - least + 1);
        Frame frame(bits);
        for (uint32_t bit = 0; bit < bits; ++bit) frame[bit] = bit < 15 ? (bits >> (14 - bit) & 1) != 0 : (random() & 1) != 0;
        const size_t block_end = (here / (kBlock * kBits) + 1) * kBlock * kBits;
        if (here + bits > block_end) here = block_end;
        at[i] = here, here += bits;
        made.frames.push_back(std::move(frame));
    }
    const size_t packets = (here + kBits - 1) / kBits;
    std::vector<uint8_t> content(packets * (kPacket - 4), 0xFF);
    std::vector<uint32_t> begin(packets, 0), first(packets, 0);
    for (size_t i = 0; i < count; ++i) {
        const size_t packet = at[i] / kBits;
        made.frames[i].back() = i + 1 < count && at[i + 1] / kBits == packet;
        PutBits(content, at[i], made.frames[i]);
        if (!begin[packet]++) first[packet] = uint32_t(at[i] % kBits);
        made.over_two += (at[i] + made.frames[i].size() - 1) / kBits != packet;
        made.split_length += (at[i] + 14) / kBits != packet;
    }
    std::vector<uint8_t> sound;
    for (size_t packet = 0; packet < packets; ++packet) {
        const uint32_t head = begin[packet] << 26 | first[packet] << 11 | 1u << 8;
        for (int i = 3; i >= 0; --i) sound.push_back(uint8_t(head >> (8 * i)));
        sound.insert(sound.end(), content.begin() + std::ptrdiff_t(packet * (kPacket - 4)), content.begin() + std::ptrdiff_t((packet + 1) * (kPacket - 4)));
    }
    const uint32_t encoded = uint32_t(count * 512), heard = count > 2 ? (encoded - 640) / 128 * 128 : 0;
    std::vector<uint8_t>& file = made.file;
    file = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' '};
    Number(file, 0x34);
    Number(file, 0x166, 2), Number(file, 2, 2), Number(file, 48000), Number(file, 24000), Number(file, 4, 2), Number(file, 16, 2), Number(file, 34, 2);
    Number(file, streams, 2), Number(file, 3), Number(file, encoded), Number(file, 0x10000), Number(file, 0), Number(file, heard + 17);
    Number(file, first_heard), Number(file, heard), file.push_back(loops), file.push_back(4), Number(file, uint32_t((packets + kBlock - 1) / kBlock), 2);
    // The game's files have a chunk between the two that the game reads; this one has an odd size, and so a byte to fill up.
    file.insert(file.end(), {'s', 'e', 'e', 'k'}), Number(file, 5), file.insert(file.end(), {1, 2, 3, 4, 5, 0});
    file.insert(file.end(), {'d', 'a', 't', 'a'}), Number(file, uint32_t(sound.size()));
    file.insert(file.end(), sound.begin(), sound.end());
    for (int i = 0; i < 4; ++i) file[4 + size_t(i)] = uint8_t((file.size() - 8) >> (8 * i));
    return made;
}

uint32_t Read(std::span<const uint8_t> bytes, size_t at, int count = 4)
{
    uint32_t value = 0;
    for (int i = 0; i < count; ++i) value |= uint32_t(bytes[at + size_t(i)]) << (8 * i);
    return value;
}

// A part's frames as a decoder finds them: each packet from its first bit, by the lengths and the last bits. False when a packet isn't as
// XmaPart says it makes them (whole frames only, the count in the head, all ones behind the last frame).
bool Walk(std::span<const uint8_t> part, std::vector<Frame>& frames)
{
    if (part.size() < 80 || std::memcmp(part.data(), "RIFF", 4) || std::memcmp(part.data() + 8, "WAVEfmt ", 8) || std::memcmp(part.data() + 72, "data", 4)) return false;
    if (Read(part, 4) != part.size() - 8 || Read(part, 16) != 0x34 || Read(part, 76) != part.size() - 80 || (part.size() - 80) % kPacket) return false;
    for (size_t packet = 80; packet < part.size(); packet += kPacket) {
        const uint8_t* const head = part.data() + packet;
        if ((head[0] & 3) || head[1] || head[2] != 1 || head[3]) return false;  // the first frame at bit 0, XMA2, nothing to skip
        const std::span<const uint8_t> content = part.subspan(packet + 4, kPacket - 4);
        size_t at = 0;
        uint32_t count = 0;
        for (bool more = true; more; ++count) {
            if (at + 15 > kBits) return false;
            uint32_t bits = 0;
            for (const bool bit : GetBits(content, at, 15)) bits = bits << 1 | uint32_t(bit);
            if (bits <= 15 || bits == 0x7FFF || at + bits > kBits) return false;
            frames.push_back(GetBits(content, at, bits));
            at += bits;
            more = frames.back().back();
        }
        if (count != uint32_t(head[0] >> 2)) return false;
        for (const bool bit : GetBits(content, at, kBits - at))
            if (!bit) return false;
    }
    return true;
}

// The same but for the last bit, whose meaning is about the packets
bool Same(const Frame& a, const Frame& b) { return a.size() == b.size() && std::equal(a.begin(), a.end() - 1, b.begin()); }

bool PartIs(const Made& made, std::span<const uint8_t> part, uint32_t from, uint32_t length)
{
    std::vector<Frame> frames;
    if (!Walk(part, frames)) return false;
    // From the frame before the first sample that's heard (the decoder's sample 384) to exactly one frame behind the one with the last sample
    // that's played, if the file has one there.
    const size_t first = from / 512, ends = first + (384 + length - 1) / 512, last = std::min(ends + 1, made.frames.size() - 1);
    if (frames.size() != last + 1 - first) return false;
    for (size_t i = 0; i < frames.size(); ++i)
        if (!Same(frames[i], made.frames[first + i])) return false;
    const std::span<const uint8_t> format = part.subspan(20, 0x34), whole = std::span(made.file).subspan(20, 0x34);
    // The head: as the whole file's, but for the frames, what's played, and the blocks
    if (!std::equal(format.begin(), format.begin() + 0x18, whole.begin()) || format[0x31] != whole[0x31] || Read(format, 0x1C) != 0x10000) return false;
    return Read(format, 0x18) == frames.size() * 512 && Read(format, 0x20) == 0 && Read(format, 0x24) == length && Read(format, 0x28) == 384 && Read(format, 0x2C) == length &&
           format[0x30] == 255 && Read(format, 0x32, 2) == (part.size() - 80 + 0xFFFF) / 0x10000;
}

std::vector<uint8_t> FileBytes(const fs::path& file)
{
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

void Write(const fs::path& file, std::span<const uint8_t> bytes)
{
    std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
}

}  // namespace

int main()
{
    // 3000 frames, as a song of half a minute: many over two packets, some with even their length over two, and several blocks.
    const Made made = MadeUp(3000, 7);
    const uint32_t heard = Read(made.file, 20 + 0x2C);
    CHECK(made.over_two > 200 && made.split_length > 0 && made.file.size() > 5 * 0x10000 && heard == 3000 * 512 - 640);

    // Parts from everywhere, also the whole and the very end
    const struct {
        uint32_t from, length;
    } parts[] = {{0, 128}, {0, 512 * 100}, {512, 128}, {512 * 7, 128 * 3}, {512 * 812, 128 * 7211}, {512 * 1000, 512 * 1000 + 384}, {0, heard}, {512 * 2990, heard - 512 * 2990},
                 {512 * 2998, 128}, {512 * 31, 512 * 64}};
    for (const auto& [from, length] : parts) {
        const auto part = XmaPart(made.file, from, length);
        CHECK(part && PartIs(made, *part, from, length));
        if (!part) continue;
        // The menu's length of it
        const auto seconds = XmaSeconds(std::span(*part).first(kXmaHead));
        CHECK(seconds && std::abs(*seconds - length / 48000.0) < 1e-9);
        // A part of a part: the same frames again
        if (length >= 512 * 4) {
            const auto again = XmaPart(*part, 512, length - 512 * 2);
            CHECK(again && PartIs(made, *again, from + 512, length - 512 * 2));
        }
    }
    // Where the last sample that's played is in the file's last frame, as at the end of every song of the game, no frame is behind it, and
    // that's fine. Anywhere else there is exactly one: two would be one too many (see XmaPart).
    {
        std::vector<Frame> frames;
        const auto end = XmaPart(made.file, 512 * 2990, heard - 512 * 2990);
        CHECK(end && Walk(*end, frames) && frames.size() == 10 && Same(frames.back(), made.frames.back()));
        frames.clear();
        const auto inside = XmaPart(made.file, 512 * 100, 512 * 50);
        CHECK(inside && Walk(*inside, frames) && frames.size() == 52 && Same(frames.back(), made.frames[151]));  // the last played sample is in frame 150
        frames.clear();
        const auto more = XmaPart(made.file, 512 * 100, 512 * 50 + 256);
        CHECK(more && Walk(*more, frames) && frames.size() == 53);  // now in frame 151
    }

    // What can't be: a part that doesn't begin on a frame, a length that isn't in the game's steps, more than the file plays
    CHECK(!XmaPart(made.file, 128, 1280) && !XmaPart(made.file, 511, 1280) && !XmaPart(made.file, 512, 100) && !XmaPart(made.file, 512, 0));
    CHECK(!XmaPart(made.file, 0, heard + 128) && !XmaPart(made.file, 512 * 2999, 128 * 4) && !XmaPart(made.file, 512 * 4000, 128) && !XmaPart(made.file, 0xFFFFFE00, 0xFFFFFF80));
    // Files that aren't as the game's songs: every way of being cut short, plain sound, two streams, another start of what's played, no count
    for (const size_t size : {size_t(0), size_t(11), size_t(40), size_t(79), size_t(100), made.file.size() / 2, made.file.size() - 1})
        CHECK(!XmaPart(std::span(made.file).first(size), 0, 1280));
    {
        std::vector<uint8_t> other = made.file;
        other[20] = 1, other[21] = 0;
        CHECK(!XmaPart(other, 0, 1280));
        CHECK(!XmaPart(MadeUp(100, 1, 300, 2600, 384, 255, 2).file, 0, 1280) && !XmaPart(MadeUp(100, 1, 300, 2600, 512).file, 0, 1280) &&
              !XmaPart(MadeUp(100, 1, 300, 2600, 384, 0).file, 0, 1280));
        // The number of frames in the head against what's there
        other = made.file;
        other[20 + 0x19] ^= 2;
        CHECK(!XmaPart(other, 0, 1280));
    }
    // Damaged sound: whatever is in the packets, there's an answer and nothing is read outside the file. (Most of these are refused; one that
    // only changes bits inside a frame gives a part with those bits.)
    {
        std::mt19937 random(99);
        const size_t sound = made.file.size() - (made.file.size() - 91) / kPacket * kPacket;
        int refused = 0;
        for (int round = 0; round < 300; ++round) {
            std::vector<uint8_t> broken = made.file;
            const size_t packet = sound + random() % ((broken.size() - sound) / kPacket) * kPacket;
            if (round % 3 == 0) broken[packet + random() % 4] ^= uint8_t(1u << random() % 8);           // a packet's head
            else if (round % 3 == 1) std::fill_n(broken.begin() + std::ptrdiff_t(packet + 4 + random() % 1000), 40, uint8_t(random()));  // some of its frames
            else std::fill_n(broken.begin() + std::ptrdiff_t(packet), kPacket, uint8_t(round));        // all of it
            const auto part = XmaPart(broken, 512 * 100, 512 * 2500);
            refused += !part;
            std::vector<Frame> frames;
            CHECK(!part || Walk(*part, frames));
        }
        CHECK(refused > 150);
    }
    // Frames as long as a packet can hold still get one each; a longer one can't be put in a packet by itself.
    {
        const Made big = MadeUp(40, 3, 16000, 16352);
        const auto part = XmaPart(big.file, 512, 512 * 30);
        std::vector<Frame> frames;
        CHECK(part && PartIs(big, *part, 512, 512 * 30) && (part->size() - 80) / kPacket == 32);
        CHECK(!XmaPart(MadeUp(40, 3, 16353, 16400).file, 512, 512 * 30));
        // And small ones, 63 to a packet: more its head can't say
        const Made tiny = MadeUp(2000, 5, 262, 300);
        const auto many = XmaPart(tiny.file, 0, 512 * 1500);
        CHECK(many && PartIs(tiny, *many, 0, 512 * 1500));
        for (size_t packet = 80; many && packet < many->size(); packet += kPacket) CHECK((*many)[packet] >> 2 <= 63);
    }

    // A start and a part that goes round
    {
        const uint32_t from = 512 * 812, length = 128 * 7211;
        const auto pieces = LoopPieces(made.file, from, length);
        CHECK(pieces && PartIs(made, pieces->start, 0, from) && PartIs(made, pieces->round, from, length));
        CHECK(pieces && pieces->start == *XmaPart(made.file, 0, from) && pieces->round == *XmaPart(made.file, from, length));
        // No piece under a second (48000 samples here): the next one has to be read while it plays
        CHECK(!LoopPieces(made.file, 512 * 93, length) && LoopPieces(made.file, 512 * 94, length) && !LoopPieces(made.file, from, 128 * 374) && LoopPieces(made.file, from, 128 * 375));
        CHECK(!LoopPieces(made.file, from, heard) && !LoopPieces(std::span(made.file).first(30), from, length));
    }
    CHECK(FileMark({}) == 0xCBF29CE484222325ull && FileMark(std::vector<uint8_t>{'a'}) == 0xAF63DC4C8601EC8Cull && FileMark(made.file) != FileMark(std::span(made.file).first(made.file.size() - 1)));

    // In the folders: the pieces are made once from the file that was measured, and a song of kind 1 comes back; any other file stays as it is.
    {
        std::error_code error;
        const fs::path root = fs::temp_directory_path() / "sf3tsoereborn_xma_pieces_test", game = root / "game", data = root / "data";
        fs::remove_all(root, error);
        fs::create_directories(game / "Sound" / "BGM");
        Write(game / "Sound" / "BGM" / "oSONG.xma", made.file);
        const Song whole{"oSONG", 0, 16, 127, 0, 0, 1048};
        const OneFileLoop loop{made.file.size(), FileMark(made.file), 512 * 812, 128 * 7211};
        const fs::path first = ArcadeFolder(data) / "Sound" / "BGM" / "aSONG_00.xma", second = ArcadeFolder(data) / "Sound" / "BGM" / "aSONG_01.xma";

        // Not the file that was measured: another size, or the same size with other bytes
        OneFileLoop other = loop;
        other.mark ^= 1;
        CHECK(WithLoop(whole, other, "aSONG", game, data) == whole && !fs::exists(first));
        other = loop, other.size += 1;
        CHECK(WithLoop(whole, other, "aSONG", game, data) == whole && !fs::exists(first));
        CHECK(WithLoop({"oNONE", 0, 16, 127, 0, 0, 1048}, loop, "aSONG", game, data).kind == 0 && !fs::exists(first));
        // A loop that the file hasn't got
        other = loop, other.length = heard;
        CHECK(WithLoop(whole, other, "aSONG", game, data) == whole && !fs::exists(first));

        const Song looped = WithLoop(whole, loop, "aSONG", game, data);
        CHECK(looped.name == "aSONG" && looped.kind == 1 && looped.first == 1 && looped.last == 1 && looped.place == 16 && looped.volume == 127 && looped.id == 1048);
        const auto pieces = LoopPieces(made.file, loop.from, loop.length);
        CHECK(pieces && FileBytes(first) == pieces->start && FileBytes(second) == pieces->round);
        // Again: nothing is written
        const auto time = fs::last_write_time(first, error);
        CHECK(WithLoop(whole, loop, "aSONG", game, data) == looped && fs::last_write_time(first, error) == time);
        // A piece that was damaged or cut short since is made anew, and nothing is left lying beside it
        Write(second, std::span(pieces->round).first(pieces->round.size() / 2));
        std::vector<uint8_t> bad = pieces->start;
        bad[5000] ^= 0x10;
        Write(first, bad);
        CHECK(WithLoop(whole, loop, "aSONG", game, data) == looped && FileBytes(first) == pieces->start && FileBytes(second) == pieces->round);
        size_t files = 0;
        for (const auto& entry : fs::directory_iterator(first.parent_path())) files += entry.is_regular_file();
        CHECK(files == 2);
        // The lengths for the menu: the start and one round
        const auto lengths = LengthsOf({{kArcade, {looped}}}, {ArcadeFolder(data), game});
        CHECK(lengths.contains("aSONG") && lengths.at("aSONG") == int((512 * 812 + 128 * 7211) / 48000.0 + 0.5));
        // Where the pieces can't be written the song stays one file
        fs::remove_all(ArcadeFolder(data), error);
        Write(data / "music" / "arcade", std::vector<uint8_t>{1});  // a file where the folder should be
        CHECK(WithLoop(whole, loop, "aSONG", game, data) == whole);
        fs::remove_all(root, error);
    }

    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
