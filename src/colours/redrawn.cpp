#include "colours/redrawn.h"

#include <algorithm>
#include <climits>
#include <cstdlib>
#include <initializer_list>
#include <iterator>
#include <map>
#include <set>
#include <utility>

namespace sf3tsoereborn::colours {
namespace {

constexpr int kRyu = 2, kKen = 11, kSean = 12, kAkuma = 14;
// All places are dots from where the game has the fighter: to the right, and down (above is negative). They face left.
using Dot = std::pair<int, int>;
using Dots = std::map<Dot, int>;
struct Box {
    int left, right, top, bottom;
    bool Has(const Dot& at) const { return at.first >= left && at.first <= right && at.second >= top && at.second <= bottom; }
};
bool OneOf(int value, std::initializer_list<int> all) { return std::ranges::find(all, value) != all.end(); }
bool Between(int value, int from, int to) { return value >= from && value <= to; }
constexpr Dot kBeside[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
Dot Plus(const Dot& a, const Dot& b) { return {a.first + b.first, a.second + b.second}; }
struct Pair { int from, to; };
int Swap(std::span<const Pair> pairs, int value, int otherwise)
{
    const auto found = std::ranges::find(pairs, value, &Pair::from);
    return found == pairs.end() ? otherwise : found->to;
}

std::optional<Dots> Read(std::span<const uint8_t> file, int number)
{
    const auto picture = ReadPicture(file, size_t(number));
    if (!picture) return {};
    Dots dots;
    for (const Picture::Run& run : picture->runs)
        for (int x = 0; x < run.width; ++x) dots[{picture->left + run.x + x, picture->top + run.y}] = run.colour;
    return dots;
}

std::optional<Picture> Drawn(const Dots& dots)
{
    if (dots.empty()) return {};
    int left = INT_MAX, right = INT_MIN, top = INT_MAX, bottom = INT_MIN;
    for (const auto& [at, colour] : dots) {
        left = std::min(left, at.first), right = std::max(right, at.first);
        top = std::min(top, at.second), bottom = std::max(bottom, at.second);
    }
    Picture out;
    out.width = right - left + 1, out.height = bottom - top + 1, out.left = left, out.top = top;
    for (int y = top; y <= bottom; ++y)
        for (int x = left; x <= right; ++x) {
            const auto dot = dots.find({x, y});
            if (dot == dots.end()) continue;
            const auto colour = uint8_t(dot->second);
            if (auto* last = out.runs.empty() ? nullptr : &out.runs.back(); last && last->y == y - top && last->x + last->width == x - left && last->colour == colour && last->width < 63) ++last->width;
            else out.runs.push_back({uint16_t(x - left), uint16_t(y - top), 1, colour});
            ++out.dots[colour];
        }
    return out;
}

// Only the head itself, without loose dots of what's around it.
Dots Biggest(const Dots& dots)
{
    std::set<Dot> left, best;
    for (const auto& [at, colour] : dots) left.insert(at);
    while (!left.empty()) {
        std::vector<Dot> next{*left.begin()};
        std::set<Dot> part{next[0]};
        left.erase(left.begin());
        while (!next.empty()) {
            const Dot at = next.back();
            next.pop_back();
            for (const Dot& step : kBeside)
                if (const Dot to = Plus(at, step); left.erase(to)) part.insert(to), next.push_back(to);
        }
        if (part.size() > best.size()) best = std::move(part);
    }
    Dots out;
    for (const Dot& at : best) out[at] = dots.at(at);
    return out;
}

// Moved so that its middle is there.
Dots Moved(const Dots& dots, const Dot& to)
{
    if (dots.empty()) return {};
    int left = INT_MAX, right = INT_MIN, top = INT_MAX, bottom = INT_MIN;
    for (const auto& [at, colour] : dots) {
        left = std::min(left, at.first), right = std::max(right, at.first);
        top = std::min(top, at.second), bottom = std::max(bottom, at.second);
    }
    const auto half = [](int sum) { return (sum - (sum < 0 && sum % 2)) / 2; };  // down, also below zero
    const Dot by{to.first - half(left + right), to.second - half(top + bottom)};
    Dots out;
    for (const auto& [at, colour] : dots) out[Plus(at, by)] = colour;
    return out;
}

// Akuma's dive kick. His hair, beads, rope and sandals go; the head is the one of a punch in a jump, which looks the same way.
std::optional<Dots> DiveKick(const Dots& akumas, int picture, int fighter, const Dots& heads)
{
    constexpr int kFirstOfThem = 982, kSleeve = 2, kEdge = 6, kShade = 3;
    struct Head { int fighter; Box box, band; Dot by; };
    static constexpr Head kHeads[] = {
        {kRyu, {-24, 2, -113, -95}, {-6, 10, -126, -104}, {-16, 5}}, {kKen, {-23, 0, -111, -96}, {1, 0, 0, 0}, {-15, 6}}, {kSean, {-21, -1, -113, -98}, {1, 0, 0, 0}, {-17, 7}}};
    const auto found = std::ranges::find(kHeads, fighter, &Head::fighter);
    if (found == std::end(kHeads)) return {};
    const Dot by{found->by.first + (picture == kFirstOfThem ? 3 : 0), found->by.second};

    static constexpr Pair kGlove[] = {{48, 61}, {49, 61}, {50, 57}, {51, 59}, {52, 60}, {53, 61}, {54, 61}, {55, 57}, {56, 57}, {57, 59}, {58, 59}, {59, 60}, {60, 60}, {61, 61}};
    static constexpr Pair kSoles[] = {{56, 44}, {57, 44}, {58, 45}, {59, 45}, {60, 45}};
    static constexpr Pair kHand[] = {{34, 61}, {35, 61}, {36, 61}, {37, 57}, {38, 59}, {39, 59}, {40, 60}, {43, 57}, {44, 59}, {45, 59}, {46, 60}, {47, 60}};
    Dots out;
    std::set<Dot> hole;
    int wrist = INT_MIN;
    for (const auto& [at, was] : akumas) {
        const auto [x, y] = at;
        int c = was;
        if ((y < -84 && x <= 0 && c >= 48) || (c >= 34 && y < -92 && x < -7) || (c >= 34 && y < -87 && x < -17) || (c == 1 && y < -92 && x < -18)) {
            hole.insert(at);
            continue;
        }
        if (c >= 48) {
            if (Between(y, -86, -66) && x > -16) c = OneOf(c, {53, 48, 49}) ? 52 : 1;  // the belt
            else c = y < -42 && x < -24 ? Swap(kGlove, c, 57) : Swap(kSoles, c, 45);
        } else if (c == 29) {
            c = 24;
        }
        out[at] = c;
        if (OneOf(c, {57, 59, 60, 61}) && y > -70 && x < -20) wrist = std::max(wrist, y);
    }
    if (wrist == INT_MIN) return {};
    for (auto& [at, c] : out)  // the glove goes over the back of the hand
        if (Between(at.second, wrist - 4, wrist + 3) && at.first < -24 && at.first > -58 && Between(c, 34, 47)) c = Swap(kHand, c, 57);
    for (const Dot& at : hole)  // his suit, as far as it's inside
        if (at.first >= -24 && 1000 * at.second >= -105000 - 360 * (at.first + 24)) out[at] = kSleeve;
    std::set<Dot> head;
    for (const auto& [from, c] : heads) {
        if (!found->box.Has(from) && !(found->band.Has(from) && OneOf(c, {56, 57, 58, 59, 61, 62}))) continue;
        const Dot at = Plus(from, by);
        head.insert(at);
        if (Between(c, 2, 28) || (fighter != kRyu && at.second > -94 && Between(c, 34, 47) && at.first > -20)) continue;
        out[at] = c;
    }
    std::vector<Dot> edge;
    for (const auto& [at, c] : out) {
        const auto was = akumas.find(at);
        if (at.second > -68 && Between(c, 43, 45) && was != akumas.end() && was->second >= 56 &&
            std::ranges::any_of(kBeside, [&](const Dot& step) { return !out.contains(Plus(at, step)); })) edge.push_back(at);
    }
    for (const Dot& at : edge) out[at] = 39;
    for (const Dot& at : hole) {
        const auto dot = out.find(at);
        if (dot == out.end() || dot->second != kSleeve) continue;
        const bool rim = !head.contains(at) && (!out.contains({at.first, at.second - 1}) || !out.contains({at.first - 1, at.second}) || !out.contains({at.first + 1, at.second}));
        const int pattern = ((at.first * 2 + at.second) % 9 + 9) % 9;
        if (rim) dot->second = kEdge;
        else if (pattern < 2) dot->second = kShade;
    }
    if (fighter == kRyu) return out;
    static constexpr Pair kKens[] = {{61, 56}, {57, 57}, {59, 58}, {60, 59}}, kSeans[] = {{61, 56}, {57, 57}, {59, 59}, {60, 59}};
    for (auto& [at, c] : out)
        if (c >= 53 && at.second > -70) c = Swap(fighter == kKen ? std::span<const Pair>(kKens) : kSeans, c, c);
    return out;
}

// The same throw from the moment that he gets hold of the other one: over him on his hands, and up again for the slam. By picture: his hair, the beads
// around his neck, where his suit shows once they're gone, the torn cloth that goes, gloves, soles, a belt that's drawn in the colours of skin and
// what's dark in his face. Then whether the head is tucked, by how many quarters it turns, where its middle goes and whether it's in front of his arms.
constexpr Box kNone{1, 0, 1, 0};
struct Hold {
    int picture;
    Box hair;
    std::vector<Dot> beads;  // around them
    Box fill;
    std::vector<Box> cloth, gloves, soles;
    Box belt, dark;
    bool tucked;
    int quarters;
    Dot middle;
    bool front;
};
const std::vector<Hold>& Holds()
{
    static const std::vector<Hold> all{
        {989, {-40, -8, -92, -70}, {{-28, -100}, {-24, -103}, {-10, -102}, {-4, -92}, {-7, -75}, {-14, -73}, {-18, -80}, {-28, -88}}, {-24, 0, -103, -70}, {{-40, -29, -100, -86}}, {{-50, -22, -65, -46}, {-20, 8, -62, -42}},
         {{5, 30, -38, -15}}, kNone, {-20, -6, -79, -70}, true, 0, {-27, -83}, true},
        {990, {-36, -9, -74, -50}, {{-40, -80}, {-12, -81}, {-13, -68}, {-20, -70}, {-28, -68}, {-30, -60}, {-40, -66}}, {-34, -8, -82, -66}, {{-50, -39, -84, -62}}, {{-44, -18, -52, -36}, {-14, 14, -55, -36}},
         {{8, 40, -106, -90}, {20, 50, -62, -36}}, kNone, kNone, true, 1, {-24, -63}, true},
        {991, {-22, 6, -62, -44}, {{-34, -70}, {-12, -70}, {-11, -60}, {-18, -57}, {-34, -55}}, {-30, -8, -72, -58}, {{-50, -37, -74, -58}}, {{-26, -8, -54, -36}, {2, 26, -54, -34}},
         {{-4, 30, -112, -96}, {30, 62, -104, -80}}, kNone, kNone, true, 1, {-9, -55}, true},
        {992, {-14, 16, -60, -34}, {{-26, -56}, {-6, -56}, {-6, -46}, {-26, -46}}, {-24, -4, -58, -48}, {{-46, -36, -60, -50}, {-36, -24, -50, -40}}, {{-14, -3, -52, -34}, {14, 36, -52, -34}},
         {{-24, 8, -112, -94}, {16, 50, -112, -94}}, kNone, kNone, true, 1, {4, -49}, false},
        {993, {4, 18, -70, -52}, {{4, -68}, {18, -68}, {18, -58}, {4, -58}}, {4, 20, -66, -50}, {}, {{28, 50, -58, -36}},
         {{-16, 18, -114, -90}, {-54, -26, -94, -64}}, {-16, 4, -52, -36}, kNone, true, 2, {13, -63}, false},
        {994, {4, 32, -94, -72}, {{0, -79}, {8, -79}, {14, -82}, {14, -71}, {9, -69}, {0, -70}}, {0, 16, -80, -66}, {{24, 36, -60, -44}}, {{30, 50, -74, -54}},
         {{-44, -14, -114, -92}, {-64, -32, -80, -54}}, {1, 9, -66, -42}, kNone, false, 0, {10, -81}, false},
        {995, {0, 22, -110, -86}, {{-3, -88}, {2, -93}, {12, -93}, {14, -78}, {8, -76}, {-3, -79}}, {-3, 16, -88, -72}, {{30, 38, -80, -60}}, {{30, 50, -90, -72}},
         {{-76, -44, -52, -28}, {-62, -28, -30, -4}}, kNone, kNone, false, 0, {6, -91}, false},
        {996, {0, 20, -110, -88}, {{-5, -82}, {0, -90}, {11, -90}, {12, -78}, {6, -74}, {-5, -77}}, {-5, 14, -85, -70}, {{30, 42, -88, -68}}, {{30, 54, -98, -82}},
         {{-78, -40, -28, -8}, {-32, 2, -4, 6}}, kNone, kNone, false, 0, {5, -90}, false},
        {997, {-11, 10, -106, -88}, {{-14, -86}, {-10, -92}, {-1, -92}, {0, -80}, {-4, -75}, {-14, -73}}, {-15, 2, -86, -70}, {{16, 28, -92, -74}}, {{-12, 10, -108, -98}, {18, 44, -104, -86}},
         {{-44, -8, -8, 6}, {20, 54, -18, 8}}, kNone, kNone, false, 0, {-6, -91}, false},
    };
    return all;
}

bool Inside(const Dot& at, const std::vector<Dot>& around)
{
    const auto [x, y] = at;
    bool in = false;
    for (size_t i = 0; i < around.size(); ++i) {
        const auto [x1, y1] = around[i];
        const auto [x2, y2] = around[(i + 1) % around.size()];
        const int way = y2 > y1 ? 1 : -1;
        if ((y1 > y) != (y2 > y) && (x - x1) * (y2 - y1) * way < (y - y1) * (x2 - x1) * way) in = !in;
    }
    return in;
}

// Without the parts that are smaller than that.
void DropLoose(Dots& dots, size_t least)
{
    std::set<Dot> left;
    for (const auto& [at, colour] : dots) left.insert(at);
    while (!left.empty()) {
        std::vector<Dot> part{*left.begin()};
        left.erase(left.begin());
        for (size_t i = 0; i < part.size(); ++i)
            for (const Dot& step : kBeside)
                if (const Dot to = Plus(part[i], step); left.erase(to)) part.push_back(to);
        if (part.size() < least)
            for (const Dot& at : part) dots.erase(at);
    }
}

// What makes the body his and not Akuma's: a neck, his collar and lapels, hems without tears and a plain belt. By picture, in this order.
// The first two take away cloth, or all. Then four that work in a box, and three that only go where there's nothing yet: the arm that was behind
// Akuma's hair, the glove's cuff, and the edge of it.
enum Stroke { kCut, kDrop, kFill, kLine, kPlain, kHem, kEdges, kDye, kBehind, kCuff, kRim };
struct Brush {
    Stroke stroke;
    std::vector<Dot> at;  // a polygon, a line, or two corners
    int colour, wide = 1;
};
const std::vector<Brush>& StrokesFor(int picture)
{
    static const std::map<int, std::vector<Brush>> all{
        {989, {{kDye, {{25, -101}, {31, -93}}, 8}, {kFill, {{-27, -96}, {-20, -101}, {-8, -101}, {-5, -90}, {-24, -90}}, 2},
             {kFill, {{-24, -90}, {-5, -90}, {-6, -79}, {-12, -72}, {-24, -72}}, 11}, {kFill, {{-25, -89}, {-20, -88}, {-16, -84}, {-17, -79}, {-21, -78}}, 37},
             {kLine, {{-27, -96}, {-24, -90}, {-19, -89}, {-15, -85}, {-15, -79}, {-18, -76}, {-24, -75}}, 8},
             {kLine, {{-24, -93}, {-18, -92}, {-12, -87}, {-12, -79}, {-16, -73}}, 8}, {kPlain, {{-6, -99}, {8, -86}}, 2}, {kHem, {{-8, -95}, {8, -70}}, 8},
             {kDrop, {{-35, -80}, {-26, -80}, {-23, -74}, {-24, -72}, {-35, -73}}, 1}, {kCut, {{-26, -77}, {-22, -76}, {-20, -70}, {-26, -70}}, 1},
             {kLine, {{-24, -77}, {-21, -74}, {-20, -69}}, 8}, {kBehind, {{-27, -80}, {-21, -80}, {-20, -68}, {-25, -68}}, 44},
             {kBehind, {{-32, -84}, {-24, -84}, {-25, -68}, {-35, -70}, {-35, -76}}, 36}}},
        {990, {{kDrop, {{-34, -63}, {-26, -63}, {-26, -53}, {-34, -53}}, 1}, {kCut, {{-24, -55}, {-19, -55}, {-19, -51}, {-24, -52}}, 1},
             {kCut, {{-40, -67}, {-29, -67}, {-29, -58}, {-40, -58}}, 1}, {kDrop, {{-41, -82}, {-37, -82}, {-37, -62}, {-41, -62}}, 1},
             {kDrop, {{-18, -68}, {-11, -68}, {-7, -58}, {-18, -58}}, 1}, {kPlain, {{-24, -90}, {-6, -64}}, 11},
             {kFill, {{-36, -80}, {-12, -80}, {-13, -68}, {-20, -71}, {-28, -71}, {-35, -68}}, 11},
             {kFill, {{-27, -73}, {-20, -74}, {-18, -70}, {-18, -66}, {-28, -66}}, 36},
             {kLine, {{-36, -78}, {-34, -69}, {-29, -67}, {-27, -72}, {-20, -74}, {-17, -70}, {-11, -66}}, 8},
             {kLine, {{-32, -71}, {-28, -76}, {-19, -77}, {-13, -72}}, 8}, {kFill, {{-34, -70}, {-28, -70}, {-28, -68}, {-34, -68}}, 11},
             {kLine, {{-35, -68}, {-29, -67}, {-27, -71}}, 8}, {kHem, {{-14, -84}, {2, -62}}, 8}, {kBehind, {{-26, -67}, {-21, -67}, {-22, -51}, {-26, -51}}, 44},
             {kBehind, {{-28, -67}, {-25, -67}, {-25, -51}, {-27, -51}}, 38}, {kBehind, {{-35, -68}, {-28, -68}, {-27, -51}, {-33, -51}, {-35, -58}}, 36}}},
        {991, {{kDrop, {{-20, -59}, {-14, -59}, {-14, -53}, {-20, -53}}, 1}, {kCut, {{-40, -62}, {-13, -62}, {-13, -54}, {-40, -54}}, 1},
             {kDrop, {{-37, -66}, {-34, -66}, {-34, -58}, {-37, -58}}, 1}, {kPlain, {{-22, -84}, {-5, -60}}, 11},
             {kFill, {{-36, -74}, {-10, -74}, {-9, -62}, {-17, -60}, {-27, -61}, {-34, -66}}, 11}, {kFill, {{-14, -63}, {-7, -62}, {-6, -56}, {-13, -57}}, 36},
             {kFill, {{-26, -61}, {-19, -61}, {-19, -60}, {-26, -60}}, 11},
             {kLine, {{-37, -72}, {-34, -65}, {-27, -60}, {-20, -59}, {-15, -60}, {-13, -64}, {-9, -65}}, 8},
             {kLine, {{-25, -61}, {-17, -64}, {-15, -67}, {-9, -68}}, 8}, {kHem, {{-14, -78}, {0, -60}}, 8},
             {kCuff, {{-23, -51}, {-12, -51}, {-10, -43}, {-22, -43}}, 1}, {kBehind, {{-16, -59}, {-10, -59}, {-11, -51}, {-16, -51}}, 44},
             {kBehind, {{-18, -60}, {-16, -60}, {-16, -51}, {-18, -51}}, 38}, {kBehind, {{-25, -60}, {-18, -60}, {-18, -51}, {-23, -51}}, 36}}},
        {992, {{kCut, {{-5, -49}, {7, -49}, {7, -36}, {-4, -36}}, 1}, {kCut, {{-40, -54}, {-4, -54}, {-4, -44}, {-40, -44}}, 1},
             {kPlain, {{-24, -74}, {-4, -50}}, 11}, {kFill, {{-36, -66}, {-8, -66}, {-5, -54}, {-14, -52}, {-26, -53}, {-34, -58}}, 11},
             {kFill, {{-7, -57}, {8, -56}, {8, -49}, {-5, -48}}, 36}, {kLine, {{-37, -64}, {-34, -57}, {-26, -52}, {-13, -51}, {-8, -54}, {-6, -58}}, 8},
             {kLine, {{-18, -53}, {-12, -57}, {-9, -62}}, 8}, {kHem, {{-14, -70}, {-2, -50}}, 8}, {kCuff, {{-13, -47}, {0, -47}, {0, -39}, {-10, -39}}, 1},
             {kBehind, {{-8, -52}, {-3, -52}, {-3, -47}, {-7, -47}}, 44}, {kBehind, {{-10, -52}, {-8, -52}, {-7, -47}, {-9, -47}}, 38},
             {kBehind, {{-17, -52}, {-10, -52}, {-9, -47}, {-14, -47}}, 36}}},
        {993, {{kCut, {{15, -41}, {34, -46}, {34, -32}, {15, -37}}, 1}, {kEdges, {{13, -52}, {34, -36}}, 8}, {kFill, {{3, -60}, {13, -57}, {12, -50}, {2, -54}}, 11},
             {kFill, {{5, -59}, {13, -57}, {12, -53}}, 37}, {kLine, {{2, -60}, {8, -55}, {12, -50}}, 8}, {kLine, {{1, -56}, {6, -52}, {9, -47}}, 8}}},
        {994, {{kDrop, {{2, -80}, {4, -80}, {4, -78}, {2, -78}}, 1}, {kCut, {{19, -55}, {32, -62}, {32, -44}, {21, -46}}, 1}, {kEdges, {{13, -60}, {32, -44}}, 8},
             {kFill, {{0, -79}, {5, -78}, {14, -70}, {13, -60}, {2, -66}}, 2}, {kFill, {{5, -76}, {14, -73}, {13, -68}}, 37},
             {kLine, {{3, -77}, {8, -70}, {13, -66}}, 8}, {kLine, {{1, -73}, {6, -66}, {11, -60}}, 8}}},
        {995, {{kDrop, {{-13, -84}, {-9, -84}, {-9, -79}, {-12, -76}}, 1}, {kDye, {{-21, -72}, {-9, -62}}, 8},
             {kDrop, {{-20, -83}, {-13, -83}, {-13, -71}, {-20, -71}}, 1}, {kFill, {{-9, -79}, {-3, -80}, {-3, -69}, {-9, -69}}, 3},
             {kCut, {{23, -68}, {34, -72}, {34, -60}, {23, -62}}, 1}, {kEdges, {{20, -74}, {34, -60}}, 8},
             {kFill, {{-3, -88}, {1, -88}, {12, -84}, {14, -78}, {0, -74}, {-8, -73}, {-7, -79}}, 3}, {kFill, {{2, -86}, {12, -86}, {9, -78}, {5, -77}}, 37},
             {kLine, {{-3, -87}, {-6, -80}, {-10, -74}, {-11, -70}}, 8}, {kLine, {{0, -87}, {5, -77}, {0, -70}}, 8}, {kLine, {{-2, -84}, {2, -77}, {-3, -70}}, 8},
             {kLine, {{13, -85}, {6, -77}}, 8}}},
        {996, {{kDrop, {{-20, -76}, {-13, -76}, {-13, -64}, {-20, -64}}, 1}, {kFill, {{-10, -74}, {-4, -75}, {-4, -63}, {-10, -63}}, 3},
             {kCut, {{25, -92}, {36, -92}, {36, -70}, {28, -68}, {25, -72}}, 1}, {kDrop, {{28, -90}, {30, -90}, {30, -88}, {28, -88}}, 1},
             {kEdges, {{20, -76}, {34, -60}}, 8}, {kFill, {{-4, -86}, {0, -86}, {12, -82}, {13, -74}, {-1, -70}, {-8, -72}}, 3},
             {kFill, {{1, -84}, {11, -84}, {8, -76}, {4, -75}}, 37}, {kLine, {{-4, -86}, {-8, -78}, {-12, -70}, {-12, -63}}, 8},
             {kLine, {{-1, -85}, {4, -75}, {-2, -64}}, 8}, {kLine, {{-3, -82}, {1, -75}, {-5, -64}}, 8}, {kLine, {{12, -83}, {5, -75}}, 8}}},
        {997, {{kDrop, {{-30, -75}, {-20, -75}, {-20, -56}, {-30, -56}}, 1}, {kDrop, {{-27, -55}, {-22, -55}, {-22, -50}, {-27, -50}}, 1},
             {kFill, {{-19, -74}, {-2, -76}, {-2, -59}, {-19, -59}}, 2}, {kCut, {{12, -92}, {30, -92}, {30, -78}, {13, -78}}, 1},
             {kEdges, {{10, -78}, {20, -58}}, 8}, {kFill, {{-14, -87}, {-1, -84}, {-1, -76}, {-17, -72}}, 3},
             {kFill, {{-10, -85}, {-2, -85}, {-4, -77}, {-7, -76}}, 37}, {kLine, {{-14, -87}, {-17, -78}, {-19, -70}, {-19, -59}}, 8},
             {kLine, {{-11, -85}, {-7, -76}, {-11, -60}}, 8}, {kLine, {{-13, -82}, {-10, -76}, {-14, -60}}, 8}, {kLine, {{-1, -83}, {-6, -76}}, 8},
             {kLine, {{-18, -58}, {-6, -57}, {6, -59}}, 1}, {kLine, {{-18, -57}, {-6, -56}, {6, -58}}, 1}, {kLine, {{-18, -56}, {-6, -55}, {3, -57}}, 1},
             {kLine, {{-13, -55}, {-16, -42}}, 1, 3}, {kLine, {{-9, -55}, {-6, -43}}, 1, 3}}},
        {998, {{kFill, {{-36, -60}, {-28, -62}, {-22, -58}, {-22, -48}, {-34, -46}, {-40, -48}}, 11}, {kPlain, {{-42, -66}, {-8, -41}}, 11},
             {kFill, {{-36, -58}, {-29, -60}, {-26, -55}, {-31, -50}, {-37, -51}}, 37}, {kLine, {{-28, -62}, {-25, -56}, {-29, -49}, {-38, -48}}, 8},
             {kLine, {{-23, -60}, {-22, -56}, {-25, -49}}, 8}, {kHem, {{-42, -52}, {-10, -34}}, 8}}},
        {999, {{kFill, {{-38, -58}, {-30, -61}, {-24, -58}, {-24, -50}, {-38, -49}}, 11}, {kPlain, {{-44, -66}, {-8, -41}}, 11},
             {kFill, {{-38, -58}, {-31, -60}, {-28, -56}, {-32, -51}, {-38, -51}}, 37}, {kLine, {{-31, -61}, {-27, -56}, {-31, -50}, {-39, -50}}, 8},
             {kLine, {{-26, -59}, {-23, -56}, {-26, -50}}, 8}, {kHem, {{-44, -54}, {-10, -36}}, 8}}},
        {1000, {{kFill, {{-36, -62}, {-28, -65}, {-22, -61}, {-22, -54}, {-38, -53}}, 11}, {kPlain, {{-46, -68}, {-10, -42}}, 11},
             {kFill, {{-36, -62}, {-29, -64}, {-26, -60}, {-30, -55}, {-37, -55}}, 37}, {kLine, {{-29, -65}, {-25, -60}, {-29, -54}, {-38, -54}}, 8},
             {kLine, {{-23, -62}, {-21, -60}, {-24, -54}}, 8}, {kHem, {{-46, -58}, {-10, -36}}, 8}}},
    };
    return all.at(picture == 1001 ? 1000 : picture);
}

std::vector<Dot> LineBetween(const Dot& from, const Dot& to)
{
    const int across = to.first - from.first, down = to.second - from.second, n = std::max({std::abs(across), std::abs(down), 1});
    const auto at = [n](int way, int i) { const int sum = 2 * way * i + n; return (sum - (sum < 0 ? 2 * n - 1 : 0)) / (2 * n); };  // to the nearest, halves up
    std::vector<Dot> out;
    for (int i = 0; i <= n; ++i) out.push_back({from.first + at(across, i), from.second + at(down, i)});
    return out;
}

int GloveOf(int fighter, int colour);

// Also gives where there's skin or an arm now that his head goes in front of.
std::set<Dot> Paint(Dots& dots, const std::vector<Brush>& strokes, int fighter)
{
    constexpr int kLastOfSuit = 32, kOutline = 8, kMiddleOfGlove = 56;
    std::set<Dot> under;
    const auto cloth = [&](const Dot& at) { const auto dot = dots.find(at); return dot == dots.end() || dot->second <= kLastOfSuit; };  // or nothing
    for (const Brush& brush : strokes) {
        std::set<Dot> area;
        const auto& points = brush.at;
        if (OneOf(brush.stroke, {kCut, kDrop, kFill, kBehind, kCuff})) {
            Box around{INT_MAX, INT_MIN, INT_MAX, INT_MIN};
            for (const auto& [x, y] : points) around = {std::min(around.left, x), std::max(around.right, x), std::min(around.top, y), std::max(around.bottom, y)};
            for (int x = around.left; x <= around.right; ++x)
                for (int y = around.top; y <= around.bottom; ++y)
                    if (Inside({x, y}, points)) area.insert({x, y});
            for (size_t i = 0; i < points.size(); ++i) for (const Dot& at : LineBetween(points[i], points[(i + 1) % points.size()])) area.insert(at);
            for (const Dot& at : area) {
                if (brush.stroke == kDrop || (brush.stroke == kCut && cloth(at))) dots.erase(at);
                else if (brush.stroke == kFill && cloth(at)) dots[at] = brush.colour;
                else if ((brush.stroke == kBehind || brush.stroke == kCuff) && !dots.contains(at)) dots[at] = brush.stroke == kCuff ? GloveOf(fighter, kMiddleOfGlove) : brush.colour;
                else continue;
                if (const auto now = dots.find(at); now != dots.end() && now->second > kLastOfSuit) under.insert(at);
            }
        } else if (brush.stroke == kRim) {
            for (size_t i = 0; i + 1 < points.size(); ++i)
                for (const Dot& at : LineBetween(points[i], points[i + 1]))
                    if (dots.try_emplace(at, brush.colour).second) under.insert(at);
        } else if (brush.stroke == kLine) {
            for (size_t i = 0; i + 1 < points.size(); ++i)
                for (const Dot& at : LineBetween(points[i], points[i + 1]))
                    for (int w = 0; w < brush.wide; ++w)
                        if (const Dot to{at.first + w, at.second}; cloth(to)) dots[to] = brush.colour;
        } else {
            const Box box{points[0].first, points[1].first, points[0].second, points[1].second};
            for (const auto& [at, c] : dots) {
                if (!box.Has(at)) continue;
                const auto beside = [&](auto&& is) { return std::ranges::any_of(kBeside, [&](const Dot& step) { const auto dot = dots.find(Plus(at, step)); return is(dot == dots.end() ? 0 : dot->second); }); };
                if (brush.stroke == kPlain ? OneOf(c, {4, 5, 7, 8, 12}) : brush.stroke == kDye ? c <= kBlack
                    : Between(c, 2, kLastOfSuit) && (brush.stroke == kHem ? beside([](int other) { return Between(other, 33, 47); }) : beside([](int other) { return !other; })))
                    area.insert(at);
            }
            for (const Dot& at : area) dots[at] = brush.stroke == kPlain ? brush.colour : kOutline;
        }
    }
    return under;
}

// The same edge all the way round, as in the game's own pictures: one dark skin, a darker one in the shade, the darkest of the glove, and the cloth's.
void Ink(Dots& dots, const std::set<Dot>& under)
{
    constexpr int kSkin = 40, kShade = 46, kGlove = 59, kLitCloth = 7, kCloth = 8;
    constexpr size_t kSpeck = 6;
    std::set<Dot> black;
    for (const auto& [at, c] : dots)
        if (c <= kBlack) black.insert(at);
    while (!black.empty()) {  // specks that were Akuma's beads: as what's beside them
        std::vector<Dot> speck{*black.begin()};
        black.erase(black.begin());
        for (size_t i = 0; i < speck.size(); ++i)
            for (const Dot& step : kBeside)
                if (const Dot to = Plus(speck[i], step); black.erase(to)) speck.push_back(to);
        if (speck.size() >= kSpeck) continue;
        bool any = false, glove = false, skin = false;
        for (const Dot& at : speck)
            for (const Dot& step : kBeside)
                if (const auto dot = dots.find(Plus(at, step)); dot != dots.end() && dot->second > kBlack)
                    any = true, glove |= dot->second >= 54, skin |= Between(dot->second, 33, 47);
        if (any)
            for (const Dot& at : speck) dots[at] = glove ? kGlove : skin ? kSkin : kCloth;
    }
    Dots edges;
    for (const auto& [at, c] : dots) {
        const bool edge = std::ranges::any_of(kBeside, [&](const Dot& step) { return !dots.contains(Plus(at, step)); });
        const Dot over{at.first, at.second - 1};
        const auto arm = dots.find(over);
        if (Between(c, 54, 58) && (edge || (under.contains(over) && arm != dots.end() && Between(arm->second, 33, 47)))) edges[at] = kGlove;
        else if (!edge) continue;
        else if (OneOf(c, {2, 3})) edges[at] = kLitCloth;
        else if (OneOf(c, {11, 12})) edges[at] = kCloth;
        else if (Between(c, 33, 39)) edges[at] = kSkin;
        else if (Between(c, 41, 45)) edges[at] = kShade;
    }
    for (const auto& [at, c] : edges) dots[at] = c;
}

// Closes what shows through him in the middle, where Akuma has something that's gone. What was open in Akuma's picture stays so.
void CloseGaps(Dots& dots, const Dots& akumas)
{
    if (dots.empty()) return;
    Box around{INT_MAX, INT_MIN, INT_MAX, INT_MIN};
    for (const auto& [at, c] : dots) around = {std::min(around.left, at.first - 1), std::max(around.right, at.first + 1), std::min(around.top, at.second - 1), std::max(around.bottom, at.second + 1)};
    std::set<Dot> open;
    for (int x = around.left; x <= around.right; ++x)
        for (int y = around.top; y <= around.bottom; ++y)
            if (!dots.contains({x, y})) open.insert({x, y});
    while (!open.empty()) {
        std::vector<Dot> part{*open.begin()};  // the first one is outside, in the corner
        const bool outside = part[0] == Dot{around.left, around.top};
        open.erase(open.begin());
        std::map<int, int> beside;
        for (size_t i = 0; i < part.size(); ++i)
            for (const Dot& step : kBeside) {
                const Dot to = Plus(part[i], step);
                if (open.erase(to)) part.push_back(to);
                else if (const auto dot = dots.find(to); dot != dots.end()) ++beside[dot->second];
            }
        if (outside || std::ranges::none_of(part, [&](const Dot& at) { return akumas.contains(at); })) continue;
        int colour = kBlack, most = 0;
        for (const auto& [c, count] : beside)  // his suit if it's there, or skin; no outlines
            if (const int counts = (Between(c, 2, 32) ? 1000 : Between(c, 33, 46) ? 100 : 1) * count; !OneOf(c, {kBlack, 4, 5, 7, 8}) && counts > most) most = counts, colour = c;
        for (const Dot& at : part) dots[at] = colour;
    }
}

struct TuckedHead { int fighter; Box tucked, ahead; };  // in the pictures of a flip in a jump, and of its start
constexpr TuckedHead kTuckedHeads[] = {
    {kRyu, {-40, -19, -73, -56}, {-23, -1, -111, -92}}, {kKen, {-40, -17, -74, -55}, {-25, 0, -111, -93}}, {kSean, {-40, -17, -72, -56}, {-23, -1, -111, -93}}};
constexpr int kTuckedPicture = 78, kAheadPicture = 76;

Dots HeadIn(const Dots& heads, const Box& box)
{
    Dots head;
    for (const auto& [at, c] : heads)
        if (box.Has(at) && (!Between(c, 2, 32) || c == 17)) head[at] = c;
    return Biggest(head);
}

// Akuma's rope, gloves and straps as somebody else's gloves
int GloveOf(int fighter, int colour)
{
    static constexpr Pair kGlove[] = {{47, 60}, {48, 60}, {49, 56}, {50, 58}, {51, 59}, {52, 60}, {53, 60}, {54, 56}, {55, 56}, {56, 58}, {57, 58}, {58, 59}, {59, 59}, {60, 60}};
    static constexpr Pair kKens[] = {{60, 55}, {58, 57}, {59, 58}}, kSeans[] = {{60, 55}, {59, 58}};
    const int c = Swap(kGlove, colour, 56);
    return fighter == kRyu ? c : Swap(fighter == kKen ? std::span<const Pair>(kKens) : kSeans, c, c);
}

std::optional<Dots> Throw(const Dots& akumas, const Hold& how, int fighter, const Dots& heads)
{
    constexpr int kSuit = 2, kInside = 23;
    constexpr size_t kLoose = 20;
    const auto whose = std::ranges::find(kTuckedHeads, fighter, &TuckedHead::fighter);
    if (whose == std::end(kTuckedHeads)) return {};
    const auto in = [](const std::vector<Box>& boxes, const Dot& at) { return std::ranges::any_of(boxes, [&](const Box& box) { return box.Has(at); }); };
    Dots out;
    std::set<Dot> hole;
    for (const auto& [at, was] : akumas) {
        int c = was;
        const bool glove = in(how.gloves, at), sole = in(how.soles, at);
        const bool beads = c >= 33 && Inside(at, how.beads) && !(glove && c >= 53), hair = Between(c, 47, 52) && how.hair.Has(at) && !(glove && c == 52);
        if (beads || hair || (how.dark.Has(at) && OneOf(c, {1, 6, 7, 8, 9, 47, 49, 50})) || (Between(c, 47, 52) && how.fill.Has(at) && !glove)) {
            hole.insert(at);
            continue;
        }
        if (how.belt.Has(at) && c >= 38) {
            out[at] = kBlack;
            continue;
        }
        if (c < 33 && in(how.cloth, at)) continue;
        if (c >= 47) c = sole ? (OneOf(c, {51, 52, 59, 60}) ? 43 : 44) : glove ? GloveOf(fighter, c) : kBlack;
        else if (sole && c <= 1) c = 38;
        else if (c == 28) c = kInside;
        else if (c == kBelt) c = 34;
        out[at] = c;
    }
    std::set<Dot> left;
    for (const Dot& at : hole)
        if (how.fill.Has(at)) left.insert(at);
    for (Dots add; !left.empty(); add.clear()) {  // from what's beside it inwards
        for (const Dot& at : left)
            for (const Dot& step : kBeside)
                if (const auto beside = out.find(Plus(at, step)); beside != out.end() && Between(beside->second, 2, 32)) {
                    add[at] = OneOf(beside->second, {4, 5, 7, 8}) ? kSuit : beside->second;
                    break;
                }
        if (add.empty()) break;
        for (const auto& [at, c] : add) out[at] = c, left.erase(at);
    }
    DropLoose(out, kLoose);
    const auto under = Paint(out, StrokesFor(how.picture), fighter);
    Ink(out, under);
    Dots head = HeadIn(heads, how.tucked ? whose->tucked : whose->ahead);
    for (int i = 0; i < how.quarters; ++i) {
        Dots turned;
        for (const auto& [at, c] : head) turned[{at.second, -at.first}] = c;
        head = std::move(turned);
    }
    for (const auto& [at, c] : Moved(head, how.middle))
        if (const auto there = out.find(at); how.front || under.contains(at) || hole.contains(at) || there == out.end() || there->second < 33) out[at] = c;
    CloseGaps(out, akumas);
    return out;
}

// Akuma's slam at the end of the throw after the Dive Flip, with the blur of his arm. His hair, beads, rope, sandals and the longest of the torn
// cloth go; the head is the one of a flip in a jump, which is tucked in the same way.
constexpr int kFirstOfThrow = 989, kFirstSlam = 998, kLastSlam = 1001;
std::optional<Dots> Slam(const Dots& akumas, int picture, int fighter, const Dots& heads)
{
    constexpr int kSuit = 2, kEdge = 5, kInside = 23;
    struct How { Dot by; int back, left, arm; };  // how far the head moves, and where his back, the torn cloth and his arm begin
    static constexpr How kHow[] = {{{-10, 9}, -64, -41, -46}, {{-12, 8}, -65, -41, -49}, {{-8, 4}, -67, -42, -53}, {{-8, 4}, -67, -42, -53}};
    const auto found = std::ranges::find(kTuckedHeads, fighter, &TuckedHead::fighter);
    if (found == std::end(kTuckedHeads) || !Between(picture, kFirstSlam, kLastSlam)) return {};
    const How& how = kHow[picture - kFirstSlam];
    const bool blurred = picture == kFirstSlam, tail = picture >= 1000;  // the belt's end hangs clear of his hand
    Dots out;
    std::vector<Dot> hole;
    for (const auto& [at, was] : akumas) {
        const auto [x, y] = at;
        int c = was;
        if (c >= 33 && x <= -22 && y < how.arm) {
            hole.push_back(at);
            continue;
        }
        if (Between(c, 47, 52) && x < -30 && y < -40) continue;
        if (c <= 1 && x > 40) c = kInside;
        if (c < 33 && (x < how.left || y < how.back || (x < -20 && y < how.back + 2 + (-20 - x) / 3))) continue;
        if (c >= 47) {
            if (y > -17 && x > -32 && !(blurred && x < -11 && y < -6)) c = c >= 59 && y >= 2 ? 38 : OneOf(c, {59, 60}) ? 43 : 44;
            else if (x > 40) c = kInside;
            else if (x > -24 && y < -20 && !(tail && x < -19)) c = kBlack;
            else c = GloveOf(fighter, c);
        } else if (c == 28) {
            c = kInside;
        } else if (c == kBelt) {
            c = 34;
        }
        out[at] = c;
    }
    for (auto& [at, c] : out)
        if (at.second == how.back && c < 33) c = kEdge;
    for (const Dot& at : hole)  // his suit, as far as it's inside
        if (at.first >= -33 && at.second >= how.back + 3 + std::max(0, -26 - at.first) / 2) out[at] = kSuit;
    Ink(out, Paint(out, StrokesFor(picture), fighter));
    for (const auto& [at, c] : HeadIn(heads, found->tucked)) out[Plus(at, how.by)] = c;
    CloseGaps(out, akumas);
    return out;
}

// Sean's Ryuubikyaku, Dragon Smash and Tornado as Ken. By picture: which of Ken's heads, where its middle goes, where Sean's is, and whether
// it's in front of everything.
enum Head { kSide, kUp, kBackLeft, kBack, kSpinLeft, kSpinBack, kSpinRight };
struct Kens { int picture; Head head; Dot middle; Box seans; bool front; };
constexpr Kens kKens[] = {
    {473, kSide, {-7, -95}, {-18, 3, -106, -87}, true}, {474, kBackLeft, {-5, -96}, {-17, 5, -105, -88}, true}, {475, kBack, {-4, -95}, {-16, 5, -102, -88}, true},
    {476, kSide, {17, -73}, {9, 25, -83, -65}, true}, {477, kSide, {18, -76}, {9, 26, -85, -67}, true}, {478, kSide, {26, -77}, {16, 32, -83, -68}, false},
    {479, kSide, {24, -80}, {15, 29, -89, -84}, false}, {480, kSide, {24, -80}, {15, 29, -89, -84}, false}, {481, kSide, {20, -78}, {12, 28, -88, -67}, false},
    {482, kSide, {20, -78}, {12, 28, -88, -67}, false}, {483, kSide, {5, -79}, {-4, 14, -90, -70}, true}, {484, kSide, {18, -76}, {9, 25, -85, -67}, true},
    {485, kSide, {26, -78}, {16, 32, -87, -67}, false}, {486, kSide, {26, -78}, {16, 32, -87, -67}, false},
    {960, kSide, {-24, -54}, {-34, -16, -63, -42}, true}, {961, kSide, {-30, -46}, {-40, -22, -54, -36}, true}, {962, kSide, {-30, -45}, {-45, -23, -54, -35}, true},
    {963, kSide, {-35, -52}, {-46, -27, -61, -42}, true}, {964, kUp, {-30, -75}, {-42, -19, -83, -65}, true}, {965, kUp, {-13, -91}, {-25, -3, -98, -83}, true},
    {966, kUp, {-4, -99}, {-17, 7, -107, -90}, true}, {967, kSide, {-2, -104}, {-13, -7, -106, -99}, false}, {968, kBackLeft, {7, -110}, {1, 13, -116, -105}, false},
    {970, kBackLeft, {10, -109}, {5, 16, -113, -104}, false}, {971, kSide, {19, -104}, {14, 27, -112, -94}, false}, {972, kSide, {7, -105}, {-1, 14, -114, -95}, true},
    {973, kSide, {1, -105}, {-7, 10, -114, -94}, true}, {974, kSide, {1, -105}, {-7, 10, -114, -94}, true}, {975, kUp, {2, -101}, {-5, 11, -108, -92}, false},
    {976, kSide, {-11, -37}, {-20, -2, -47, -27}, true}, {977, kSide, {-13, -46}, {-21, -4, -55, -35}, true}, {978, kSide, {-13, -49}, {-22, -4, -59, -37}, true},
    {979, kSide, {-12, -71}, {-20, -3, -81, -60}, true},
    {704, kSide, {-1, -105}, {-10, 8, -113, -98}, true}, {705, kSpinLeft, {1, -105}, {-9, 11, -113, -99}, false}, {706, kSpinLeft, {1, -105}, {-9, 11, -113, -99}, false},
    {707, kSpinBack, {2, -105}, {-7, 11, -113, -99}, false}, {708, kSpinBack, {1, -104}, {-10, 14, -112, -98}, false}, {709, kSpinRight, {4, -104}, {-4, 14, -112, -97}, false},
};
struct HeadFrom { int picture; Box box; };
constexpr HeadFrom kKensHeads[] = {{261, {8, 35, -95, -76}}, {295, {23, 44, -99, -82}}, {643, {17, 37, -105, -90}}, {645, {20, 46, -103, -91}},
                                   {701, {-9, 13, -106, -93}}, {631, {-6, 18, -115, -100}}, {702, {-6, 14, -115, -99}}};

Dots SeanAsKen(const Dots& seans, const Kens& how, const Dots& heads)
{
    static constexpr Pair kColours[] = {{25, 18}, {46, 45}, {54, 55}, {58, 57}, {59, 58}, {60, 52}, {32, 38}, {42, 41}, {47, 45}};
    const int p = how.picture;
    const bool behind_foot = p == 479 || p == 480;  // only his hair shows
    Dots out;
    std::set<Dot> hole;
    for (const auto& [at, c] : seans) {
        if (how.seans.Has(at) && (OneOf(c, {1, 17, 32, 60, 52}) || Between(c, 34, 47) || (OneOf(c, {59, 8}) && p >= 960 && p != 975))) {
            const bool foot = OneOf(p, {481, 482, 485, 486}) && Between(c, 34, 37) && at.second < -80 && at.first <= (p >= 485 ? 27 : 12);
            if (!foot) {
                hole.insert(at);
                continue;
            }
        }
        out[at] = Swap(kColours, c, c);
    }
    Dots head;
    for (const auto& [at, c] : heads) {
        if (!kKensHeads[how.head].box.Has(at) || Between(c, 2, 28)) continue;
        if (how.head != kSide && how.head != kSpinRight && OneOf(c, {1, 52, 56, 57, 58, 59})) continue;
        if (how.head == kSpinBack && !Between(c, 48, 51)) continue;
        head[at] = c;
    }
    for (const auto& [at, c] : Moved(Biggest(head), how.middle)) {
        if (behind_foot && !(Between(c, 48, 51) && at.second < -83)) continue;
        if (how.front || hole.contains(at) || !out.contains(at)) out[at] = c;
    }
    for (const Dot& at : hole)  // what's left of Sean's is neck
        if (!out.contains(at) && (behind_foot || at.second > how.middle.second)) out[at] = behind_foot ? 35 : 36;
    return out;
}

// Ryu's Tatsumaki Senpukyaku as Sean.
struct Seans { int picture; Box ryus; int from; Box head; Dot middle; };
constexpr Seans kSeans[] = {{800, {-24, 10, -115, -97}, 703, {-8, 7, -113, -97}, {-1, -106}}, {801, {-13, 15, -115, -102}, 706, {-8, 11, -113, -102}, {2, -107}},
                            {802, {-4, 24, -115, -102}, 708, {-9, 10, -113, -101}, {7, -107}}, {803, {-3, 31, -114, -100}, 708, {-9, 10, -113, -101}, {8, -107}},
                            {804, {-3, 26, -114, -101}, 702, {-4, 14, -113, -99}, {9, -106}}, {805, {-9, 21, -116, -98}, 711, {-6, 10, -113, -97}, {1, -106}}};

Dots RyuAsSean(const Dots& ryus, const Seans& how, const Dots& heads)
{
    static constexpr Pair kColours[] = {{61, 56}, {62, 57}, {58, 57}, {60, 59}, {63, 59}, {53, 52}, {54, 52}, {55, 52}};
    const int p = how.picture;
    const bool seen = p == 800 || p == 805;  // his face
    Dots out;
    std::set<Dot> hole;
    for (const auto& [at, c] : ryus) {
        const auto [x, y] = at;
        const bool glove = (p == 804 && y > -103 && x >= 1) || (p == 800 && y > -99 && x > -18 && x < -9);
        if (how.ryus.Has(at) && !glove &&
            (OneOf(c, {1, 48, 49, 50, 51, 52}) || Between(c, 56, 63) || (Between(c, 34, 47) && Between(x, how.middle.first - 9, how.middle.first + 9) && (y < -103 || seen)))) {
            hole.insert(at);
            continue;
        }
        out[at] = Swap(kColours, c, c);
    }
    Dots head;
    for (const auto& [at, c] : heads)
        if (how.head.Has(at) && !Between(c, 2, 28) && c != 56 && c != 57) head[at] = c;
    for (const auto& [at, c] : Moved(Biggest(head), how.middle))
        if (hole.contains(at) || !out.contains(at) || (seen && at.second < -98)) out[at] = c;
    for (const Dot& at : hole)
        if (!out.contains(at) && std::ranges::count_if(kBeside, [&](const Dot& step) { return out.contains(Plus(at, step)) && !hole.contains(Plus(at, step)); }) > 1) out[at] = 20;
    return out;
}

const std::vector<Redrawn>& All()
{
    static const std::vector<Redrawn> all = [] {
        std::vector<Redrawn> out;
        for (const int fighter : {kRyu, kKen, kSean}) {
            for (const int picture : {982, 983, 984}) out.push_back({fighter, kAkuma, picture});
            for (int picture = kFirstOfThrow; picture <= kLastSlam; ++picture) out.push_back({fighter, kAkuma, picture});
        }
        for (const Kens& each : kKens) out.push_back({kKen, kSean, each.picture});
        for (const Seans& each : kSeans) out.push_back({kSean, kRyu, each.picture});
        return out;
    }();
    return all;
}

}  // namespace

std::span<const Redrawn> AllRedrawn() { return All(); }

int WhichRedrawn(int fighter, int from, int picture)
{
    const auto found = std::ranges::find_if(All(), [&](const Redrawn& each) { return each.fighter == fighter && each.from == from && each.picture == picture; });
    return found == All().end() ? -1 : int(found - All().begin());
}

std::optional<Picture> Redraw(const Redrawn& which, const std::function<std::span<const uint8_t>(int)>& file)
{
    constexpr int kPunchInAJump = 582;
    const auto body = Read(file(which.from), which.picture);
    if (!body) return {};
    if (which.from == kAkuma) {
        const auto hold = std::ranges::find(Holds(), which.picture, &Hold::picture);
        const bool held = hold != Holds().end(), slam = which.picture >= kFirstSlam;
        const auto heads = Read(file(which.fighter), slam || (held && hold->tucked) ? kTuckedPicture : held ? kAheadPicture : kPunchInAJump);
        const auto dots = !heads ? std::nullopt : slam ? Slam(*body, which.picture, which.fighter, *heads) : held ? Throw(*body, *hold, which.fighter, *heads) : DiveKick(*body, which.picture, which.fighter, *heads);
        return dots ? Drawn(*dots) : std::nullopt;
    }
    if (which.fighter == kKen) {
        const auto how = std::ranges::find(kKens, which.picture, &Kens::picture);
        const auto heads = how == std::end(kKens) ? std::nullopt : Read(file(kKen), kKensHeads[how->head].picture);
        return heads ? Drawn(SeanAsKen(*body, *how, *heads)) : std::nullopt;
    }
    const auto how = std::ranges::find(kSeans, which.picture, &Seans::picture);
    const auto heads = how == std::end(kSeans) ? std::nullopt : Read(file(kSean), how->from);
    return heads ? Drawn(RyuAsSean(*body, *how, *heads)) : std::nullopt;
}

void OwnBelt(Picture& picture, const Redrawn& which)
{
    const auto hold = std::ranges::find(Holds(), which.picture, &Hold::picture);
    // Around it, in the slam and in the dive kick; in the rest of the throw it's all that's black but his head.
    constexpr int kHead = 14;
    const bool held = hold != Holds().end();
    const Dot middle = held ? hold->middle : Dot{};
    const Box head = held ? Box{middle.first - kHead, middle.first + kHead, middle.second - kHead, middle.second + kHead} : kNone;
    const Box belt = held ? Box{-300, 300, -300, 300} : which.picture >= kFirstSlam ? Box{-24, 40, -56, -18} : Box{-17, 200, -87, -65};
    std::vector<Picture::Run> runs;
    for (const Picture::Run& run : picture.runs)
        for (int i = 0; i < run.width; ++i) {
            const Dot at{picture.left + run.x + i, picture.top + run.y};
            const bool its = run.colour == kBlack && belt.Has(at) && !head.Has(at);
            const auto colour = its ? uint8_t(kBelt) : run.colour;
            if (its) --picture.dots[size_t(kBlack)], ++picture.dots[size_t(kBelt)];
            if (i && runs.back().colour == colour) ++runs.back().width;
            else runs.push_back({uint16_t(run.x + i), run.y, 1, colour});
        }
    picture.runs = std::move(runs);
}

}  // namespace sf3tsoereborn::colours
