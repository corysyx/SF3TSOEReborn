// Skill Edit: the file, the menu, and what it does in a fight.
#include <cstdio>
#include <set>
#include <vector>

#include "check.h"

#include "skills/skill_editor.h"
#include "skills/skill_fight.h"

using namespace sf3tsoereborn;
using namespace sf3tsoereborn::skills;


namespace {

struct Memory {  // only the pages of the fighters and the colours in use
    std::vector<uint8_t> bytes = std::vector<uint8_t>(0x83400000 - 0x82F00000);
    uint8_t* Base() { return bytes.data() - 0x82F00000; }
    void Put(uint32_t at, int value) { Base()[at] = uint8_t(value >> 8), Base()[at + 1] = uint8_t(value); }
    int Get(uint32_t at) { return Base()[at] << 8 | Base()[at + 1]; }
};

constexpr uint32_t kOne = kFirst, kTwo = kFirst + kSize;
constexpr int kKen = 11, kRyu = 2;

struct Match : Memory {
    Fight fight;
    std::array<SkillSet, 2> sets;
    Match()
    {
        Put(kOne + 0x39C, kKen), Put(kTwo + 0x39C, kRyu);
        for (uint32_t f : {kOne, kTwo}) Put(f + 0x24, 4);
        for (uint32_t i = 0; i < 64; ++i) Put(0x833771A0 + 2 * i, int(i) << 4), Put(0x833779A0 + 2 * i, int(i) << 4);
    }
    void Attack(uint32_t f, int number, int kind, bool touched = false) { Put(f + 0x26, 4), Put(f + 0x28, number), Base()[f + 0x20F] = uint8_t(kind), Base()[f + 0x2E3] = touched; }
    void Hurt(uint32_t f, int move, int stop) { Put(f + 0x26, 1), Put(f + 0x28, move), Put(f + 0x44, stop); }
    void Free(uint32_t f) { Put(f + 0x26, 0), Put(f + 0x28, 0), Put(f + 0x44, 0), Base()[f + 0x20F] = 0, Base()[f + 0x2E3] = 0; }
    Paint Frame(uint32_t f) { return fight.After(Base(), f, sets); }
};

void Files()
{
    for (int fighter = 1; fighter < kFighters; ++fighter) {
        const auto& skills = SkillsOf(fighter);
        std::set<std::string> names;
        std::set<std::pair<bool, int>> numbers;
        SkillSet set;
        int supers = 0;
        for (const Skill& skill : skills) {
            CHECK(names.insert(skill.name).second);
            for (int number : skill.numbers) CHECK(numbers.insert({skill.super, number}).second);
            set[skill.name] = Element(1 + supers++ % 3);
        }
        const auto back = FromText(ToText(set), fighter);
        CHECK(back && *back == set);
        CHECK(!skills[0].super && skills.back().super);
    }
    std::string problem;
    CHECK(!FromText("HADOKEN = WATER\n", kRyu, &problem) && problem == "line 1");
    CHECK(!FromText("# mine\nSONIC BOOM = FIRE\n", kRyu, &problem) && problem == "line 2");
    CHECK(FromText("# mine\r\nHADOKEN = ICE\r\n", kRyu)->at("HADOKEN") == Element::kIce);
}

void Menu()
{
    Editor editor(1);
    CHECK(editor.Press(Presses::kUp) == Editor::Wish::kLoad && editor.Fighter() == 19);  // round, without Gill
    CHECK(editor.Press(Presses::kDown) == Editor::Wish::kLoad && editor.Fighter() == 1);
    CHECK(editor.Press(Presses::kA) == Editor::Wish::kNothing && editor.OnSkills());
    CHECK(editor.Press(Presses::kA) == Editor::Wish::kSave && editor.Of(SkillsOf(1)[0]) == Element::kFire);
    CHECK(editor.Press(Presses::kX) == Editor::Wish::kSave && editor.Set().size() == SkillsOf(1).size());
    CHECK(editor.Press(Presses::kLeft) == Editor::Wish::kSave && editor.Set().size() == SkillsOf(1).size() - 1);
    CHECK(editor.Press(Presses::kLeft) == Editor::Wish::kSave && editor.Of(SkillsOf(1)[0]) == Element::kIce);
    CHECK(editor.Press(Presses::kY) == Editor::Wish::kSave && editor.Set().empty());
    CHECK(editor.Press(Presses::kB) == Editor::Wish::kNothing && !editor.OnSkills());
    CHECK(editor.Press(Presses::kB) == Editor::Wish::kClose);
}

void Trail()
{
    Match m;
    m.sets[0] = {{"SHINRYUUKEN", Element::kFire}, {"TATSUMAKI", Element::kIce}};
    const auto before = m.bytes;
    m.Attack(kOne, 0x11, 0x08);  // a Shoryuken, which is normal
    CHECK(!m.Frame(kOne).trail && m.Get(kOne + 0x400) == 0);
    m.Attack(kOne, 0x14, 0x20);
    for (int i = 0; i < 9; ++i) CHECK(m.Frame(kOne).trail);
    CHECK(m.Get(kOne + 0x400) == 2 && m.Get(kOne + 0x402) == 0);
    CHECK(m.Get(kOne + 0x1F0) >= 34 && m.Get(kOne + 0x1F0) <= 38);
    m.Free(kOne);
    CHECK(!m.Frame(kOne).trail && m.Get(kOne + 0x1F0) == 0);
    m.Put(kOne + 0x400, 1), m.Put(kOne + 0x402, 6);  // the move's own shadows stay
    m.Attack(kOne, 0x12, 0x08);
    for (int i = 0; i < 9; ++i) CHECK(m.Frame(kOne).trail);
    CHECK(m.Get(kOne + 0x400) == 1 && m.Get(kOne + 0x402) == 6 && m.Get(kOne + 0x1F0) == 0);
    // Nothing else is ever written.
    m.Free(kOne);
    m.Put(kOne + 0x400, 0), m.Put(kOne + 0x402, 0);
    CHECK(m.bytes == before);
}

void Victim()
{
    Match m;
    m.sets[0] = {{"SHORYUKEN", Element::kLightning}, {"HADOKEN", Element::kIce}};
    m.Attack(kOne, 0x11, 0x08, true);
    m.Frame(kOne);
    m.Hurt(kTwo, 5, 8);  // guarded
    CHECK(!m.Frame(kTwo).fighter);
    m.Free(kTwo), m.Frame(kTwo);
    m.Hurt(kTwo, 0, 8);
    int painted = 0;
    bool own = false;
    for (int i = 0; i < 80; ++i) {
        m.Frame(kOne);
        const Paint paint = m.Frame(kTwo);
        painted += paint.fighter.has_value();
        own |= paint.own;
    }
    CHECK(painted == 44 && own);
    m.Free(kTwo), m.Free(kOne);
    m.Frame(kOne), m.Frame(kTwo);

    // A fireball hits after the move is over, but a punch meanwhile is only a punch.
    m.Attack(kOne, 0x10, 0x08), m.Frame(kOne);
    m.Free(kOne);
    for (int i = 0; i < 40; ++i) m.Frame(kOne);
    m.Attack(kOne, 1, 0x02, true), m.Frame(kOne);
    m.Hurt(kTwo, 0, 8);
    CHECK(!m.Frame(kTwo).fighter);
    m.Free(kTwo), m.Free(kOne), m.Frame(kOne), m.Frame(kTwo);
    m.Hurt(kTwo, 0, 8);
    CHECK(m.Frame(kTwo).fighter);
    m.Free(kTwo);
    CHECK(m.Frame(kTwo).own && !m.Frame(kTwo).own);
    // A normal special after it: whatever flies now is that one's.
    m.Attack(kOne, 0x12, 0x08), m.Frame(kOne);
    m.Hurt(kTwo, 0, 8);
    CHECK(!m.Frame(kTwo).fighter);
    // The round ends while someone burns.
    m.Free(kTwo), m.Frame(kTwo), m.Attack(kOne, 0x11, 0x08, true), m.Frame(kOne);
    m.Hurt(kTwo, 0, 8);
    CHECK(m.Frame(kTwo).fighter);
    m.Put(kTwo + 0x24, 6);
    CHECK(m.Frame(kTwo).own);
}

}  // namespace

int main()
{
    Files();
    Menu();
    Trail();
    Victim();
    std::printf(g_failed ? "%d failed\n" : "all good\n", g_failed);
    return g_failed != 0;
}
