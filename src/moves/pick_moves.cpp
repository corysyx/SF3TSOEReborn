#include "moves/pick_moves.h"

#include <fstream>
#include <utility>

namespace sf3tsoereborn::moves {

namespace {
constexpr double kFresh = 0.25;  // the screen is there while it's asked at least this often
}

const char* NewMovesOf(int fighter)
{
    switch (fighter) {
    case 2: return "AIR HADOKEN, LIGHTNING";
    case 11: return "AIR HADOKEN, FIRE";
    case 12: return "HADOKEN";
    default: return nullptr;
    }
}

void PickMoves::SetFile(std::filesystem::path file)
{
    const std::lock_guard lock(mutex_);
    file_ = std::move(file);
    read_ = false;
}

void PickMoves::Read()
{
    if (std::exchange(read_, true)) return;
    off_.clear();
    std::ifstream in(file_);
    for (int fighter = 0; in >> fighter;)
        if (NewMovesOf(fighter)) off_[fighter] = true;
}

void PickMoves::Save()
{
    if (file_.empty()) return;
    std::error_code error;
    std::filesystem::create_directories(file_.parent_path(), error);
    std::ofstream out(file_, std::ios::trunc);
    for (const auto& [fighter, off] : off_)
        if (off) out << fighter << "\n";
}

void PickMoves::Sees(int player, int fighter, double now)
{
    if (player < 0 || player > 1) return;
    const std::lock_guard lock(mutex_);
    cursors_[size_t(player)] = {fighter, now};
}

bool PickMoves::Press(int user, uint16_t buttons, double now)
{
    if (user < 0 || user > 3) return false;
    const std::lock_guard lock(mutex_);
    const uint16_t before = std::exchange(held_[size_t(user)], buttons);
    // One player picking for both, one after the other, uses one controller. With two of them the first is player 1.
    std::array<bool, 2> there{};
    for (size_t i = 0; i < 2; ++i) there[i] = now - cursors_[i].seen < kFresh;
    if (!there[0] && !there[1]) return false;
    const size_t player = there[0] && there[1] ? (user == 1 ? 1 : 0) : there[1] ? 1 : 0;
    const int fighter = cursors_[player].fighter;
    if (!(buttons & kButton)) return false;
    if (!(before & kButton) && NewMovesOf(fighter)) {
        Read();
        off_[fighter] = !off_[fighter];
        Save();
    }
    return true;
}

void PickMoves::Picked(int player, int fighter)
{
    if (player < 0 || player > 1) return;
    const bool on = Wants(fighter);
    const std::lock_guard lock(mutex_);
    cursors_[size_t(player)] = {};
    latched_[size_t(player)] = {fighter, on};
}

bool PickMoves::Wants(int fighter)
{
    const std::lock_guard lock(mutex_);
    Read();
    const auto found = off_.find(fighter);
    return found == off_.end() || !found->second;
}

bool PickMoves::For(int player, int fighter)
{
    const std::lock_guard lock(mutex_);
    const Latched& it = latched_[size_t(player & 1)];
    return it.fighter != fighter || it.on;  // one that nobody picked, such as the computer's, has them
}

std::optional<PickMoves::Shown> PickMoves::Offer(int player, double now)
{
    int fighter = -1;
    {
        const std::lock_guard lock(mutex_);
        const Cursor& cursor = cursors_[size_t(player & 1)];
        if (now - cursor.seen >= kFresh || !NewMovesOf(cursor.fighter)) return {};
        fighter = cursor.fighter;
    }
    return Shown{fighter, Wants(fighter)};
}

PickMoves& ThePick()
{
    static PickMoves pick;
    return pick;
}

}  // namespace sf3tsoereborn::moves
