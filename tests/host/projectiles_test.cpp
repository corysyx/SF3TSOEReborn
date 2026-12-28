// Projectiles that look like another one: the list, the player's file, and picking one in the menu.
#include <algorithm>
#include <set>
#include <string>

#include "check.h"
#include "colours/colour_editor.h"
#include "colours/effects.h"
#include "colours/projectiles.h"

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

    // The file
    const int hadoken = ThrownBy(11, "HADOKEN");
    Swaps swaps{{{hadoken, 9}}, {{SwapRow(hadoken, 9), {{5, {31, 2, 0}}, {63, {1, 1, 1}}}}}};
    CHECK(SwapsToText(swaps).starts_with("HADOKEN = URIEN SPHERE\ncolour "));
    CHECK(SwapsFromText(SwapsToText(swaps), 11) == swaps);
    CHECK(SwapsFromText("# hello\r\n\r\nHADOKEN = CHUN-LI KIKOKEN\r\n", 11)->looks.at(hadoken) == 7);
    std::string problem;
    const std::string row = std::to_string(SwapRow(hadoken, 9));
    for (const std::string& bad : std::initializer_list<std::string>{"HADOKEN = DAN", "KIKOKEN = SEAN SUPER", "HADOKEN", "colour 19 5 = 1 2 3", "colour " + row + " 0 = 1 2 3",
                                  "colour " + row + " 5 = 1 2", "colour " + row + " 5 = 1 2 32", "colour " + row + " 5 = 1 2 3 4", "colour 99999 5 = 1 2 3", "colour " + row + " 5 = 1 -2 3"})
        CHECK(!SwapsFromText("# one\n" + bad, 11, &problem) && problem == "line 2");
    CHECK(!SwapsFromText(SwapsToText(swaps), 2));  // Ryu's own rows are others

    // The menu
    using P = Presses;
    using Wish = Editor::Wish;
    const auto picture = [] { auto p = std::make_shared<Picture>(); p->dots[3] = 9; p->dots[4] = 9; return p; };
    FighterFiles files;
    files.looks.push_back({0, "X", "LIGHT PUNCH"});
    files.looks.push_back({19, "", "HADOKEN", {}, picture(), false, true, {}, -1, true});
    files.looks.back().thrown = hadoken;
    for (size_t i = 0; i < looks.size(); ++i) {
        files.choices.push_back({{}, i == 1 ? nullptr : picture()});  // one that couldn't be read
        files.choices.back().colours[3] = {uint8_t(i), 0, 0};
    }
    Editor editor(11);
    editor.Loaded(files);
    const auto press = [&](uint32_t b) { return editor.Press(b, b); };
    CHECK(press(P::kY) == Wish::kNothing && editor.On() == Editor::Screen::kPick);  // an outfit can't
    press(P::kRight);
    press(P::kY);
    CHECK(editor.On() == Editor::Screen::kLikes && editor.LikeAt() == -1);
    press(P::kRight), press(P::kRight);
    CHECK(editor.LikeAt() == 2);  // without the unread one
    press(P::kB);
    CHECK(editor.On() == Editor::Screen::kPick && editor.Current().like == -1);
    press(P::kY), press(P::kDown), press(P::kDown), press(P::kRight), press(P::kRight);
    CHECK(editor.LikeAt() == 9);
    CHECK(press(P::kA) == Wish::kSaveLike && editor.Current().like == 9 && editor.Row() == SwapRow(hadoken, 9) && editor.Original()[3].red == 9);
    CHECK(!editor.HasOwn());
    press(P::kA), press(P::kA), press(P::kRight);  // its colours: the first tint
    CHECK(press(P::kStart) == Wish::kSave && editor.AllChanges().contains(SwapRow(hadoken, 9)) && !editor.AllChanges().contains(19));
    editor.Saved(true);
    press(P::kB), press(P::kB);
    CHECK(editor.On() == Editor::Screen::kPick && editor.HasOwn());
    press(P::kY);
    for (int i = 0; i < 10 && editor.LikeAt() >= 0; ++i) press(P::kLeft);
    CHECK(press(P::kA) == Wish::kSaveLike && editor.Current().like == -1 && editor.Row() == 19 && editor.Original()[3].red == 0);
    // Round and round never ends on a place that isn't there.
    press(P::kY);
    for (int i = 0; i < 40; ++i) {
        press(i % 3 ? P::kDown : i % 2 ? P::kRight : P::kUp);
        CHECK(editor.LikeAt() >= -1 && editor.LikeAt() < int(looks.size()) && editor.LikeAt() != 1);
    }
    return g_failed;
}
