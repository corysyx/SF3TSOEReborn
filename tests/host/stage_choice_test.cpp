#include <algorithm>
#include <bit>
#include <cctype>
#include <cmath>
#include <map>
#include <random>
#include <set>
#include <span>
#include <string>

#include "check.h"
#include "menu/red_moon.h"
#include "menu/stage_choice.h"
#include "menu/stage_plate.h"
#if __has_include("menu/old_stages_list.h")
#include "menu/old_stages_list.h"
#endif

using namespace sf3tsoereborn::menu;

namespace {

// The game's own step (0x8223D008 and 0x8223CF60), as it came out when its code was run: from RANDOM to 0 or 19, and leaving out 17
uint8_t GamesStep(uint8_t now, bool right)
{
    if (now == kRandomStage) return right ? 0 : 19;
    if (right) return now == 19 ? kRandomStage : now == 16 ? 18 : uint8_t(now + 1);
    return now == 0 ? kRandomStage : now == 18 ? 16 : uint8_t(now - 1);
}
uint8_t Step(uint8_t now, bool right, uint64_t there)
{
    return StepAfter(now, right, GamesStep(StepBefore(now, right, there).before, right), there);
}
uint8_t Kept(std::string_view id) { return KeepOldStage(NumberOf(id).value()); }

void Numbers()
{
    // They go between PCs of the same version and later ones: these may never change.
    CHECK(NumberOf("ng-new-york-alley") == 0 && NumberOf("ng-burning-ruins") == 17 && NumberOf("2i-new-york-roof") == 18 && NumberOf("san-francisco") == 19 &&
          NumberOf("2i-fuji-retreat") == 32 && NumberOf(kRedMoon) == 33 && !NumberOf("") && !NumberOf("mars"));
#if __has_include("menu/old_stages_list.h")
    // The list of what can be made has the same ones, and the page has letters for all of their names.
    for (const OldStage& stage : OldStages()) {
        CHECK(NumberOf(stage.id) == stage.number && stage.number != 33 && GamesStageFor(stage.number) == kPlaceOfOldStages);
        for (const std::string_view line : stage.lines) CHECK(CanWrite(line));
    }
#endif
    CHECK(StageBits({}) == 0 && StageBits({{"san-francisco", {}}, {"mars", {}}, {"2i-fuji-retreat", {}}}) == 0x100080000);
    CHECK(!IsOldStage(kRandomStage) && !IsOldStage(kPlaceOfOldStages) && IsOldStage(KeepOldStage(0)) && IsOldStage(KeepOldStage(62)) && KeepOldStage(62) < 0x80 && !IsOldStage(0xFF));
}

void AroundThePage()
{
    const uint64_t there = StageBits({{"ng-hot-spring", {}}, {"san-francisco", {}}, {"2i-sao-paulo", {}}});
    std::vector<uint8_t> right{kRandomStage}, left{kRandomStage};
    for (int i = 0; i < 23; ++i) right.push_back(Step(right.back(), true, there)), left.push_back(Step(left.back(), false, there));
    const std::vector<uint8_t> wanted{20, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 18, 19, Kept("san-francisco"), Kept("2i-sao-paulo"), Kept("ng-hot-spring"), 20};
    CHECK(right == wanted);
    std::ranges::reverse(left);
    CHECK(left == wanted);

    // Without any it's the game's page, and one that's gone from the list leads to RANDOM.
    for (const bool way : {false, true}) {
        for (uint8_t now = 0; now <= 20; ++now)
            if (now != 17) CHECK(Step(now, way, 0) == GamesStep(now, way) && StepBefore(now, way, 0).before == now);
        CHECK(Step(Kept("2i-london"), way, there) == kRandomStage);
        CHECK(StepBefore(Kept("2i-london"), way, 0).before == kRandomStage);
    }
}

// Everybody has it, right after the game's own, also without a single old stage.
void TheRedMoon()
{
    const auto alone = WithRedMoon({});
    CHECK(alone.size() == 1 && alone[0].id == kRedMoon && GamesStageFor(*NumberOf(kRedMoon)) == 14 && GamesStageFor(0) == 13);
    for (const std::string& line : alone[0].plate) CHECK(CanWrite(line) && line.size() <= 26);
    const uint64_t there = StageBits(alone);
    CHECK(there == uint64_t{1} << 33);
    CHECK(Step(19, true, there) == Kept(kRedMoon) && Step(Kept(kRedMoon), true, there) == kRandomStage && Step(kRandomStage, false, there) == Kept(kRedMoon) &&
          Step(Kept(kRedMoon), false, there) == 19);
    const uint64_t more = StageBits(WithRedMoon({{"ng-hot-spring", {}}, {"san-francisco", {}}}));
    CHECK(Step(19, true, more) == Kept(kRedMoon) && Step(Kept(kRedMoon), true, more) == Kept("san-francisco"));
}

void Red()
{
    const auto made = [](size_t row, size_t place, unsigned red, unsigned green, unsigned blue) {
        std::vector<uint8_t> colours(kAkumasColours);
        const unsigned colour = 0x8000 | red << 10 | green << 5 | blue;
        const size_t at = 2 * (64 * row + place);
        colours[at] = uint8_t(colour), colours[at + 1] = uint8_t(colour >> 8);
        MakeRed(colours);
        const unsigned now = colours[at] | unsigned(colours[at + 1]) << 8;
        CHECK(now & 0x8000);
        return std::array<unsigned, 3>{now >> 10 & 31, now >> 5 & 31, now & 31};
    };
    for (const auto& [row, place] : {std::pair<size_t, size_t>{0, 20}, {0, 40}, {0, 55}, {5, 30}, {13, 30}}) {
        const auto light = made(row, place, 8, 20, 12), dark = made(row, place, 4, 10, 6);
        CHECK(light[0] > light[1] && light[0] > light[2] && light[0] > dark[0]);  // green becomes red, and what was lighter stays lighter
    }
    CHECK(made(0, 20, 0, 0, 0)[0] > 0 && made(5, 30, 0, 0, 0)[0] == 0);              // only the moon's sky isn't black
    CHECK(made(12, 30, 25, 14, 2) == (std::array<unsigned, 3>{25, 14, 2}));          // the lantern
    CHECK(made(0, 60, 20, 8, 8)[0] > 20 && made(5, 0, 1, 2, 3) == (std::array<unsigned, 3>{1, 2, 3}));  // a bib; and what isn't there
    std::vector<uint8_t> other(kAkumasColours + 2, 0x55);
    MakeRed(other);
    CHECK(std::ranges::all_of(other, [](uint8_t byte) { return byte == 0x55; }));
}

// Two PCs with other stages, each with its own list of what both have. One learns some buttons late, winds back to the frame and plays on.
void Online()
{
    std::mt19937 random(7);
    const uint64_t first = 0x1F0F0F0F1, second = 0x0FF00FF0F, there = first & second;
    for (int round = 0; round < 200; ++round) {
        uint8_t here = kRandomStage, saved = kRandomStage, friends = kRandomStage;
        std::vector<int> late;
        for (int frame = 0; frame < 300; ++frame) {
            const int pressed = int(random() % 3);  // 0 nothing, 1 left, 2 right
            if (pressed) here = Step(here, pressed == 2, first & second);
            // The friend goes by a guess, "nothing", until the real buttons are there
            late.push_back(pressed);
            if (random() % 5 == 0) {
                friends = saved;
                for (const int one : late)
                    if (one) friends = Step(friends, one == 2, second & first);
                saved = friends;
                late.clear();
                CHECK(friends == here);
            }
            CHECK(!IsOldStage(here) || (there >> OldStageOf(here) & 1));  // never one that somebody doesn't have
        }
    }
}

// RANDOM: the game's 19 and ours are one list, each as likely as any other, and never one that isn't on the page.
void Random()
{
    const uint64_t there = StageBits(WithRedMoon({{"ng-hot-spring", {}}, {"san-francisco", {}}, {"2i-sao-paulo", {}}}));
    // Every number in turn: each of the 23 comes exactly as often, and 17, which is no stage, never
    std::map<uint8_t, int> times;
    for (uint32_t number = 0; number < 23 * 100; ++number) ++times[DrawStage(number, there)];
    CHECK(times.size() == 23 && !times.contains(kNoStage) && !times.contains(kRandomStage));
    for (const auto& [stage, often] : times) CHECK(often == 100 && (stage < kGamesStages || (IsOldStage(stage) && (there >> OldStageOf(stage) & 1))));
    for (const std::string_view id : {kRedMoon, std::string_view("ng-hot-spring"), std::string_view("san-francisco"), std::string_view("2i-sao-paulo")}) CHECK(times.contains(Kept(id)));
    // In the page's order: the game's, then ours
    CHECK(DrawStage(0, there) == 0 && DrawStage(16, there) == 16 && DrawStage(17, there) == 18 && DrawStage(18, there) == 19 && DrawStage(19, there) == Kept(kRedMoon) &&
          DrawStage(22, there) == Kept("ng-hot-spring") && DrawStage(23, there) == 0);
    // Any numbers, as the games draw them online (up to 0x7FFFFFFF): about as often
    std::mt19937 random(11);
    times.clear();
    for (int i = 0; i < 23 * 2000; ++i) ++times[DrawStage(uint32_t(random()) >> 1, there)];
    CHECK(times.size() == 23);
    for (const auto& [stage, often] : times) CHECK(often > 1750 && often < 2250);
    // With nothing of ours it's the game's 19, each as often: the game itself has 18 twice
    times.clear();
    for (uint32_t number = 0; number < 19 * 7; ++number) ++times[DrawStage(number, 0)];
    CHECK(times.size() == 19 && std::ranges::all_of(times, [](const auto& one) { return one.second == 7 && one.first < kGamesStages && one.first != kNoStage; }));

    // Not the same stage twice in a row, and the others stay as likely as each other
    for (const uint8_t last : {uint8_t(0), uint8_t(18), Kept(kRedMoon), Kept("ng-hot-spring")}) {
        times.clear();
        for (uint32_t number = 0; number < 22 * 50; ++number) ++times[DrawStage(number, there, last)];
        CHECK(times.size() == 22 && !times.contains(last) && std::ranges::all_of(times, [](const auto& one) { return one.second == 50; }));
    }
    uint8_t before = kRandomStage;
    for (int i = 0; i < 5000; ++i) {
        const uint8_t now = DrawStage(uint32_t(random()), there, before == kRandomStage ? std::nullopt : std::optional(before));
        CHECK(now != before);
        before = now;
    }
    // What came last isn't on the page any more, or was never a stage: it's any of them
    times.clear();
    for (uint32_t number = 0; number < 23; ++number) ++times[DrawStage(number, there, Kept("2i-london"))];
    CHECK(times.size() == 23 && DrawStage(5, there, kNoStage) == 5 && DrawStage(5, there, kRandomStage) == 5);

    // Two PCs with other stages: both say what they have as they connect, and both draw from what both have, with the number that both games made.
    const uint64_t first = 0x3F0F0F0F1, second = 0x2FF00FF0F, both = first & second;
    std::set<uint8_t> seen;
    for (int i = 0; i < 20000; ++i) {
        const uint32_t number = uint32_t(random()) >> 1;
        const uint8_t here = DrawStage(number, first & second), friends = DrawStage(number, second & first);
        CHECK(here == friends && here != kNoStage && (here < kGamesStages || (IsOldStage(here) && (both >> OldStageOf(here) & 1))));
        seen.insert(here);
    }
    CHECK(int(seen.size()) == 19 + std::popcount(both));  // and all of those do come
}

void Plates()
{
    CHECK(PlatePieces({}).empty() && PlatePieces({"", "...", ""}).empty());
    CHECK(CanWrite("SAO PAULO STREET 0 1 2 5 8 -") && !CanWrite("NO. 7") && !CanWrite("small"));
    const auto edges = [](const std::vector<PlatePiece>& pieces) {
        float left = 1e6f, right = -1e6f;
        for (const PlatePiece& piece : pieces) {
            CHECK(piece.x >= 0 && piece.y >= 0 && piece.x + piece.wide <= 1200 && piece.y + piece.high <= 1800 && piece.wide > 0 && piece.high > 0 && piece.size > 0);
            left = std::min(left, piece.left), right = std::max(right, piece.left + float(piece.wide) * piece.size);
        }
        return std::pair(left, right);
    };
    // The game's MEXICO, ORMECA RUINS, URIEN STAGE: each letter within a few dots of where the game has it
    const auto mexico = PlatePieces({"MEXICO", "ORMECA RUINS", "URIEN STAGE"});
    CHECK(mexico.size() == 6 + 11 + 10);
    constexpr int kOrmeca[] = {119, 148, 177, 211, 235, 256, 307, 336, 365, 383, 411};
    for (size_t i = 0; i < 11 && mexico.size() == 27; ++i) {
        const PlatePiece& letter = mexico[6 + i];
        CHECK(letter.top == 62 && letter.size == 1 && letter.left == std::round(letter.left) && std::abs(letter.left + 4 - float(kOrmeca[i])) <= 8);
    }
    // A T is put together from three, and a V made from the small one
    CHECK(PlatePieces({"T", "", ""}).size() == 4 && PlatePieces({"V", "", ""}).front().size > 1.5f && PlatePieces({"", "TV", ""}).size() == 2);
    // The middle is always about the same, and the longest names stay inside the box
    for (const char* name : {"USA", "UNKNOWN PLACE", "MEDITERRANEAN SEA", "A VERY LONG NAME OF A COUNTRY THAT NOBODY KNOWS"}) {
        const auto [left, right] = edges(PlatePieces({name, name, name}));
        CHECK(std::abs((left + right) / 2 - 276) < 6 && right - left <= kPlateWidest + 10);
    }
    for (const char* name : {"MEDITERRANEAN SEA", "VILLAGE BELOW FUJI"})
        for (const PlatePiece& piece : PlatePieces({name, "", ""})) CHECK(piece.size == 1 || piece.size > 1.5f);
}

}  // namespace

