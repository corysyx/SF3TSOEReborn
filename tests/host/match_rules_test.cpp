#include "rules/match_rules.h"

#include <cstdio>
#include <set>
#include <string_view>

using namespace sf3tsoereborn::rules;

static int failures = 0;

// Not assert(): that is compiled out of release builds.
#define CHECK(...)                                                          \
    do {                                                                    \
        if (!(__VA_ARGS__)) {                                               \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #__VA_ARGS__); \
            ++failures;                                                     \
        }                                                                   \
    } while (0)

static void TestPlanExamples()
{
    CHECK(Switches().size() == 48);
    CHECK(DefaultRules()[0] == 1);  // ground parry on
    CHECK(IsValid(DefaultRules()));
    CHECK(Changed(DefaultRules()).empty());

    RuleBytes r = DefaultRules();
    r[0] = 0;
    CHECK(IsValid(r));
    CHECK(Changed(r).size() == 1 && std::string_view(Changed(r)[0]->name) == "Ground parry");
    CHECK(Checksum(r) != Checksum(DefaultRules()));

    r[0] = 9;
    CHECK(!IsValid(r));  // out of range
    r = DefaultRules();
    r[70] ^= 1;
    CHECK(!IsValid(r));  // unused byte changed
}

static void TestSwitchTable()
{
    std::set<std::string_view> names;
    int previous = -1;
    for (const Switch& s : Switches()) {
        CHECK(s.byte > previous);  // in order, so no byte is listed twice
        CHECK(s.byte < 70);        // 70 and 71 are the sum
        CHECK(s.def <= s.max);
        CHECK(DefaultRules()[s.byte] == s.def);
        CHECK(names.insert(s.name).second);
        previous = s.byte;
    }
}

// Tries every value of every byte against the rule in the plan.
static void TestEveryByteValue()
{
    for (size_t byte = 0; byte < DefaultRules().size(); ++byte) {
        const Switch* listed = nullptr;
        for (const Switch& s : Switches())
            if (s.byte == byte)
                listed = &s;

        for (int value = 0; value <= 255; ++value) {
            RuleBytes r = DefaultRules();
            r[byte] = static_cast<uint8_t>(value);
            const bool allowed = listed ? value <= listed->max : value == DefaultRules()[byte];
            CHECK(IsValid(r) == allowed);
        }
    }
}

static void TestChangedListsEachSwitchInOrder()
{
    RuleBytes r = DefaultRules();
    r[66] = 0;
    r[38] = 3;
    r[8] = 1;
    const auto changed = Changed(r);
    CHECK(changed.size() == 3);
    if (changed.size() == 3) {
        CHECK(changed[0]->byte == 8);
        CHECK(changed[1]->byte == 38);
        CHECK(changed[2]->byte == 66);
    }
}

// Both players must get the same number, so check it against the standard CRC-32 (Python's zlib.crc32).
static void TestChecksumIsStandardCrc32()
{
    CHECK(Checksum(RuleBytes{}) == 0x0FC2BB52);
    RuleBytes counting{};
    for (size_t i = 0; i < counting.size(); ++i)
        counting[i] = static_cast<uint8_t>(i);
    CHECK(Checksum(counting) == 0x1DE0D4F7);
}

// The unlisted bytes matter too: the whole block is copied into the game.
static void TestDefaultsMatchTheGame()
{
    const RuleBytes& d = DefaultRules();
    CHECK(d[6] == 1 && d[24] == 0 && d[41] == 1 && d[47] == 1 && d[48] == 1);
    CHECK(d[70] == 0 && d[71] == 0);
}

void TestText()
{
    CHECK(ToText(DefaultRules()) == "");
    CHECK(FromText("") == DefaultRules());

    RuleBytes r = DefaultRules();
    r[0] = 0;
    r[38] = 3;
    CHECK(ToText(r) == "0=0,38=3");
    CHECK(FromText("0=0,38=3") == r);

    for (const char* bad : {"0", "0=", "=0", "0=0,", ",0=0", "0=0 ", "x=1", "-1=0", "0=2", "38=4", "6=0", "72=0", "0=256", "0=0;1=0"})
        CHECK(!FromText(bad));
}

void TestLobbyLine()
{
    const auto name = [](size_t i) { return u"Switch" + std::u16string(1, char16_t(u'A' + i)); };
    const auto value = [](size_t, uint8_t v) { return std::u16string(v ? u"ON" : u"OFF"); };
    RuleBytes r = DefaultRules();
    CHECK(ToLobbyLine(r, 90, name, value).empty());
    r[0] = 0;
    CHECK(ToLobbyLine(r, 90, name, value) == u"SwitchA: OFF");
    CHECK(ToLobbyLine(r, 3, name, value) == u"SwitchA: OFF");  // the first always shows
    r[1] = r[2] = 0;
    CHECK(ToLobbyLine(r, 90, name, value) == u"SwitchA: OFF, SwitchB: OFF, SwitchC: OFF");
    CHECK(ToLobbyLine(r, 34, name, value) == u"SwitchA: OFF, SwitchB: OFF +1 more");
    CHECK(ToLobbyLine(r, 33, name, value) == u"SwitchA: OFF +2 more");
}

int main()
{
    TestLobbyLine();
    TestText();
    TestDefaultsMatchTheGame();
    TestPlanExamples();
    TestSwitchTable();
    TestEveryByteValue();
    TestChangedListsEachSwitchInOrder();
    TestChecksumIsStandardCrc32();
    if (failures == 0)
        std::puts("all checks passed");
    return failures == 0 ? 0 : 1;
}
