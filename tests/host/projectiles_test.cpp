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

    for (const Thrown& each : thrown) {
        const Throw how = ThrowOf(each.fighter);
        CHECK(how.leaves > 0 && how.leaves < int(how.poses.size()) && TargetOf(each.fighter) != each.fighter);
        CHECK(each.looks < int(looks.size()));
    }

    // The file
    const int hadoken = ThrownBy(11, "HADOKEN");
    ButtonSwaps swaps;
    swaps[3] = {{{hadoken, 9}}, {{SwapRow(hadoken, 9), {{5, {31, 2, 0}}, {63, {1, 1, 1}}}}}, {{SwapRow(hadoken, 9), 70}}};
    CHECK(SwapsToText(swaps).starts_with("outfit 3\nHADOKEN = URIEN SPHERE\nsize "));
    CHECK(SwapsFromText(SwapsToText(swaps), 11) == swaps);
    CHECK(SwapsFromText("# hello\r\n\r\nHADOKEN = CHUN-LI KIKOKEN\r\n", 11)->at(6).looks.at(hadoken) == 7);  // from before the buttons had their own
    std::string problem;
    const std::string row = std::to_string(SwapRow(hadoken, 9));
    for (const std::string& bad : std::initializer_list<std::string>{"HADOKEN = DAN", "KIKOKEN = SEAN SUPER", "HADOKEN", "colour 19 5 = 1 2 3", "size 19 = 70", "size " + row + " = 20", "outfit 7", "outfit", "outfit 12", "size " + row + " = 7x", "size " + row + " = ", "colour " + row + " 0 = 1 2 3",
                                  "colour " + row + " 5 = 1 2", "colour " + row + " 5 = 1 2 32", "colour " + row + " 5 = 1 2 3 4", "colour 99999 5 = 1 2 3", "colour " + row + " 5 = 1 -2 3"})
        CHECK(!SwapsFromText("# one\n" + bad, 11, &problem) && problem == "line 2");
    CHECK(!SwapsFromText(SwapsToText(swaps), 2));  // Ryu's own rows are others

    // The menu
    using P = Presses;
    using Wish = Editor::Wish;
    const auto picture = [] { auto p = std::make_shared<Picture>(); p->dots[3] = 9; p->dots[4] = 9; return p; };
    FighterFiles files;
    for (int button = 0; button < kButtons; ++button) files.looks.push_back({button, "", ""});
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
    press(P::kA);
    CHECK(editor.OnList() && press(P::kY) == Wish::kNothing && editor.On() == Editor::Screen::kGi);  // his outfit has suits instead
    press(P::kB), press(P::kDown);
    CHECK(editor.Current().thrown == hadoken);
    press(P::kY);
    CHECK(editor.On() == Editor::Screen::kLikes && editor.LikeAt() == -1);
    press(P::kRight), press(P::kRight);
    CHECK(editor.LikeAt() == 2);  // without the unread one
    press(P::kB);
    CHECK(editor.On() == Editor::Screen::kPick && editor.Current().like == -1);
    press(P::kY), press(P::kDown), press(P::kDown), press(P::kRight), press(P::kRight);
    CHECK(editor.LikeAt() == 9);
    CHECK(press(P::kA) == Wish::kSaveLikeAndTry && editor.Current().like == 9 && editor.Row() == SwapRow(hadoken, 9) && editor.Original()[3].red == 9);
    CHECK(!editor.HasOwn() && editor.Swapped().looks.at(hadoken) == 9 && editor.AllSwaps()[1].looks.empty());
    press(P::kA), press(P::kRight);  // its colours: the first tint
    CHECK(press(P::kStart) == Wish::kSave && editor.Swapped().colours.contains(SwapRow(hadoken, 9)) && !editor.AllChanges().contains(19));
    editor.Saved(true);
    CHECK(editor.On() == Editor::Screen::kPick && editor.HasOwn());
    // The next button has his normal Hadoken, and back again
    press(P::kRight);
    CHECK(editor.Button() == 1 && editor.Current().thrown == hadoken && editor.Current().like == -1);
    // Its colours belong to the button too, and are what the other player is told.
    press(P::kA), press(P::kRight), press(P::kA);
    editor.Saved(true);
    CHECK(editor.Swapped().looks.at(hadoken) == 0 && OwnLookColours(editor.Swapped()).contains(19) && OwnLookColours(editor.AllSwaps()[0]).empty());
    press(P::kLeft);
    CHECK(editor.Current().like == 9 && editor.HasOwn());
    // Copying takes the projectile along.
    press(P::kBack), press(P::kRight), press(P::kRight);
    CHECK(press(P::kStart) == Wish::kSaveLook && editor.AllSwaps()[2] == editor.AllSwaps()[0]);
    press(P::kLeft), press(P::kLeft);
    while (editor.Current().thrown != hadoken) press(P::kDown);
    press(P::kY);
    for (int i = 0; i < 10 && editor.LikeAt() >= 0; ++i) press(P::kLeft);
    CHECK(press(P::kA) == Wish::kSaveLikeAndTry && editor.Current().like == -1 && editor.Row() == 19 && editor.Original()[3].red == 0);
    // Sizes fit by themselves, never get bigger that way, and stop at both ends.
    CHECK(FittingSize(hadoken, 5) == 60 && FittingSize(hadoken, 0) == 100 && FittingSize(ThrownBy(14, "SUPER HADOKEN"), 0) == 100);
    CHECK(press(P::kLB) == Wish::kNothing && press(P::kRT) == Wish::kTry && editor.On() == Editor::Screen::kPick);
    editor.Try({});  // the pictures couldn't be read
    CHECK(editor.On() == Editor::Screen::kPick);
    press(P::kY);
    while (editor.LikeAt() != 6) press(P::kRight);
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
