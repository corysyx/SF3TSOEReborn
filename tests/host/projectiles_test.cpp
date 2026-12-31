// Projectiles that look like another one: the list, the player's file, and picking one in the menu.
#include <algorithm>
#include <set>
#include <string>

#include "check.h"
#include "colours/colour_editor.h"
#include "colours/effects.h"
#include "colours/projectiles.h"
#include "colours/throws.h"

using namespace sf3tsoereborn::colours;

int main()
{
    // Every projectile is one that the menu has, no fighter has too many, and none has an animation twice.
    std::map<int, int> count;
    std::set<std::pair<int, int>> animations;
    const auto thrown = AllThrown();
    const auto looks = ProjectileLooks();
    for (size_t i = 0; i < thrown.size(); ++i) {
        const auto effects = EffectsOf(thrown[i].fighter);
        CHECK(std::ranges::any_of(effects, [&](const Effect& each) { return std::string_view(each.name) == thrown[i].name; }));
        CHECK(++count[thrown[i].fighter] <= kMostThrown);
        CHECK(ThrownBy(thrown[i].fighter, thrown[i].name) == int(i));
        for (const uint8_t each : thrown[i].animations) CHECK(animations.insert({thrown[i].fighter, each}).second);
    }
    CHECK(ThrownBy(1, "HADOKEN") == -1 && looks.size() <= 20);
    for (const ProjectileLook& look : looks) CHECK(look.first < look.last && look.show >= look.first && look.show <= look.last);

    // A Kikoken or a disk that runs out: only these four have pictures for that. The others' are black dust, so they burst.
    for (const ProjectileLook& look : looks) {
        const std::string name = look.FullName();
        const bool fades = name == "CHUN-LI KIKOKEN" || name == "ORO ORB" || name == "AKUMA AIR" || name == "RYU AIR";
        CHECK(EndShown(look, kRunsOut) == (fades ? kRunsOut : kHits));
        for (int end = kHits; end <= kLastEnd; ++end) CHECK(EndShown(look, end) == end);
    }
    // 0 is an animation too (Ryu's Hadoken), so it mustn't be in a list of a new move that only has two.
    for (const NewThrown& each : AllNewThrown()) CHECK(each.flies.size() >= 2 && std::ranges::find(each.flies, 0) == each.flies.end());

    for (const Thrown& each : thrown) {
        const Throw how = ThrowOf(each.fighter);
        CHECK(how.leaves > 0 && how.leaves < int(how.poses.size()) && TargetOf(each.fighter) != each.fighter);
        CHECK(each.looks < int(looks.size()));
    }

    // The file
    // What goes to the other player: all effects and projectiles of this button, and nothing from a damaged message that isn't real
    {
        SentLook most{14, {}, {}};
        for (const int row : {16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 52})
            for (int number = 1; number < kColours; ++number) most.effects[row][number] = {uint8_t(row % 32), uint8_t(number / 2), 1};
        for (size_t i = 0; i < thrown.size(); ++i) {
            if (thrown[i].fighter != 14) continue;
            const int row = SwapRow(int(i), 9);
            most.swaps.looks[int(i)] = 9, most.swaps.sizes[row] = 90;
            for (int number = 1; number < kColours; ++number) most.swaps.colours[row][number] = {uint8_t(number / 2), uint8_t(i), 31};
        }
        for (int number = 1; number < kColours; ++number) most.sparks[0][number] = {uint8_t(number / 2), 0, 9}, most.sparks[1][number] = {9, uint8_t(number / 2), 0};
        const std::string packed = PackLook(most);
        CHECK(most.swaps.looks.size() >= 4 && packed.size() <= kMostSent && UnpackLook(packed) == most);
        CHECK(UnpackLook(PackLook({3, {}, {}})) == (SentLook{3, {}, {}}));
        // The hit sparks: one set or both, only for players 1 and 2, and none that's empty or there twice.
        const Changes one{{1, {{5, {31, 0, 2}}}}};
        const std::string sparks = PackLook({3, {}, {}, one}), record = sparks.substr(2);
        CHECK(UnpackLook(sparks) == (SentLook{3, {}, {}, one}) && PackLook({3, {}, {}, {{2, one.at(1)}, {0, {}}}}).size() == 2);
        CHECK(!UnpackLook(sparks + record) && !UnpackLook(sparks.substr(0, 3) + std::string(8, '\0')) && !UnpackLook(sparks.substr(0, sparks.size() - 1)));
        for (const int what : {0x6F, 0x72}) CHECK(!UnpackLook(sparks.substr(0, 2) + char(what) + record.substr(1)));
        // An outfit isn't in it, a look without a size of its own gets the one that fits, and colours of another look stay here.
        const int thrown_by_ryu = ThrownBy(2, "HADOKEN");
        const auto few = UnpackLook(PackLook({2, {{0, {{1, {1, 1, 1}}}}, {19, {{2, {3, 4, 5}}}}}, {{{thrown_by_ryu, 5}}, {{SwapRow(thrown_by_ryu, 9), {{1, {}}}}}, {}}}));
        CHECK(few && few->effects.size() == 1 && few->effects.contains(19) && few->swaps.colours.empty() &&
              few->swaps.sizes.at(SwapRow(thrown_by_ryu, 5)) == FittingSize(thrown_by_ryu, 5));
        CHECK(!UnpackLook(packed + packed.substr(2)));  // everything twice
        for (size_t size = 0; size < packed.size(); ++size)  // cut off: nothing, or whole records
            if (const auto part = UnpackLook(std::string_view(packed).substr(0, size))) CHECK(PackLook(*part) == packed.substr(0, size));
        CHECK(!UnpackLook("") && !UnpackLook(packed + "x") && UnpackLook(PackLook({0, {}, {}})) && !UnpackLook(PackLook({20, {}, {}})));
        std::string another = packed;  // the same projectiles, but said to be Ryu's
        another[1] = 2;
        CHECK(!UnpackLook(another));
        uint32_t seed = 7;
        for (int i = 0; i < 20000; ++i) {
            std::string broken = packed;
            for (int k = 0; k < 3; ++k) seed = seed * 1103515245 + 12345, broken[(seed >> 8) % broken.size()] = char(seed >> 20);
            const auto out = UnpackLook(broken);
            if (!out) continue;
            for (const auto& [row, colours] : out->effects) CHECK(row >= kFirstEffect && row < kEndShared && !colours.contains(0));
            for (const auto& [player, colours] : out->sparks) CHECK((player == 0 || player == 1) && !colours.empty() && !colours.contains(0));
            for (const auto& [place, look] : out->swaps.looks) CHECK(thrown[size_t(place)].fighter == out->fighter && look < int(looks.size()));
            for (const auto& [row, size] : out->swaps.sizes) CHECK(size >= kSmallest && size <= kBiggest);
        }
    }

    const int hadoken = ThrownBy(11, "HADOKEN");
    ButtonSwaps swaps;
    swaps[3] = {{{hadoken, 9}}, {{SwapRow(hadoken, 9), {{5, {31, 2, 0}}, {63, {1, 1, 1}}}}}, {{SwapRow(hadoken, 9), 70}}};
    CHECK(SwapsToText(swaps).starts_with("outfit 3\nHADOKEN = URIEN SPHERE\nsize "));
    CHECK(SwapsFromText(SwapsToText(swaps), 11) == swaps);
    CHECK(SwapsFromText("# hello\r\n\r\nHADOKEN = CHUN-LI KIKOKEN\r\n", 11)->at(6).looks.at(hadoken) == 7);  // from before the buttons had their own
    // Akuma's from the air is drawn flying down; it's turned level for all others, and theirs down for his.
    const int air = ThrownBy(14, "AIR HADOKEN");
    CHECK(TurnFor(hadoken, 4) < 0 && TurnFor(hadoken, 5) == 0 && TurnFor(air, 4) == 0 && TurnFor(air, 0) > 0 && FliesDown(air) && !FliesDown(hadoken));
    Picture arrow{40, 1, {{0, 0, 39, 7}, {39, 0, 1, 9}}, {}};
    arrow.left = -40, arrow.top = 0;
    const Picture steep = Turned(arrow, 90);  // from pointing left to pointing down
    CHECK(steep.width == 1 && steep.height == 40 && steep.top == 0 && steep.runs.front().colour == 9 && steep.runs.back().colour == 7);
    CHECK(Turned(steep, -90).width == 40 && Turned(steep, -90).left == -40);
    // Through the game's own format and back.
    const std::array both{arrow, Turned(arrow, 30)};
    PictureParts parts = MakePictures(both, 0, 0, 1);
    parts.pictures.insert(parts.pictures.end(), parts.squares.begin(), parts.squares.end());
    for (size_t i = 0; i < both.size(); ++i) {
        const auto again = ReadPicture(parts.pictures, i);
        CHECK(again && again->left == both[i].left && again->top == both[i].top && again->runs.size() == both[i].runs.size() && RowOf(parts.pictures, i) == 1);
    }
    // A projectile that is two drawings in turn: all of its colours, also those of the end, and each drawing by itself.
    {
        using P = Presses;
        const auto drawn = [](std::vector<uint8_t> colours) {
            Picture picture{int(colours.size()), 1, {}, {}};
            for (size_t i = 0; i < colours.size(); ++i) picture.runs.push_back({uint16_t(i), 0, 1, colours[i]});
            return picture;
        };
        const std::vector<Picture> all{drawn({33, 34}), drawn({1, 2, 34}), drawn({33, 34, 35}), drawn({1, 2, 3}), drawn({50}), drawn({60})};
        PictureParts made = MakePictures(all, 0, 0, 0);
        made.pictures.insert(made.pictures.end(), made.squares.begin(), made.squares.end());
        ProjectileLook look{"A", "B", 0, 0, 0, 0, 3, 0, 0, 1, 1, 0, 0, 0, false, 1, 4, 4};
        const LikeChoice choice = ReadLikeChoice(look, made.pictures, {});
        CHECK(choice.picture && choice.picture->dots[33] && choice.picture->dots[1] && choice.drawings.size() == 2);
        CHECK(choice.drawings[0].colours == (std::vector<int>{33, 34, 35}) && choice.drawings[1].colours == (std::vector<int>{1, 2, 3}));
        CHECK(choice.more[35] && choice.more[3] && choice.more[50] && !choice.more[60] && !choice.more[4]);
        look.second = 0;
        CHECK(ReadLikeChoice(look, made.pictures, {}).drawings.empty() && ReadLikeChoice(look, made.pictures, {}).more[3]);
        CHECK(!ReadLikeChoice(look, {}, {}).picture);
        FighterFiles files;
        for (int i = 0; i < 2; ++i) files.looks.push_back({});
        files.looks[1].row = 19, files.looks[1].thrown = hadoken, files.looks[1].what = "HADOKEN";
        files.choices.assign(looks.size(), choice);
        for (int i = 1; i < kColours; ++i) {
            files.looks[1].original[size_t(i)] = {20, 20, 20};
            for (LikeChoice& each : files.choices) each.colours[size_t(i)] = {20, 20, 20};
        }
        Editor editor(11);
        editor.Loaded(files);
        for (const uint32_t b : {P::kA, P::kA, P::kDown, P::kA}) editor.Press(b, b);
        CHECK(editor.On() == Editor::Screen::kPieces && editor.Pieces().size() == 3 && editor.Pieces()[0].colours == (std::vector<int>{1, 2, 3, 33, 34, 35, 50}));
        for (const uint32_t b : {P::kLeft, P::kDown, P::kA, P::kRight, P::kA}) editor.Press(b, b);
        CHECK(editor.PieceAt() == 2 && editor.Own()[1] != editor.Original()[1] && editor.Own()[33] == editor.Original()[33]);
        for (const uint32_t b : {P::kUp, P::kLeft}) editor.Press(b, b);
        for (int i = 0; i < 4 && editor.PieceAt() != 0; ++i) editor.Press(P::kLeft, 0);
        for (const uint32_t b : {P::kA, P::kRight, P::kA}) editor.Press(b, b);
        for (const int i : {1, 2, 3, 33, 34, 35, 50}) CHECK(editor.Own()[size_t(i)] != editor.Original()[size_t(i)]);
    }
    // Ryu's belt: a shade of skin from an old look goes, a colour that it was given stays, and so does the black that goes with coloured hair.
    Changes ryu{{0, {{41, {28, 20, 14}}, {kBelt, {24, 16, 10}}, {43, {20, 12, 8}}}}, {1, {{kBelt, {24, 0, 0}}, {52, {28, 0, 0}}, {41, {28, 20, 14}}}},
                {2, {{41, {28, 20, 14}}, {kBelt, {1, 1, 2}}}}, {19, {{41, {9, 9, 9}}, {kBelt, {9, 9, 9}}}}};
    NoSkinOnBelt(ryu);
    CHECK(!ryu.at(0).contains(kBelt) && ryu.at(0).size() == 2 && ryu.at(1).contains(kBelt) && ryu.at(2).contains(kBelt) && ryu.at(19).size() == 2);
    std::string problem;
    const std::string row = std::to_string(SwapRow(hadoken, 9));
    for (const std::string& bad : std::initializer_list<std::string>{"HADOKEN = DAN", "KIKOKEN = SEAN SUPER", "HADOKEN", "colour 19 5 = 1 2 3", "size 19 = 70", "size " + row + " = 20", "outfit 28", "outfit", "outfit -1", "outfit 1x", "size " + row + " = 7x", "size " + row + " = ", "colour " + row + " 0 = 1 2 3",
                                  "colour " + row + " 5 = 1 2", "colour " + row + " 5 = 1 2 32", "colour " + row + " 5 = 1 2 3 4", "colour 99999 5 = 1 2 3", "colour " + row + " 5 = 1 -2 3"})
        CHECK(!SwapsFromText("# one\n" + bad, 11, &problem) && problem == "line 2");
    CHECK(!SwapsFromText(SwapsToText(swaps), 2));  // Ryu's own rows are others

    // The menu
    using P = Presses;
    using Wish = Editor::Wish;
    const auto picture = [] { auto p = std::make_shared<Picture>(); p->dots[3] = 9; p->dots[4] = 9; return p; };
    FighterFiles files;
    for (int button = 0; button < kLooks; ++button) files.looks.push_back({RowOfLook(button), "", ""});
    files.looks.push_back({19, "", "HADOKEN", {}, picture(), false, true, {}, -1, true});
    files.looks.back().thrown = hadoken;
    for (size_t i = 0; i < looks.size(); ++i) {
        files.choices.push_back({{}, i == 1 ? nullptr : picture()});  // one that couldn't be read
        files.choices.back().colours[3] = {uint8_t(i), 0, 0};
        files.choices.back().colours[4] = {20, 20, 20};
    }
    Editor editor(11);
    editor.Loaded(files);
    const auto press = [&](uint32_t b) { return editor.Press(b, b); };
    press(P::kA), press(P::kA);
    CHECK(editor.OnList() && press(P::kY) == Wish::kNothing && editor.On() == Editor::Screen::kGi);  // his outfit has suits instead
    press(P::kB), press(P::kDown);
    CHECK(editor.Current().thrown == hadoken);
    press(P::kY);
    CHECK(editor.On() == Editor::Screen::kLikes && editor.LikeAt() == -1);
    press(P::kRight), press(P::kRight);
    CHECK(editor.LikeAt() == 2);  // without the unread one
    // Up and down go past places without a projectile, or whose picture couldn't be read.
    for (int i = 0; i < 40; ++i) {
        press(i % 3 == 0 ? P::kDown : i % 3 == 1 ? P::kUp : P::kRight);
        CHECK(editor.LikeAt() >= -1 && editor.LikeAt() < int(looks.size()) && editor.LikeAt() != 1);
    }
    press(P::kB);
    CHECK(editor.On() == Editor::Screen::kPick && editor.Current().like == -1);
    press(P::kY), press(P::kDown), press(P::kDown);
    CHECK(editor.LikeAt() == 9);
    CHECK(press(P::kA) == Wish::kSaveLikeAndTry && editor.Current().like == 9 && editor.Row() == SwapRow(hadoken, 9) && editor.Original()[3].red == 9);
    CHECK(!editor.HasOwn() && editor.Swapped().looks.at(hadoken) == 9 && editor.AllSwaps()[1].looks.empty());
    press(P::kA), press(P::kA), press(P::kRight), press(P::kA);  // its colours: the first tint
    CHECK(press(P::kStart) == Wish::kSave && editor.Swapped().colours.contains(SwapRow(hadoken, 9)) && !editor.AllChanges().contains(19));
    editor.Saved(true);
    CHECK(editor.On() == Editor::Screen::kPick && editor.HasOwn());
    // The next button has his normal Hadoken, and back again
    const auto to_button = [&](uint32_t which) { press(P::kB), press(which), press(P::kA), press(P::kDown); };
    to_button(P::kRight);
    CHECK(editor.Button() == 1 && editor.Current().thrown == hadoken && editor.Current().like == -1);
    // Its colours belong to the button too, and are what the other player is told.
    press(P::kA), press(P::kA), press(P::kRight), press(P::kA), press(P::kStart);
    editor.Saved(true);
    CHECK(editor.Swapped().looks.at(hadoken) == 0);
    const auto told = UnpackLook(PackLook({11, {}, editor.Swapped()}));
    CHECK(told && told->swaps.looks == editor.Swapped().looks && told->swaps.colours == editor.Swapped().colours);
    to_button(P::kLeft);
    CHECK(editor.Current().like == 9 && editor.HasOwn());
    // Copying takes the projectile along.
    press(P::kB), press(P::kBack), press(P::kRight), press(P::kRight);
    CHECK(press(P::kStart) == Wish::kSaveLook && editor.AllSwaps()[2] == editor.AllSwaps()[0]);
    press(P::kLeft), press(P::kLeft), press(P::kA), press(P::kDown);
    CHECK(editor.Current().thrown == hadoken);
    press(P::kY);
    for (int i = 0; i < 10 && editor.LikeAt() >= 0; ++i) press(P::kLeft);
    CHECK(press(P::kA) == Wish::kSaveLikeAndTry && editor.Current().like == -1 && editor.Row() == 19 && editor.Original()[3].red == 0);
    // Sizes fit by themselves, never get bigger that way, and stop at both ends.
    CHECK(FittingSize(hadoken, 5) == 60 && FittingSize(hadoken, 0) == 100 && FittingSize(ThrownBy(14, "SUPER HADOKEN"), 0) == 100);
    CHECK(press(P::kLB) == Wish::kNothing && press(P::kRT) == Wish::kTry && editor.On() == Editor::Screen::kPick);
    editor.Try({});  // the pictures couldn't be read
    CHECK(editor.On() == Editor::Screen::kPick);
    press(P::kY);
    for (int i = 0; i < 20 && editor.LikeAt() != 6; ++i) press(P::kRight);
    press(P::kA);
    CHECK(editor.Size() == 80 && !editor.HasSize() && press(P::kLB) == Wish::kSaveLike && editor.Size() == 70 && editor.HasSize());
    TryOut out;
    out.poses.resize(2), out.flies.resize(1), out.burst.resize(4);
    CHECK(press(P::kRT) == Wish::kTry);
    editor.Try(out);
    CHECK(editor.On() == Editor::Screen::kTry && editor.TryingFor(5) == 0 && editor.TryingFor(6) == 1);
    CHECK(press(P::kX) == Wish::kNothing && press(P::kRB) == Wish::kSaveLike && editor.Size() == 80);
    for (int i = 0; i < 20; ++i) press(P::kRB);
    CHECK(editor.Size() == kBiggest && press(P::kRB) == Wish::kNothing);
    for (int i = 0; i < 20; ++i) press(P::kLB);
    CHECK(editor.Size() == kSmallest);
    press(P::kB);
    CHECK(editor.On() == Editor::Screen::kPick);
    // Round and round never ends on a place that isn't there.
    press(P::kY);
    for (int i = 0; i < 40; ++i) {
        press(i % 3 ? P::kDown : i % 2 ? P::kRight : P::kUp);
        CHECK(editor.LikeAt() >= -1 && editor.LikeAt() < int(looks.size()) && editor.LikeAt() != 1);
    }
    return g_failed;
}
