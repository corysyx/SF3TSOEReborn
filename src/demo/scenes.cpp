#include "demo/scenes.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

#include "moves/plates.h"

namespace sf3tsoereborn::demo {
namespace {

constexpr int kRyu = 2, kKen = 11, kSean = 12, kAkuma = 14, kChunLi = 15, kMakoto = 16;
constexpr uint32_t kFighters = 0x82F073C0, kFighterSize = 0x474;
constexpr uint32_t kFacing = 0x0A, kStage = 0x24, kState = 0x26, kMove = 0x28, kStop = 0x44, kX = 0x64, kY = 0x68, kHealth = 0x9E, kStep = 0x204, kAnimation = 0x208, kGauge = 0x3CC;
constexpr uint32_t kMost = 0x20, kStocks = 0x22;  // of a gauge
enum State { kNormal, kHurt, kThrows, kThrown, kSpecial };
constexpr int kGrabs = 24;  // how near he has to be over the other one
constexpr int kThrowsAfter = 7;  // frames from the start of the flip to that of the fireball
constexpr int kTapsAfter = 5;  // frames from the start of a kick to the tap that parries it. It lands after 8 to 12
constexpr int kEnough = 600;  // frames for the end of a scene
constexpr int kFighting = 4;  // of kStage

uint32_t Half(const uint8_t* base, uint32_t at) { return uint32_t(base[at]) << 8 | base[at + 1]; }
uint32_t Word(const uint8_t* base, uint32_t at) { return Half(base, at) << 16 | Half(base, at + 2); }
void PutHalf(uint8_t* base, uint32_t at, uint32_t value) { base[at] = uint8_t(value >> 8), base[at + 1] = uint8_t(value); }

// Chun-Li's Houyoku-Sen: the steps of its animation at which a kick lands. The same in every fight, as they are the game's own data.
constexpr int kHouyokuSen = 20, kHouyokuAnimation = 50, kBeforeFirst = 66;
constexpr int kKicks[] = {72, 84, 96, 108, 120, 132, 144, 156, 198, 210, 222, 234, 246, 258, 270, 282, 360};

}  // namespace

struct Director::Now {
    int state, move, stop, x, y, health, step, animation;
    bool fights, faces_right;
    uint16_t Forward() const { return faces_right ? kRight : kLeft; }
    uint16_t Back() const { return faces_right ? kLeft : kRight; }
    bool Free() const { return state == kNormal && stop == 0 && y == 0; }
};

Scene SceneFrom(std::string_view number)
{
    return number.size() == 1 && number[0] >= '1' && number[0] <= '8' ? Scene(number[0] - '0') : Scene::kNone;
}

const std::array<Role, 2>& CastOf(Scene scene)
{
    static constexpr std::array<Role, 2> kCasts[] = {
        {{{kRyu, 0, 160, 0}, {kKen, 2, 160, 0}}},
        {{{kKen, 2, 6, 0}, {kChunLi, 1, 24, 0}}},
        {{{kRyu, 0, 160, moves::kDiveFlip}, {kKen, 2, 160, 0}}},
        {{{kKen, 2, 160, moves::kDiveFlip}, {kRyu, 0, 160, 0}}},
        {{{kSean, 2, 160, moves::kDiveFlip}, {kRyu, 0, 160, 0}}},
        // Life for a K.O. on the last hit. They take 83 from Akuma, 63 from Ken, and the new one 90 from Akuma, a little less when he is low
        {{{kKen, 0, 160, moves::kShinShoryuken}, {kAkuma, 0, 74, 0}}},
        {{{kSean, 0, 160, moves::kShinShoryuken}, {kKen, 0, 56, 0}}},
        {{{kAkuma, 0, 160, moves::kShinShoryuken}, {kKen, 0, 56, 0}}},
        {{{kSean, 0, 160, moves::kShinSmash}, {kAkuma, 0, 82, 0}}},
    };
    return kCasts[size_t(scene)];
}

int StageOf(Scene scene)
{
    constexpr int kStages[] = {kRyu, kChunLi, kRyu, kKen, kSean, kKen, kSean, kAkuma, kMakoto};
    return kStages[size_t(scene)];
}

Pads Picker::Step(uint8_t* base)
{
    // Of each player: who's picked goes in steps (0 start, 2 fighter, 3 waiting, 4 Super Art, 5 ready); see pick_look_hook.cpp
    constexpr uint32_t kStepOf = 0x83436520, kRowOf = 0x83436202, kColumnOf = 0x834350D6, kWho = 0x834353C0, kArtRowOf = 0x834357FC, kHumanOf = 0x82F073C3;
    constexpr uint32_t kRows = 3, kColumns = 8, kPicksFighter = 2, kPicksArt = 4, kEvery = 24;
    Pads pads{};
    if (scene_ == Scene::kNone) return pads;
    ++frame_;
    for (uint32_t player = 0; player < 2; ++player) {
        const bool press = frame_ % kEvery == 12 * player;  // one frame long, and never both at once
        if (!base[kHumanOf + kFighterSize * player]) {  // he joins the way a second player does
            if (press) pads[player] = kStart;
            continue;
        }
        if (!base[kHumanOf + kFighterSize * (player ^ 1)]) continue;  // not before the other one is there
        const uint32_t step = base[kStepOf + 4 * player];
        const Role& role = CastOf(scene_)[player];
        if (step == kPicksFighter) {
            for (uint32_t i = 0; i < kRows * kColumns; ++i)
                if (int(base[kWho + i]) == role.fighter) {
                    base[kRowOf + player] = uint8_t(i / kColumns), base[kColumnOf + player] = uint8_t(i % kColumns);
                    if (press) pads[player] = kLP;
                    break;
                }
        } else if (step > kPicksFighter && step <= kPicksArt) {
            // The colour menu comes first and has the same two bytes for itself, with other values
            if (step == kPicksArt && Half(base, kArtRowOf + 2 * player) <= 2) PutHalf(base, kArtRowOf + 2 * player, uint32_t(role.art));
            if (press) pads[player] = kLP;
        }
    }
    return pads;
}

void Director::Press(int player, std::vector<uint16_t> buttons, int frames)
{
    auto& queue = queue_[size_t(player)];
    queue.clear();
    for (auto button = buttons.rbegin(); button != buttons.rend(); ++button) queue.insert(queue.end(), size_t(frames), *button);
}

// Walks until the two are at the right distance. True once they are.
bool Director::Come(const std::array<Now, 2>& now, int nearest, int furthest)
{
    const int apart = std::abs(now[1].x - now[0].x);
    if (apart >= nearest && apart <= furthest) return true;
    // At the edge of the stage the one can't go back any more, and then it's for the other one to
    const int walker = (since_ / 120) % 2;
    held_[size_t(walker)] = apart > furthest ? now[size_t(walker)].Forward() : now[size_t(walker)].Back();
    return false;
}

void Director::Parry(const std::array<Now, 2>& now)
{
    const Now &ken = now[0], &chun = now[1];
    const bool kicks = chun.state == kSpecial && chun.move == kHouyokuSen && chun.animation == kHouyokuAnimation;
    switch (part_) {
    case Part::kSetting:
        if (kicks) { part_ = Part::kGoing, next_ = ready_ = parried_ = 0; break; }
        if (!ken.Free() || !chun.Free()) { still_ = 0; break; }
        if (!Come(now, 168, 184)) { still_ = 0; break; }
        // They look at each other for a moment
        if (++still_ < 50 || !queue_[1].empty()) break;
        still_ = 0;
        Press(1, {kDown, uint16_t(kDown | chun.Forward()), chun.Forward(), kDown, uint16_t(kDown | chun.Forward()), uint16_t(chun.Forward() | kHK)}, 3);
        break;
    case Part::kGoing: {
        if (ken.state == kHurt || ken.state == kThrown) { part_ = Part::kOver; break; }  // the next round is another try
        if (!kicks) { part_ = Part::kEnding, since_ = 0; break; }
        // One tap for each kick, a few frames before it. The first after the flash, those that come close on each other while the last parry still holds both, the rest from the step before.
        const auto kick = std::ranges::find_if(kKicks, [&](int step) { return step > chun.step; });
        if (kick == std::end(kKicks)) { part_ = Part::kEnding, since_ = 0; break; }
        if (*kick == next_ || pressed_) break;
        const int left = std::abs(ken.stop);
        bool tap = false;
        if (chun.step == kBeforeFirst) tap = left == 0 && ready_++ >= 1;
        else if (std::ranges::find(kKicks, chun.step) != std::end(kKicks) && *kick - chun.step <= 12) tap = left > 0 && left <= 3;
        else if (*kick == 198) tap = left == 0 && chun.step >= 192;
        else if (*kick == 360) tap = left == 0 && chun.step >= 336;
        if (!tap) break;
        next_ = *kick, ++parried_;
        held_[0] = ken.Forward();
        break;
    }
    case Part::kEnding:
        if (since_ > kEnough) { part_ = Part::kWaiting; still_ = 0; break; }  // she's still up: once more from the start
        if (ken.state == kSpecial || !queue_[0].empty()) break;
        if (!ken.Free() || chun.state == kHurt || since_ % 24 > 12) break;
        Press(0, {kDown, uint16_t(kDown | ken.Forward()), ken.Forward(), kDown, uint16_t(kDown | ken.Forward()), uint16_t(ken.Forward() | kHK)}, 2);
        break;
    default: break;
    }
}

void Director::Flip(const std::array<Now, 2>& now)
{
    const Now &own = now[0], &other = now[1];
    const int apart = std::abs(other.x - own.x);
    switch (part_) {
    case Part::kSetting:
        if (!own.Free() || !other.Free()) { still_ = 0; break; }
        if (!Come(now, 196, 204)) { still_ = 0; break; }
        if (++still_ < 50) break;
        still_ = 0, since_ = 0, part_ = Part::kGoing;
        Press(0, {own.Forward(), kDown, uint16_t(kDown | own.Forward() | kHK)}, 3);
        break;
    case Part::kGoing:
        // The fireball goes under him. Begun any earlier, it would catch his legs on the way up
        if (since_ == kThrowsAfter) Press(1, {kDown, uint16_t(kDown | other.Forward()), uint16_t(other.Forward() | kLP)}, 3);
        if (own.state == kHurt && since_ < 100) break;
        if (own.state == kThrows || other.state == kThrown || since_ > 100) { part_ = Part::kEnding; break; }
        // On the way down, right over him
        if (own.state == kSpecial && own.y > 0 && own.y < ready_ && apart < kGrabs && !pressed_) held_[0] = kLP | kLK;
        ready_ = own.y;
        break;
    case Part::kEnding:
        if (own.Free() && other.Free()) part_ = Part::kSetting, still_ = since_ = ready_ = 0;
        break;
    default: break;
    }
}

// He parries a kick, and then comes a Super Art that he has from somebody else
void Director::Lent(const std::array<Now, 2>& now)
{
    const Now &own = now[0], &other = now[1];
    switch (part_) {
    case Part::kSetting:
        if (!own.Free() || !other.Free()) { still_ = 0; break; }
        if (!Come(now, 90, 98)) { still_ = 0; break; }
        if (++still_ < 40) break;
        still_ = since_ = next_ = parried_ = 0, part_ = Part::kGoing;
        Press(1, {kHK}, 3);
        break;
    case Part::kGoing: {
        if (since_ == kTapsAfter) held_[0] = own.Forward();
        if (since_ > 60 || own.state == kHurt) { part_ = Part::kOver; break; }
        constexpr int kParries = 31, kParriesAgain = 32;  // his move while he does
        if (own.state != kNormal || (own.move != kParries && own.move != kParriesAgain)) break;
        ++parried_, part_ = Part::kEnding, since_ = 0;
        const Role& role = CastOf(scene_)[0];
        moves::Custom custom;
        for (const auto& move : moves::MovesOf(role.fighter)) {
            if (move.choice != role.added || move.kind != moves::Move::kSuper) continue;
            custom.used = true, moves::Toggle(role.fighter, custom, move);
            const moves::Input input = moves::InputOf(role.fighter, custom, move);
            const uint16_t to = input.motion == moves::kDoubleBack ? own.Back() : own.Forward(), button = input.kick ? kHK : kHP;
            Press(0, {kDown, uint16_t(kDown | to), to, kDown, uint16_t(kDown | to), uint16_t(to | button)}, 2);
        }
        break;
    }
    case Part::kEnding:
        if (since_ > 60 && own.Free() && other.Free()) part_ = Part::kOver;  // still up: once more
        break;
    default: break;
    }
}

Pads Director::Step(uint8_t* base)
{
    if (scene_ == Scene::kNone) return {};
    std::array<Now, 2> now;
    for (size_t i = 0; i < 2; ++i) {
        const uint32_t at = kFighters + kFighterSize * uint32_t(i);
        const auto half = [&](uint32_t place) { return int(int16_t(Half(base, at + place))); };
        now[i] = {half(kState), half(kMove), half(kStop), half(kX), half(kY), half(kHealth), half(kStep), half(kAnimation), half(kStage) == kFighting, base[at + kFacing] != 0};
        // In a scene that has started nobody else sits here. A fight with other fighters isn't ours
        if (int(Half(base, at + 0x39C)) != CastOf(scene_)[i].fighter) return {};
    }
    pressed_ = held_[0] != 0;
    held_ = {};
    ++since_;
    const bool alive = now[0].health > 0 && now[1].health > 0, free = alive && now[0].Free() && now[1].Free() && now[0].fights && now[1].fights;
    if (!alive) part_ = Part::kOver, queue_ = {}, still_ = 0, knocked_out_ = true;
    if (part_ == Part::kOver) {
        // After a K.O. the next round, or else another try once both are up again
        still_ = free ? still_ + 1 : 0;
        if (still_ < (knocked_out_ ? 1 : 60)) return {};
        part_ = Part::kWaiting, still_ = 0, knocked_out_ = false;
    }
    if (part_ == Part::kWaiting) {
        // The bars and gauges as the scene wants them, until it starts
        for (size_t i = 0; i < 2 && alive; ++i) {
            const uint32_t at = kFighters + kFighterSize * uint32_t(i), gauge = Word(base, at + kGauge);
            if (gauge) PutHalf(base, gauge + kStocks, Half(base, gauge + kMost));
            if (now[i].health > CastOf(scene_)[i].health) PutHalf(base, at + kHealth, uint32_t(CastOf(scene_)[i].health));
        }
        still_ = free ? still_ + 1 : 0;
        if (still_ >= 30) part_ = Part::kSetting, still_ = since_ = ready_ = next_ = 0;
        return {};
    }
    if (scene_ == Scene::kParry) Parry(now);
    else if (scene_ >= Scene::kShinKen) Lent(now);
    else Flip(now);
    for (size_t i = 0; i < 2; ++i)
        if (!queue_[i].empty()) held_[i] = queue_[i].back(), queue_[i].pop_back();
    return held_;
}

}  // namespace sf3tsoereborn::demo
