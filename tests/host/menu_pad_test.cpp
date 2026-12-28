#include "menu/menu_pad.h"

#include <cstdio>

using namespace sf3tsoereborn::menu;

static int failures = 0;
#define CHECK(...)                                                                \
    do {                                                                          \
        if (!(__VA_ARGS__)) {                                                     \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #__VA_ARGS__); \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

// What the game sees.
static void TestGate()
{
    PadGate gate;
    CHECK(!gate.Take(0, 0, 0) && !gate.Take(kA, 0, 0) && !gate.Take(kStart, 0, 0) && !gate.Take(kBack, 255, 0) && !gate.Taken());
    // Start and Back open the menu: hidden from there on, and after closing until all is let go.
    CHECK(gate.Take(kStart | kBack, 0, 0) && gate.Taken());
    gate.SetOpen(true);
    CHECK(gate.Take(0, 0, 0) && gate.Take(kA, 0, 0));
    CHECK(gate.Take(kB, 0, 0));
    gate.SetOpen(false);
    CHECK(gate.Take(kB, 0, 0) && gate.Take(0, 200, 0) && gate.Take(0, 0, 0));
    CHECK(!gate.Take(kB, 0, 0) && !gate.Taken());
    // Opened and closed with Esc, between two reads of the game.
    gate.SetOpen(true);
    CHECK(gate.Taken());
    gate.SetOpen(false);
    CHECK(!gate.Take(0, 0, 0));
    // Player 2 closes it with B: the game doesn't see that B, and Player 1 can go on.
    gate.SetOpen(true);
    CHECK(gate.Take(kB, 0, 0, 1) && gate.Take(0, 0, 0, 0));
    gate.SetOpen(false);
    CHECK(gate.Take(0, 0, 0, 0) && !gate.Take(kA, 0, 0, 0) && gate.Take(kB, 0, 0, 1) && gate.Take(0, 0, 0, 1) && !gate.Take(kA, 0, 0, 1));
}

static void TestReader()
{
    PadReader reader;
    // The buttons that opened the menu do nothing in it.
    CHECK(!reader.Read(kStart | kBack | kB, 0, 0).close && !reader.Read(kB, 0, 0).close);
    CHECK(!reader.Read(0, 0, 0).close);
    CHECK(reader.Read(kRb, 0, 0).page == 1 && reader.Read(kRb, 0, 0).page == 0);  // once for each press
    CHECK(reader.Read(kLb, 0, 0).page == -1);
    CHECK(reader.Read(kDown, 0, 0).down && reader.Read(0, 0, -30000).down && reader.Read(0, 0, 30000).up);
    CHECK(reader.Read(0, -30000, 0).left && reader.Read(0, 30000, 0).right && !reader.Read(0, 9000, 9000).right);
    CHECK(reader.Read(kA, 0, 0).pick);
    CHECK(reader.Read(kB, 0, 0).close && !reader.Read(kB, 0, 0).close && reader.Read(kB, 0, 0).back);
}

int main()
{
    TestGate();
    TestReader();
    if (!failures) std::puts("all checks passed");
    return failures != 0;
}
