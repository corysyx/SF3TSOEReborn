#include "menu/xma_pieces.h"

#include <algorithm>
#include <cstring>

namespace sf3tsoereborn::menu {
namespace {

// XMA2 as the game's songs have it. The sound is in packets of 2048 bytes: four bytes that say how many frames begin in the packet (6 bits), at
// which bit the first of them begins (15), a 1 (3) and how many packets to skip (8, always 0 with one stream); then the frames one after the
// other, each with its length in bits in its first 15 bits, and in its last bit whether another frame begins in the same packet. A frame may go
// on in the next packet. Behind the last frame of a block the bits are all 1.
constexpr size_t kPacket = 2048, kPacketHead = 4, kPacketBits = (kPacket - kPacketHead) * 8;
constexpr uint32_t kLengthBits = 15, kNoFrame = 0x7FFF, kMostFrames = 63;
constexpr size_t kFormatSize = 0x34;     // of the `fmt ` chunk: the game's loader copies that many bytes (sub_824B77D8)
// In the `fmt ` chunk: frames x 512; bytes in a block; then what the game plays of the file when the count at +0x30 isn't 0: from which sample
// and how many (its loader puts them in the buffer's "play from" and "play this many"). All the game's songs and pieces have 384 there: a
// decoder's first frame has nothing to lean on, and what it gives for the next one is 192 samples late (the SDK's xma_context.cpp).
constexpr size_t kEncoded = 0x18, kBlockBytes = 0x1C, kPlayFrom = 0x20, kPlayed = 0x24, kFrom = 0x28, kLength = 0x2C, kCount = 0x30, kBlocks = 0x32;
constexpr uint32_t kFirstHeard = 384;

uint32_t Number(std::span<const uint8_t> bytes, size_t at, int count = 4)
{
    uint32_t value = 0;
    for (int i = 0; i < count; ++i) value |= uint32_t(bytes[at + size_t(i)]) << (8 * i);
    return value;
}

void Put(std::vector<uint8_t>& bytes, size_t at, uint32_t value, int count = 4)
{
    for (int i = 0; i < count; ++i) bytes[at + size_t(i)] = uint8_t(value >> (8 * i));
}

// The content of a chunk of a RIFF file
std::optional<std::span<const uint8_t>> Chunk(std::span<const uint8_t> file, const char* name)
{
    if (file.size() < 12 || std::memcmp(file.data(), "RIFF", 4) || std::memcmp(file.data() + 8, "WAVE", 4)) return {};
    for (size_t at = 12; at + 8 <= file.size();) {
        const size_t size = Number(file, at + 4);
        if (size > file.size() - at - 8) return {};
        if (!std::memcmp(file.data() + at, name, 4)) return file.subspan(at + 8, size);
        at += 8 + size + (size & 1);
    }
    return {};
}

uint32_t Bits(std::span<const uint8_t> bytes, size_t at, uint32_t count)
{
    uint32_t value = 0;
    for (uint32_t i = 0; i < count; ++i, ++at) value = value << 1 | (bytes[at >> 3] >> (7 - (at & 7)) & 1u);
    return value;
}

struct Frame {
    size_t at;        // its first bit, in the packets' contents laid end to end
    uint32_t bits;
};

// All frames of the sound, in order; and the packets' contents without their heads, in which the frames are then in one piece. Nothing when
// something isn't as in the game's files.
std::optional<std::vector<Frame>> Frames(std::span<const uint8_t> sound, std::vector<uint8_t>& content)
{
    if (sound.empty() || sound.size() % kPacket) return {};
    const size_t packets = sound.size() / kPacket;
    content.resize(packets * (kPacket - kPacketHead));
    for (size_t packet = 0; packet < packets; ++packet)
        std::copy_n(sound.begin() + std::ptrdiff_t(packet * kPacket + kPacketHead), kPacket - kPacketHead,
                    content.begin() + std::ptrdiff_t(packet * (kPacket - kPacketHead)));
    std::vector<Frame> frames;
    size_t end = 0;  // of the last frame
    for (size_t packet = 0; packet < packets; ++packet) {
        const uint8_t* const head = sound.data() + packet * kPacket;
        const uint32_t count = head[0] >> 2, first = uint32_t(head[0] & 3) << 13 | uint32_t(head[1]) << 5 | head[2] >> 3;
        if ((head[2] & 7) != 1 || head[3] != 0) return {};  // not XMA2, or more than one stream
        if (!count) continue;
        size_t at = packet * kPacketBits + first;
        // A frame from the packet before ends where this packet's first one begins.
        if (first >= kPacketBits || (end > packet * kPacketBits && end != at)) return {};
        for (uint32_t i = 0; i < count; ++i) {
            if (at + kLengthBits > content.size() * 8 || at >= (packet + 1) * kPacketBits) return {};
            const uint32_t bits = Bits(content, at, kLengthBits);
            if (bits <= kLengthBits || bits == kNoFrame || at + bits > content.size() * 8) return {};
            frames.push_back({at, bits});
            at += bits;
        }
        end = at;
    }
    return frames;
}

// The frames in packets of their own. No frame goes over two packets here: each packet can be read by itself, as the last one of a block in the
// game's files, so however the sound is handed to the decoder, it never waits for the rest of a frame.
std::optional<std::vector<uint8_t>> Packed(std::span<const uint8_t> content, std::span<const Frame> frames)
{
    std::vector<uint8_t> sound;
    for (size_t next = 0; next < frames.size();) {
        const size_t packet = sound.size();
        sound.resize(packet + kPacket, 0xFF);
        size_t at = 0;
        uint32_t count = 0;
        const auto fits = [&](size_t frame, size_t from) { return frame < frames.size() && from + frames[frame].bits <= kPacketBits; };
        if (!fits(next, 0)) return {};  // longer than a packet: none of the game's is
        uint8_t* const to = sound.data() + packet + kPacketHead;
        while (count < kMostFrames && fits(next, at)) {
            const Frame& frame = frames[next];
            for (uint32_t bit = 0; bit < frame.bits; ++bit) {
                const size_t source = frame.at + bit, target = at + bit;
                const uint8_t mask = uint8_t(0x80 >> (target & 7));
                if (content[source >> 3] >> (7 - (source & 7)) & 1) to[target >> 3] |= mask;
                else to[target >> 3] &= uint8_t(~mask);
            }
            at += frame.bits;
            ++count, ++next;
            // Its last bit: does another frame begin in this packet?
            const bool more = count < kMostFrames && fits(next, at);
            const uint8_t mask = uint8_t(0x80 >> ((at - 1) & 7));
            if (more) to[(at - 1) >> 3] |= mask;
            else to[(at - 1) >> 3] &= uint8_t(~mask);
        }
        sound[packet] = uint8_t(count << 2);  // the first frame begins at bit 0
        sound[packet + 1] = 0;
        sound[packet + 2] = 1;
        sound[packet + 3] = 0;
    }
    return sound;
}

}  // namespace

std::optional<std::vector<uint8_t>> XmaPart(std::span<const uint8_t> file, uint32_t from, uint32_t length)
{
    const auto format = Chunk(file, "fmt "), sound = Chunk(file, "data");
    if (!format || !sound || format->size() < kFormatSize || Number(*format, 0, 2) != 0x166 || Number(*format, 0x12, 2) != 1) return {};
    if (from % kXmaFrame || !length || length % kXmaStep) return {};
    // What the game plays of the whole file has to be known, and to begin where all its songs do: `from` counts from there.
    if (!(*format)[kCount] || Number(*format, kFrom) != kFirstHeard || uint64_t(from) + length > Number(*format, kLength)) return {};
    std::vector<uint8_t> content;
    const auto frames = Frames(*sound, content);
    if (!frames || frames->size() != Number(*format, kEncoded) / kXmaFrame) return {};
    // The part begins a frame before the one with the first sample that's heard: that one is only there for the decoder to lean on. And it ends
    // exactly one frame behind the one with the last sample that's played. The game's XAudio2 tells the decoder to go from that frame straight
    // to the last one of the file (seen in an emulator), and the SDK's decoder finishes a frame's samples with the first 192 of the frame that
    // it decodes next: so the next one it is, and no other.
    const size_t first = from / kXmaFrame, ends = first + (kFirstHeard + length - 1) / kXmaFrame;
    if (ends >= frames->size()) return {};
    const size_t last = std::min(ends + 1, frames->size() - 1);
    const auto packed = Packed(content, std::span(*frames).subspan(first, last + 1 - first));
    if (!packed) return {};

    const uint32_t block = Number(*format, kBlockBytes) ? Number(*format, kBlockBytes) : 0x10000;
    std::vector<uint8_t> part(20 + kFormatSize + 8);
    std::memcpy(part.data(), "RIFF", 4);
    Put(part, 4, uint32_t(part.size() + packed->size() - 8));
    std::memcpy(part.data() + 8, "WAVEfmt ", 8);
    Put(part, 16, kFormatSize);
    std::copy_n(format->begin(), kFormatSize, part.begin() + 20);
    Put(part, 20 + kEncoded, uint32_t((last + 1 - first) * kXmaFrame));
    Put(part, 20 + kPlayFrom, 0);
    Put(part, 20 + kPlayed, length);  // the menu's lengths are read here (XmaSeconds)
    Put(part, 20 + kFrom, kFirstHeard);
    Put(part, 20 + kLength, length);
    part[20 + kCount] = 255;
    Put(part, 20 + kBlocks, uint32_t((packed->size() + block - 1) / block), 2);
    std::memcpy(part.data() + 20 + kFormatSize, "data", 4);
    Put(part, 20 + kFormatSize + 4, uint32_t(packed->size()));
    part.insert(part.end(), packed->begin(), packed->end());
    return part;
}

std::optional<XmaPieces> LoopPieces(std::span<const uint8_t> file, uint32_t from, uint32_t length)
{
    const auto format = Chunk(file, "fmt ");
    if (!format || format->size() < kFormatSize) return {};
    const uint32_t second = Number(*format, 4);  // samples a second
    if (!second || from < second || length < second) return {};
    auto start = XmaPart(file, 0, from), round = XmaPart(file, from, length);
    if (!start || !round) return {};
    return XmaPieces{std::move(*start), std::move(*round)};
}

uint64_t FileMark(std::span<const uint8_t> file)
{
    uint64_t mark = 0xCBF29CE484222325ull;
    for (const uint8_t byte : file) mark = (mark ^ byte) * 0x100000001B3ull;
    return mark;
}

}  // namespace sf3tsoereborn::menu
