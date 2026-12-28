// Small screens like the game's, made here.
//   tidy_screens_test [the game's screens.zip]
#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.h"
#include "colours/menu_row.h"
#include "lobby/game_font.h"
#include "menu/menu_pad.h"
#include "menu/menu_pages.h"
#include "menu/tidy_screens.h"

using namespace sf3tsoereborn::menu;
using Bytes = std::vector<uint8_t>;

namespace {

bool Has(const Bytes& data, std::string_view text)
{
    return !std::ranges::search(data, text, {}, {}, [](char c) { return uint8_t(c); }).empty();
}
// A Flash file with one part: the list of words, the steps, then init().
Bytes Screen(const std::vector<std::string>& words, const Bytes& steps)
{
    Bytes list;
    for (const auto& word : words) list.insert(list.end(), word.begin(), word.end()), list.push_back(0);
    Bytes part{0x88, uint8_t(list.size() + 2), uint8_t((list.size() + 2) >> 8), uint8_t(words.size()), 0};
    part.insert(part.end(), list.begin(), list.end());
    part.insert(part.end(), steps.begin(), steps.end());
    part.insert(part.end(), {0x96, 7, 0, 7, 0, 0, 0, 0, 8, 0, 0x3D, 0x17, 0});
    Bytes file{'G', 'F', 'X', 8, 0, 0, 0, 0, 0x08, 0, 0, 0, 0, 0, 0x3F, 0x03, uint8_t(part.size()), uint8_t(part.size() >> 8), 0, 0};
    file.insert(file.end(), part.begin(), part.end());
    file.insert(file.end(), {0, 0});
    file[4] = uint8_t(file.size()), file[5] = uint8_t(file.size() >> 8);
    return file;
}
size_t Size(const Bytes& file) { return file[4] | size_t(file[5]) << 8; }

}  // namespace

int main(int count, char** given)
{
    // push "%gamercard"; call; push "push"; call; pop; stop
    const Bytes card{0x96, 2, 0, 8, 1, 0x3D, 0x96, 2, 0, 8, 2, 0x52, 0x17, 0x07};
    const Bytes lobby = Screen({"init", "%gamercard", "push"}, card);
    const auto without = WithoutGamerCard(lobby);
    CHECK(without && without->size() == lobby.size());
    if (without) {
        const auto jump = std::ranges::search(*without, Bytes{0x99, 2, 0, 8, 0, 0x17});  // over the 8 bytes that are left of it
        CHECK(!jump.empty() && jump.begin()[5 + 8] == 0x07);
    }
    CHECK(!WithoutGamerCard(Screen({"init", "%gamer", "push"}, card)));
    Bytes other = card;
    other[5] = 0x17;
    CHECK(!WithoutGamerCard(Screen({"init", "%gamercard", "push"}, other)));
    CHECK(!WithoutGamerCard(std::span(lobby).first(30)) && !WithoutGamerCard({}));

    // if (platform == "xbox") push "ChangeStorageDevice"
    const Bytes row{0x49, 0x12, 0x9D, 2, 0, 5, 0, 0x96, 2, 0, 8, 1, 0x07};
    const Bytes options = Screen({"init", "ChangeStorageDevice", "objNames0", "objNames2"}, row);
    const auto shorter = WithoutStorageRow(options);
    CHECK(shorter && Size(*shorter) == shorter->size() && shorter->size() > options.size());
    CHECK(shorter && !std::ranges::search(*shorter, Bytes{0x49, 0x17, 0x99, 2, 0, 5, 0, 0x96}).empty());
    CHECK(!WithoutStorageRow(Screen({"init", "ChangeStorageDevice", "objNames0"}, row)));
    CHECK(!WithoutStorageRow(lobby));

    const auto renamed = WithWord(lobby, "%gamercard", "CARD");
    CHECK(renamed && renamed->size() == lobby.size() - 6 && Size(*renamed) == renamed->size() && Has(*renamed, "CARD") && !Has(*renamed, "%gamercard"));
    CHECK(renamed && WithWord(*renamed, "CARD", "%gamercard") == lobby);
    CHECK(!WithWord(lobby, "gamercard", "x"));

    const std::vector<std::string> names{"init", "RequestDLCData", "dataReceive", "enterCategory", "leaveCategory", "activeCategory", "activeSubCategory", "replays"};
    const auto packs = OnlyMatchPacks(Screen(names, {0x07}));
    CHECK(packs && Size(*packs) == packs->size() && Has(*packs, "dataReceiveBefore") && Has(*packs, "transitionSection"));
    CHECK(!OnlyMatchPacks(Screen({"init", "RequestDLCData", "dataReceive"}, {0x07})) && !OnlyMatchPacks(lobby));

    // From the game's menus into the Esc menu
    int opened = 0;
    CHECK(!OnScreenMessage("OpenAchievements"));  // nobody to open it: the game gets it
    SetMenuOpener([&] { ++opened; });
    CHECK(OnScreenMessage("OpenAchievements") && opened == 1 && TakePage() == MenuPage::kAchievements && !TakePage());
    CHECK(OnScreenMessage("OpenMarketplace") && TakePage() == MenuPage::kExtras);
    CHECK(OnScreenMessage("LobbyInvitePlayer") && TakePage() == MenuPage::kOnline && opened == 3);
    TheGate().SetOpen(true);
    CHECK(OnScreenMessage("OpenMarketplace") && opened == 3 && !TakePage());
    CHECK(!OnScreenMessage("GetLobby"));

    if (count > 1) {
        std::ifstream in(given[1], std::ios::binary);
        Bytes zip{std::istreambuf_iterator<char>(in), {}};
        auto rows = sf3tsoereborn::colours::AddMenuRowToZip(zip);
        CHECK(rows);
        std::vector<std::string_view> left;
        const Bytes tidy = TidyScreens(std::move(*rows), left);
        CHECK(left.empty());
        const auto menu = sf3tsoereborn::lobby::FromZip(tidy, "flash/mainMenu.gfx");
        CHECK(menu && Has(*menu, "DLC CONTENT") && Has(*menu, "MATCH PACKS") && Has(*menu, "MUSIC PACKS") && Has(*menu, "MusicPacks"));
    }
    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
