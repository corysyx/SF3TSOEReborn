#include "rules/match_rules.h"

#include <cstdio>
#include <algorithm>
#include <set>
#include <string>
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
    CHECK(Switches().size() == kGameSwitches + 12);
    CHECK(DefaultRules()[0] == 1);  // ground parry on
    CHECK(IsValid(DefaultRules()));
    CHECK(Changed(DefaultRules()).empty());
    CHECK(Changed(ArcadeRules()).size() == 1 && !ArcadeRules()[kNewMoves] && FromText(ToText(ArcadeRules())) == ArcadeRules());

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
        CHECK(s.byte < 70 || s.byte >= kGameBytes);  // 70 and 71 are the sum
        CHECK((s.byte >= kGameBytes) == (s.values != nullptr));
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
    CHECK(Checksum(RuleBytes{}) == 0x74CCEA76);
    RuleBytes counting{};
    for (size_t i = 0; i < counting.size(); ++i)
        counting[i] = static_cast<uint8_t>(i);
    CHECK(Checksum(counting) == 0xB89D0D6F);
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

    for (const char* bad : {"0", "0=", "=0", "0=0,", ",0=0", "0=0 ", "x=1", "-1=0", "0=2", "38=4", "6=0", "72=5", "81=5", "82=4", "83=2", "84=0", "0=256", "0=0;1=0"})
        CHECK(!FromText(bad));
}

// The settings of an online "Standard" match, as 0x8222BF40 makes them: the bytes from +0x18 and from +0x54.
void TestExtras()
{
    std::array<uint8_t, kFightSettings> start{};
    const uint8_t first[] = {2, 99, 1, 1, 1}, more[] = {1, 3, 3, 0, 0, 1, 0, 0, 0, 0, 2, 2, 8, 8, 2, 0, 2, 2, 2, 2};
    std::copy(std::begin(first), std::end(first), start.begin() + 0x18);
    std::copy(std::begin(more), std::end(more), start.begin() + 0x54);

    // Both parts, each on its own place in the settings.
    const auto with = [&](const char* text) {
        auto out = start;
        ApplyRounds(*FromText(text), out);
        ApplyOptions(*FromText(text), std::span(out).subspan(0x54, kFightOptions));
        return out;
    };
    CHECK(with("") == start && with("0=0,38=3") == start);
    auto other = start;
    ApplyOptions(*FromText("74=0"), other);  // not the options
    CHECK(other == start);
    const auto differs = [&](const char* text, std::initializer_list<std::pair<size_t, int>> expected) {
        auto want = start;
        for (const auto& [at, value] : expected) want[at] = uint8_t(value);
        return with(text) == want;
    };
    CHECK(differs("72=1", {{0x19, 30}}) && differs("72=3", {{0x19, 99}}) && differs("72=4", {{0x19, 255}}));
    CHECK(differs("73=1", {{0x1A, 0}, {0x1B, 0}}) && differs("73=4", {{0x1A, 3}, {0x1B, 3}}));
    CHECK(differs("74=0", {{0x55, 0}, {0x56, 0}}) && differs("74=6", {{0x55, 6}, {0x56, 6}}));
    CHECK(differs("75=0", {{0x62, 0}}) && differs("75=3", {{0x62, 3}}));
    CHECK(differs("76=0", {{0x60, 0}, {0x61, 0}}) && differs("76=4", {{0x60, 16}, {0x61, 16}}));
    CHECK(differs("77=0", {{0x5E, 1}, {0x5F, 1}}) && differs("77=4", {{0x5E, 5}, {0x5F, 5}}));
    CHECK(differs("78=0", {{0x66, 0}}) && differs("79=4", {{0x64, 4}, {0x65, 4}}) && differs("80=3", {{0x67, 3}}));

    CHECK(with("81=4") == start);  // not one of the settings
    CHECK(BlockGauge(0) == 0 && BlockGauge(1) == 2 && BlockGauge(3) == 10 && BlockGauge(4) == kFillGauge && BlockGauge(5) == 0);

    CHECK(ValueWords(Switches()[48], 0) == "RULESET" && ValueWords(Switches()[48], 4) == "NO LIMIT");
    for (const Switch& s : Switches().subspan(kGameSwitches)) {
        std::set<std::string> words;
        for (int value = 0; value <= s.max; ++value) CHECK(words.insert(ValueWords(s, uint8_t(value))).second);
        CHECK(!words.contains("") && ValueWords(s, uint8_t(s.max + 1)).empty() && s.description);
    }
    // Everything changed at once still fits in the session (live_session.cpp, 400 letters).
    RuleBytes all = DefaultRules();
    for (const Switch& s : Switches()) all[s.byte] = s.def == s.max ? 0 : s.max;
    CHECK(IsValid(all) && ToText(all).size() < 400 && FromText(ToText(all)) == all);
    // The game keeps its own switches and we keep the extra ones; put together they're the same again.
    CHECK(ToText(ExtraPart(*FromText("0=0,38=3,82=2"))) == "82=2" && ToText(ExtraPart(DefaultRules())).empty());
    RuleBytes again = ExtraPart(all);
    std::copy_n(all.begin(), kGameBytes, again.begin());
    CHECK(again == all);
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
    TestExtras();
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
