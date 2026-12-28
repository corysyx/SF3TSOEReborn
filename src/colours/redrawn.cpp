#include "colours/redrawn.h"

#include <algorithm>
#include <climits>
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
        for (const int fighter : {kRyu, kKen, kSean})
            for (const int picture : {982, 983, 984}) out.push_back({fighter, kAkuma, picture});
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
        const auto heads = Read(file(which.fighter), kPunchInAJump);
        const auto dots = heads ? DiveKick(*body, which.picture, which.fighter, *heads) : std::nullopt;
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

void OwnBelt(Picture& picture)
{
    constexpr int kTop = -87, kBottom = -65, kLeft = -17;  // of the dive kick, around the belt
    for (Picture::Run& run : picture.runs) {
        const int y = picture.top + run.y;
        if (run.colour != kBlack || y < kTop || y > kBottom || picture.left + run.x < kLeft) continue;
        run.colour = uint8_t(kBelt);
        picture.dots[size_t(kBlack)] -= run.width, picture.dots[size_t(kBelt)] += run.width;
    }
}

}  // namespace sf3tsoereborn::colours
