#include "menu/plain_song.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <numbers>

namespace sf3tsoereborn::menu {
namespace {

constexpr size_t kFormat = 20, kFormatSize = 0x34;            // where the `fmt ` chunk's content is, and how much of it the game copies
constexpr size_t kCount = kFormat + 0x24;                     // our own: samples in the file. XAudio2 reads only 18 bytes of a plain format
constexpr uint32_t kPiece = 10 * kSongRate;                   // 1.7 MB: the game's own biggest piece has 3.7 MB, and each is read and kept whole
constexpr uint32_t kShortest = kSongRate;                     // the next piece is only asked for when one begins, and has to be read before it ends

void Put(std::vector<uint8_t>& file, size_t at, uint32_t value, int bytes = 4)
{
    for (int i = 0; i < bytes; ++i) file[at + size_t(i)] = uint8_t(value >> (8 * i));
}

uint32_t Number(std::span<const uint8_t> file, size_t at, int bytes = 4)
{
    uint32_t value = 0;
    for (int i = 0; i < bytes; ++i) value |= uint32_t(file[at + size_t(i)]) << (8 * i);
    return value;
}

// A sinc with a Kaiser window, 16 waves to each side, which takes out what's above half the lower of the two rates. By table, a straight line
// between its entries.
constexpr int kWaves = 16, kSteps = 256;

double Bessel(double x)
{
    double sum = 1, term = 1;
    for (int k = 1; k < 40; ++k) term *= (x / (2 * k)) * (x / (2 * k)), sum += term;
    return sum;
}

const std::vector<float>& Kernel()
{
    static const std::vector<float> table = [] {
        std::vector<float> made(size_t(kWaves * kSteps + 2));
        const double beta = 9.0, whole = Bessel(beta);
        for (size_t i = 0; i < made.size(); ++i) {
            const double u = double(i) / kSteps, edge = std::min(1.0, u / kWaves), pi = std::numbers::pi;
            made[i] = float((i ? std::sin(pi * u) / (pi * u) : 1.0) * Bessel(beta * std::sqrt(1 - edge * edge)) / whole);
        }
        return made;
    }();
    return table;
}

int16_t Whole(double value) { return int16_t(std::clamp(std::lround(value), -32768L, 32767L)); }

// `samples` of them, in pieces of about `piece`, none longer than the next by more than one sample
void Cut(std::span<const int16_t> stereo, uint32_t piece, std::vector<std::vector<uint8_t>>* out)
{
    const uint64_t samples = stereo.size() / 2, count = std::max<uint64_t>(1, (samples + piece - 1) / piece);
    for (uint64_t i = 0; i < count; ++i) {
        const uint64_t from = samples * i / count, to = samples * (i + 1) / count;
        out->push_back(PlainFile(stereo.subspan(size_t(from * 2), size_t((to - from) * 2))));
    }
}

uint32_t Pieces(uint64_t samples, uint32_t piece) { return samples ? uint32_t((samples + piece - 1) / piece) : 0; }

}  // namespace

std::vector<uint8_t> PlainFile(std::span<const int16_t> stereo)
{
    const size_t samples = stereo.size() / 2;
    std::vector<uint8_t> file(kPlainHead + samples * 4);
    std::memcpy(file.data(), "RIFF", 4), std::memcpy(file.data() + 8, "WAVEfmt ", 8), std::memcpy(file.data() + kFormat + kFormatSize, "data", 4);
    Put(file, 4, uint32_t(file.size() - 8)), Put(file, 16, kFormatSize), Put(file, kPlainHead - 4, uint32_t(samples * 4));
    // WAVEFORMATEX: plain sound, 2 channels, the rate, bytes a second, bytes a sample, bits. XAudio2 turns down anything that doesn't add up.
    Put(file, kFormat, 1, 2), Put(file, kFormat + 2, 2, 2), Put(file, kFormat + 4, kSongRate), Put(file, kFormat + 8, kSongRate * 4);
    Put(file, kFormat + 12, 4, 2), Put(file, kFormat + 14, 16, 2);
    // The rest of the 0x34 bytes stays 0. Byte +0x30 above all: with anything else there the loader plays only the part named at +0x28 and +0x2C.
    Put(file, kCount, uint32_t(samples));
    for (size_t i = 0; i < samples * 2; ++i) {
        file[kPlainHead + 2 * i] = uint8_t(uint16_t(stereo[i]) >> 8), file[kPlainHead + 2 * i + 1] = uint8_t(stereo[i]);
    }
    return file;
}

std::optional<uint32_t> PlainSamples(std::span<const uint8_t> head)
{
    if (head.size() < kCount + 4 || std::memcmp(head.data(), "RIFF", 4) || std::memcmp(head.data() + 8, "WAVEfmt ", 8)) return {};
    if (Number(head, 16) != kFormatSize || Number(head, kFormat, 2) != 1 || Number(head, kFormat + 2, 2) != 2) return {};
    if (Number(head, kFormat + 14, 2) != 16) return {};
    return Number(head, kCount);
}

Sound Resampled(std::span<const int16_t> stereo, double from, double to, size_t count)
{
    Sound out(count * 2);
    const int64_t have = int64_t(stereo.size() / 2);
    if (!count || !have || !(to > from)) return out;
    const double step = (to - from) / double(count);
    if (step == 1.0 && from == std::floor(from)) {
        for (size_t n = 0; n < count; ++n) {
            const int64_t at = int64_t(from) + int64_t(n);
            if (at >= 0 && at < have) out[2 * n] = stereo[size_t(2 * at)], out[2 * n + 1] = stereo[size_t(2 * at + 1)];
        }
        return out;
    }
    // Going to a lower rate the filter is as much wider as the rate is lower, so that nothing folds back.
    const double narrow = std::min(1.0, 1.0 / step), reach = kWaves / narrow;
    const std::vector<float>& kernel = Kernel();
    for (size_t n = 0; n < count; ++n) {
        const double at = from + double(n) * step;
        const int64_t low = int64_t(std::ceil(at - reach)), high = int64_t(std::floor(at + reach));
        double left = 0, right = 0, weights = 0;
        for (int64_t k = low; k <= high; ++k) {
            const double u = std::abs(at - double(k)) * narrow * kSteps;
            const size_t cell = size_t(u);
            if (cell >= size_t(kWaves * kSteps)) continue;
            const double weight = kernel[cell] + (kernel[cell + 1] - kernel[cell]) * (u - double(cell));
            weights += weight;
            if (k >= 0 && k < have) left += weight * stereo[size_t(2 * k)], right += weight * stereo[size_t(2 * k + 1)];
        }
        // Dividing by what the weights come to keeps a steady level steady, at every fraction of a sample.
        if (weights > 0) out[2 * n] = Whole(left / weights), out[2 * n + 1] = Whole(right / weights);
    }
    return out;
}

std::optional<PlainSong> PlainPieces(std::span<const int16_t> stereo, double rate, std::optional<Loop> loop)
{
    const uint64_t have = stereo.size() / 2;
    if (!have || !(rate >= 4000 && rate <= 400000)) return {};
    const double faster = kSongRate / rate;
    if (double(have) * faster >= 4.0e9) return {};
    const auto samples = [&](uint64_t of) { return size_t(std::max<int64_t>(1, std::llround(double(of) * faster))); };
    if (loop && !(loop->from < loop->to && loop->to <= have)) loop.reset();

    Sound before, round;
    if (!loop) {
        round = Resampled(stereo, 0, double(have), samples(have));
    } else {
        // The song laid out as it's heard: up to the loop's end, the loop once more, and the loop's start again. So the filter finds at the loop's
        // end what comes next, and at its start what came before, and the loop closes without a click. What the file has behind the loop's end
        // isn't used.
        const uint64_t length = loop->to - loop->from, extra = 4 * kWaves * uint64_t(std::max(1.0, 1 / faster)) + 8;
        Sound line(stereo.begin(), stereo.begin() + ptrdiff_t(loop->to * 2));
        for (uint64_t i = 0; i < length + extra; ++i) {
            const size_t at = size_t(loop->from + i % length) * 2;
            line.push_back(stereo[at]), line.push_back(stereo[at + 1]);
        }
        // Each part is stretched by less than half a sample to a whole number of samples, so that both seams fall between two samples.
        if (loop->from) before = Resampled(line, 0, double(loop->from), samples(loop->from));
        round = Resampled(line, double(loop->to), double(loop->to + length), samples(length));
    }
    PlainSong song;
    song.samples = uint32_t((before.size() + round.size()) / 2);
    // A loop shorter than a second is written several times over, and so is one behind a start that short: the same to the ear, and the game gets
    // the time it needs to read the next piece.
    if (const bool start = !before.empty() && before.size() / 2 < kShortest; start || (loop && round.size() / 2 < kShortest)) {
        const Sound once = round;
        while (loop && round.size() / 2 < kShortest) round.insert(round.end(), once.begin(), once.end());
        while (start && before.size() / 2 < kShortest) before.insert(before.end(), once.begin(), once.end());
    }

    uint32_t piece = kPiece;
    while (Pieces(before.size() / 2, piece) + Pieces(round.size() / 2, piece) > kMostPieces) piece += piece / 4;
    if (!before.empty()) Cut(before, piece, &song.pieces);
    song.first = uint32_t(song.pieces.size());
    Cut(round, piece, &song.pieces);
    song.last = uint32_t(song.pieces.size()) - 1;
    return song;
}

std::string PieceName(uint32_t piece)
{
    char name[16];
    std::snprintf(name, sizeof name, "_%02X", unsigned(piece));
    return name;
}

}  // namespace sf3tsoereborn::menu
