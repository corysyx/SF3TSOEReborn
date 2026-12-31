#include "menu/old_stages_moving.h"

#include <vector>

namespace sf3tsoereborn::menu {

std::span<const MovingStage> MovingStages()
{
    static const std::vector<MovingStage> all = [] {
        std::vector<MovingStage> both(FirstMovingStages().begin(), FirstMovingStages().end());
        both.insert(both.end(), SecondMovingStages().begin(), SecondMovingStages().end());
        return both;
    }();
    return all;
}

}  // namespace sf3tsoereborn::menu
