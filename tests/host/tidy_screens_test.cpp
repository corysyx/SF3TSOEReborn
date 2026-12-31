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
// The same with a clip 0x35, "entryBtn", in front, which has two texts in it: 0x32 and 0x34.
Bytes WithButton(const Bytes& file, std::string_view over = "txtOver")
{
    const auto tag = [](int kind, const Bytes& body) {
        Bytes out{uint8_t(kind << 6 | 63), uint8_t(kind >> 2), uint8_t(body.size()), 0, 0, 0};
        out.insert(out.end(), body.begin(), body.end());
        return out;
    };
    const auto place = [&](uint8_t depth, uint8_t clip, std::string_view name) {
        Bytes body{0x26, depth, 0, clip, 0, 0};
        body.insert(body.end(), name.begin(), name.end());
        body.push_back(0);
        return tag(26, body);
    };
    Bytes sprite{0x35, 0, 1, 0};
    for (const Bytes& part : {place(2, 0x32, "txt"), place(4, 0x34, over), Bytes{0x40, 0, 0, 0}}) sprite.insert(sprite.end(), part.begin(), part.end());
    Bytes name{1, 0, 0x35, 0};
    for (const char c : std::string_view("entryBtn")) name.push_back(uint8_t(c));
    name.push_back(0);
    Bytes all = tag(39, sprite);
    for (const uint8_t byte : tag(56, name)) all.push_back(byte);
    Bytes out = file;
    out.insert(out.begin() + 14, all.begin(), all.end());
    out[4] = uint8_t(out.size()), out[5] = uint8_t(out.size() >> 8);
    return out;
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

    // The CONTROLS page
    const std::vector<std::string> page{"init", "GetConfigData", "createConfigMenu", "btnPress", "navMenu", "populateData", "getControllerData", "btnObjects",
                                        "currentSelection", "setNavData", "mcMain", "configBtn", "%3kick", "%save", "activate", "deactivate", "SaveConfigData"};
    const Bytes controls = WithButton(Screen(page, {0x07}));
    const auto with_row = WithReleaseRow(controls);
    CHECK(with_row && Size(*with_row) == with_row->size() && Has(*with_row, "BUTTON RELEASE") && Has(*with_row, "populateDataBefore"));
    CHECK(with_row && Has(*with_row, kReleaseOn) && Has(*with_row, kReleaseOff) && Has(*with_row, kReleaseShown));
    if (with_row) {  // the names for the two texts are a part of their own, right after the clip's own name
        const auto names = std::ranges::search(*with_row, Bytes{2, 0, 0x32, 0, 'r', 'e', 'l', 'e', 'a', 's', 'e', 'G', 'r', 'e', 'y', 'T', 'e', 'x', 't', 0, 0x34, 0});
        CHECK(!names.empty() && size_t(names.begin()[-2] & 63) == 2 + 2 + 16 + 2 + 18);
        // The last thing that happens is still init()
        CHECK(std::ranges::equal(std::span(*with_row).last(15), std::span(controls).last(15)));
    }
    CHECK(!WithReleaseRow(Screen(page, {0x07})));                                // no button to take the texts from
    CHECK(!WithReleaseRow(WithButton(Screen(page, {0x07}), "txtOther")));
    CHECK(!WithReleaseRow(WithButton(lobby)) && !WithReleaseRow({}) && !WithReleaseRow(std::span(controls).first(60)));
    for (size_t i = 1; i < page.size(); ++i) {
        auto fewer = page;
        fewer[i] = "other";
        CHECK(!WithReleaseRow(WithButton(Screen(fewer, {0x07}))));
    }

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
        const auto whole_page = sf3tsoereborn::lobby::FromZip(tidy, "flash/controlConfig.gfx");
        CHECK(whole_page && Has(*whole_page, "BUTTON RELEASE"));
        const auto menu = sf3tsoereborn::lobby::FromZip(tidy, "flash/mainMenu.gfx");
        CHECK(menu && Has(*menu, "DLC CONTENT") && Has(*menu, "MATCH PACKS") && Has(*menu, "MUSIC") && Has(*menu, "MusicPacks"));
    }
    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
