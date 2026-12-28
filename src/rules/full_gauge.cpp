#include "rules/full_gauge.h"

#include <algorithm>

#include "rules/custom_combo.h"

namespace sf3tsoereborn::rules {
namespace {

constexpr uint32_t kPlayer = 0x08, kGauge = 0x3CC;  // of a fighter
// Of a Super Arts Gauge. kFull: 1 when it counts as full, 0xFF while such a Super Art runs.
constexpr uint32_t kFull = 0x09, kFilled = 0x18, kMost = 0x20, kStocks = 0x22, kSpendAll = 0x27;

int Half(const uint8_t* base, uint32_t at) { return int16_t(base[at] << 8 | base[at + 1]); }
uint32_t Word(const uint8_t* base, uint32_t at)
{
    return uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8 | base[at + 3];
}
void PutHalf(uint8_t* base, uint32_t at, int value)
{
    base[at] = uint8_t(value >> 8);
    base[at + 1] = uint8_t(value);
}
void PutWord(uint8_t* base, uint32_t at, uint32_t value)
{
    PutHalf(base, at, int(value >> 16));
    PutHalf(base, at + 2, int(value & 0xFFFF));
}

}  // namespace

int FullSuperStocks(const uint8_t* base, uint32_t fighter)
{
    // As 0x822C2090 fills in a gauge: 16 bytes for each fighter and Super Art, from the second table with "All Super Arts available".
    constexpr uint32_t kAllSuperArts = 0x8342FF60, kAllSuperArtsToo = 0x8342FF66, kFighter = 0x83430FBC, kSuperArt = 0x82F0153C;
    constexpr uint32_t kOwnGauge = 0x82105080, kSharedGauge = 0x82105580, kNormalStocks = 0x0A;
    constexpr uint32_t kFighterCount = 20;
    const int most = Half(base, Word(base, fighter + kGauge) + kMost);
    const uint32_t player = uint32_t(Half(base, fighter + kPlayer)) & 1, who = base[kFighter + player];
    if (who >= kFighterCount) return most;
    const uint32_t table = base[kAllSuperArts + player] || base[kAllSuperArtsToo + player] ? kSharedGauge : kOwnGauge;
    const int normal = Half(base, table + 16 * (4 * who + (base[kSuperArt + player] & 3u)) + kNormalStocks);
    return std::min(std::max(normal, 1), most);
}

FullSuperStep::FullSuperStep(uint8_t* base, uint32_t fighter) : base_(base)
{
    const uint32_t gauge = Word(base, fighter + kGauge);
    if (!gauge || ComboLeft(base, fighter)) return;  // no Super Arts during a custom combo: it spent a stock, so the gauge isn't full
    need_ = FullSuperStocks(base, fighter);
    most_ = Half(base, gauge + kMost);
    if (need_ >= most_) return;
    gauge_ = gauge;
    stocks_ = Half(base, gauge + kStocks);
    filled_ = Word(base, gauge + kFilled);
    PutHalf(base, gauge + kMost, need_);
    PutHalf(base, gauge + kStocks, std::min(stocks_, need_));
}

FullSuperStep::~FullSuperStep()
{
    if (!gauge_) return;
    PutHalf(base_, gauge_ + kMost, most_);
    const bool spent = Half(base_, gauge_ + kStocks) != std::min(stocks_, need_);
    PutHalf(base_, gauge_ + kStocks, spent ? std::max(stocks_ - need_, 0) : stocks_);
    if (spent) PutWord(base_, gauge_ + kFilled, filled_);
}

SuperStep::SuperStep(uint8_t* base, uint32_t fighter) : base_(base)
{
    const uint32_t gauge = Word(base, fighter + kGauge);
    if (!gauge) return;
    need_ = FullSuperStocks(base, fighter);
    const int most = Half(base, gauge + kMost);
    if (need_ >= most) return;
    gauge_ = gauge;
    stocks_ = Half(base, gauge + kStocks);
    all_ = base[gauge + kSpendAll] != 0;
    // A Super Art with a timer puts the part-filled stock aside, except from a full gauge, which has none.
    hidden_ = stocks_ < most && base[gauge + kFull] == 1;
    if (hidden_) base[gauge + kFull] = 0;
}

SuperStep::~SuperStep()
{
    if (!gauge_) return;
    if (hidden_ && !base_[gauge_ + kFull]) base_[gauge_ + kFull] = 1;
    if (all_ && stocks_ && !Half(base_, gauge_ + kStocks)) PutHalf(base_, gauge_ + kStocks, std::max(stocks_ - need_, 0));
}

}  // namespace sf3tsoereborn::rules
