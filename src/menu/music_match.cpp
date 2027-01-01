#include "menu/music_match.h"

#include <algorithm>

namespace sf3tsoereborn::menu {

std::optional<int> MineOf(const MatchFacts& facts)
{
    const auto side = [](int value) { return value == 0 || value == 1; };
    if (facts.mode == kOnlineMode) return facts.own && side(*facts.own) ? facts.own : std::nullopt;
    // The game keeps both, and they're never the same side.
    if (facts.mode == kArcadeMode && !facts.two && side(facts.human) && facts.computer == 1 - facts.human) return facts.human;
    return {};
}

MatchMusic MusicOf(const MatchFacts& facts, int place, std::string_view key, int like)
{
    const bool training = facts.mode == kTrainingMode || facts.mode == kParryTrainingMode;
    return {place, std::string(key), like, training, ThemesOf(facts.first, facts.second, MineOf(facts))};
}

Plan MatchPlan(const MusicPacksSongs& packs, const SongList& library, const MusicChoice& choice, const MusicOptions& options,
               const MatchMusic& match)
{
    if (match.training)
        if (Plan plan = PlanOf(packs, library, choice, options, kTrainingMusic); !plan.songs.empty()) return plan;
    // Both have a theme that can be heard: mine, or with the player's option the other one's. Two on one PC: player 1's, or player 2's.
    std::vector<std::string> fighters = match.fighters;
    if (options.theirs) std::ranges::reverse(fighters);
    return PlanOf(packs, library, choice, options, match.key, match.like, fighters);
}

Plan WinPlan(const MusicPacksSongs& packs, const SongList& library, const MusicChoice& choice, const MusicOptions& options)
{
    Plan plan = PlanOf(packs, library, choice, options, kWinMusic);
    plan.turns = kWinMusic;
    return plan;
}

bool NextMatch(Turns& turns, const Plan& plan)
{
    bool other = !plan.songs.empty() && turns.Next(plan.turns);
    for (const char* later : {"16", "18", kWinMusic})
        if (later != plan.turns) other |= turns.Next(later);
    return other;
}

std::vector<Song> WithWinSong(std::vector<Song> game, const MusicPacksSongs& packs, const std::vector<Song>& songs)
{
    const auto entry = std::ranges::find(game, kWinSong, &Song::id);
    if (entry == game.end() || songs.empty() || songs[0].name == entry->name) return game;
    const Song& song = songs[0];
    // As its own list has it: what's chosen for a place comes as a song that goes round (SongsOf).
    const bool once = song.kind != 1 && std::ranges::any_of(packs, [&](const auto& pack) {
        return std::ranges::any_of(pack.second, [&](const Song& listed) { return listed.name == song.name && listed.kind == 0; });
    });
    entry->name = song.name;
    entry->kind = once ? 0 : song.kind;
    entry->volume = song.volume;
    entry->first = once ? 0 : song.first;
    entry->last = once ? 0 : song.last;
    return game;  // its number and its place stay: the game goes by those
}

}  // namespace sf3tsoereborn::menu
