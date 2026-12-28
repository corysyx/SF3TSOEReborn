// Super Arts that need a full gauge: Akuma's and Gill's own, and the strong versions of two of Oro's. The game wants every stock the
// gauge can hold and spends them all. With "S.A. Stocks" on a plus that would be up to three more than the fighter normally has, so
// here they need, and spend, the fighter's normal number. The rest, and the part-filled stock, stay.
//
// It works out what to do from the fight's own memory alone, which the rollback saves, so replayed frames agree. tests/host runs it.
#pragma once

#include <cstdint>

namespace sf3tsoereborn::rules {

// How many stocks such a Super Art takes: the fighter's normal number, or the most the gauge holds if that's less.
int FullSuperStocks(const uint8_t* base, uint32_t fighter);

// Around 0x82341B98, which decides whether the gauge counts as full and empties it for the Super Arts of Akuma and Gill.
class FullSuperStep {
public:
    FullSuperStep(uint8_t* base, uint32_t fighter);
    ~FullSuperStep();
    FullSuperStep(const FullSuperStep&) = delete;
    FullSuperStep& operator=(const FullSuperStep&) = delete;

private:
    uint8_t* base_;
    uint32_t gauge_ = 0;  // 0: nothing to change
    int need_ = 0, most_ = 0, stocks_ = 0;
    uint32_t filled_ = 0;
};

// Around 0x82342010, which spends the stocks of all other Super Arts, and every one of them for Oro's strong versions.
class SuperStep {
public:
    SuperStep(uint8_t* base, uint32_t fighter);
    ~SuperStep();
    SuperStep(const SuperStep&) = delete;
    SuperStep& operator=(const SuperStep&) = delete;

private:
    uint8_t* base_;
    uint32_t gauge_ = 0;
    int need_ = 0, stocks_ = 0;
    bool all_ = false, hidden_ = false;
};

}  // namespace sf3tsoereborn::rules