// What a player reads of each old stage, and the song that it has: checked against the player's own Double Impact disc on 2027-01-01.
void NamesAndSongs()
{
#if __has_include("menu/old_stages_list.h")
    const auto all = OldStages();
    CHECK(all.size() == 33);
    // The place as the disc's own STAGE SELECT has it, in the order of the fighters' numbers, and the song's number in the disc's list of the
    // stages' songs (0x8C1566CC in New Generation's program, 0x8C1C6F58 in 2nd Impact's). Number 6 of New Generation is the fair, which no
    // fighter has: the list has Gill's song there.
    struct Home { const char* fighter; const char* city; int song; };
    constexpr Home kFirst[] = {{"Gill", "MEDITERRANEAN SEA", 0x13}, {"Alex", "NEW YORK", 0x0B}, {"Ryu", "TOKYO", 0x0C}, {"Yun", "HONG KONG", 0x0D}, {"Dudley", "LONDON", 0x0E},
                               {"Necro", "MOSCOW", 0x0F}, {"No fighter", "", 0x13}, {"Ibuki", "KYOTO", 0x10}, {"Elena", "NAIROBI", 0x11}, {"Oro", "AMAZON", 0x12},
                               {"Yang", "HONG KONG", 0x0D}, {"Ken", "TOKYO", 0x0C}, {"Sean", "NEW YORK", 0x1D}};
    constexpr Home kSecond[] = {{"Gill", "HIDDEN SHRINE", 0x13}, {"Alex", "NEW YORK", 0x0B}, {"Ryu", "TOKYO", 0x0C}, {"Yun", "HONG KONG", 0x0D}, {"Dudley", "LONDON", 0x0E},
                                {"Necro", "MOSCOW", 0x0F}, {"Hugo", "MUNICH", 0x20}, {"Ibuki", "KYOTO", 0x10}, {"Elena", "NAIROBI", 0x11}, {"Oro", "AMAZON", 0x12},
                                {"Yang", "HONG KONG", 0x22}, {"Ken", "SAN FRANCISCO", 0x21}, {"Sean", "SAO PAULO", 0x1D}, {"Urien", "EGYPT", 0x23}, {"Akuma", "MT FUJI", 0x24}};
    // Which file of the packs is which of the disc's songs: by their sound (docs/old-stages.md)
    const std::map<int, std::string> files{{0x0B, "NYC_A"}, {0x0C, "SHI_A"}, {0x0D, "HON_A"}, {0x0E, "LON_A"}, {0x0F, "ROS_A"}, {0x10, "KYO_A"}, {0x11, "AFR_A"}, {0x12, "BRA_B"},
                                           {0x13, "GRE_A"}, {0x1D, "BRA_A"}, {0x20, "GEM_A"}, {0x21, "NYC_B"}, {0x22, "HON_B"}, {0x23, "MEX_A"}, {0x24, "YAM_A"}};
    const std::map<std::string_view, std::string_view> countries{{"NEW YORK", "AMERICA"}, {"SAN FRANCISCO", "AMERICA"}, {"TOKYO", "JAPAN"}, {"KYOTO", "JAPAN"}, {"MT FUJI", "JAPAN"},
                                                                  {"HONG KONG", "HONG KONG"}, {"LONDON", "ENGLAND"}, {"MOSCOW", "RUSSIA"}, {"MUNICH", "GERMANY"}, {"NAIROBI", "KENYA"},
                                                                  {"AMAZON", "AMAZON"}, {"SAO PAULO", "BRAZIL"}, {"EGYPT", "EGYPT"}, {"MEDITERRANEAN SEA", "MEDITERRANEAN SEA"},
                                                                  {"HIDDEN SHRINE", "EGYPT"}, {"", "GERMANY"}};
    std::set<std::string_view> fighters_seen[3];
    for (const OldStage& stage : all) {
        CHECK(stage.game == 1 || stage.game == 2);
        const std::span<const Home> homes = stage.game == 1 ? std::span<const Home>(kFirst) : kSecond;
        const auto home = std::ranges::find(homes, stage.fighter, [](const Home& one) { return std::string_view(one.fighter); });
        CHECK(home != homes.end());
        if (home == homes.end()) continue;
        fighters_seen[stage.game].insert(stage.fighter);
        // The song: the one that the disc's program starts on that fighter's stage, from the pack of the stage's own game
        CHECK(SongOfStage(stage.game, stage.fighter) == (stage.game == 1 ? "DLC_MP_01_" : "DLC_MP_02_") + files.at(home->song));
        // The first line: the country of the disc's place, or that place itself where it names no town. That Gill's hidden shrine is in Egypt is
        // ours, from its look (an obelisk and sphinxes); the disc doesn't say where it is.
        CHECK(stage.lines[0] == countries.at(home->city));
        // The third: whose it is, and which game's. "NEW GENERATION" alone for the fair
        const std::string game = stage.game == 1 ? "NEW GENERATION" : "2ND IMPACT";
        std::string who(stage.fighter);
        for (char& c : who) c = char(std::toupper(static_cast<unsigned char>(c)));
        CHECK(stage.lines[2] == (stage.fighter == "No fighter" ? game : who + " " + game));
        CHECK(stage.id.starts_with(stage.game == 1 ? "ng-" : "2i-") || stage.id == "san-francisco");
        // The second line is the name, in the plate's letters: "Mt. Fuji Retreat" is "MT FUJI RETREAT", and São Paulo has no ã there
        std::string plain;
        for (const char c : stage.name) {
            if (static_cast<unsigned char>(c) == 0xC3) continue;                   // the first byte of ã
            if (static_cast<unsigned char>(c) == 0xA3) plain += 'A';               // and its second
            else if (c != '.' && c != ',') plain += char(std::toupper(static_cast<unsigned char>(c)));
        }
        CHECK(stage.lines[1] == plain);
        // Nothing is made smaller to fit, and nothing is left out: every line is as large as the game's own (the numbers are 0.92 of that)
        for (size_t line = 0; line < 3; ++line) {
            PlateLines alone;
            alone[line] = std::string(stage.lines[line]);
            const auto pieces = PlatePieces(alone);
            CHECK(pieces.size() >= size_t(std::ranges::count_if(stage.lines[line], [](char c) { return c != ' '; })));
            for (const PlatePiece& piece : pieces) CHECK(piece.size == 1 || (line > 0 && std::fabs(piece.size - 0.92f) < 0.001f));
        }
    }
    // Every fighter of each game has a stage, and New Generation's fair is there
    CHECK(fighters_seen[1].size() == std::size(kFirst) && fighters_seen[2].size() == std::size(kSecond));
    CHECK(SongOfStage(1, "Hugo").empty() && SongOfStage(2, "No fighter").empty() && SongOfStage(3, "Ryu").empty() && SongOfStage(1, "Nobody").empty());

    // No two stages read the same on the page. The same place in both games has the same name on purpose (these three and no others), and the
    // third line says which game it is; within one game no name comes twice, so the Music menu's tabs have each name once.
    std::set<std::string_view> same_place;
    for (const OldStage& one : all)
        for (const OldStage& other : all) {
            if (&one == &other) continue;
            CHECK(one.lines != other.lines && one.id != other.id && (one.game != other.game || one.name != other.name));
            if (one.lines[1] != other.lines[1]) continue;
            CHECK(one.game != other.game && one.lines[0] == other.lines[0]);
            same_place.insert(one.lines[1]);
        }
    CHECK(same_place == std::set<std::string_view>{"TRAMWAY STOP", "ANTIQUE SHOP", "OKTOBERFEST"});
    // None has a name of the game's own 19 stages, nor the red moon's
    for (const OldStage& stage : all)
        for (const char* games : {"GILL STAGE", "MAIN STREET", "CLUB METRO", "SUBWAY STATION", "SUZAKU CASTLE ROOFTOP", "KOUSYU STREET", "THE DOJO OF RINDO-KAN", "MOSQUE", "SHOPPING DISTRICT",
                                  "SANTOS HARBOR", "SAVANNA", "ORMECA RUINS", "A ROAD IN KYOTO", "CHINESE RESTAURANT", "HOME SWEET HOME", "RED MOON"})
            CHECK(stage.lines[1] != games);

    // Another place from round 2 on, as the disc's table of places by rounds has it (0x8C18A804). Each is a stage of the same game, and one that is
    // picked by itself is in the list too.
    for (const RoundPlaces& places : AllRoundPlaces()) {
        CHECK(places.shown[0] == places.id && NumberOf(places.id));
        for (const std::string_view shown : places.shown) CHECK(shown.substr(0, 3) == places.id.substr(0, 3) && (NumberOf(shown) || shown == "2i-waterfall-at-night"));
    }
    const auto rounds = [](std::string_view id) {
        const auto all_places = AllRoundPlaces();
        const auto found = std::ranges::find(all_places, id, &RoundPlaces::id);
        return found == all_places.end() ? std::string() : std::string(found->shown[1]) + " " + std::string(found->shown[2]);
    };
    CHECK(rounds("ng-ryu-village") == "ng-hot-spring ng-hot-spring" && rounds("ng-hot-spring") == "ng-ryu-village ng-ryu-village");
    CHECK(rounds("ng-hong-kong-street") == "ng-antique-shop ng-antique-shop" && rounds("ng-antique-shop") == "ng-hong-kong-street ng-hong-kong-street");
    CHECK(rounds("ng-london-night") == "ng-london-dusk ng-london-dusk" && rounds("ng-ninja-village-day") == "ng-ninja-village-dusk ng-ninja-village-night");
    CHECK(rounds("ng-hanging-bridge") == "ng-waterfall ng-waterfall" && rounds("ng-london-dusk").empty() && rounds("ng-waterfall").empty());
#endif
}

int main()
{
    Numbers();
    NamesAndSongs();
    AroundThePage();
    TheRedMoon();
    Red();
    Online();
    Random();
    Plates();
    if (!g_failed) std::printf("ok\n");
    return g_failed ? 1 : 0;
}
