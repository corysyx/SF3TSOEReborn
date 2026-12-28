#include "check.h"
#include "menu/hd_pictures.h"

using namespace sf3tsoereborn::menu;

int main()
{
    const auto busy = ReadProgress("busy\n12\n570\nMaking the pictures: menus\n");
    CHECK(busy && busy->state == HdProgress::kBusy && busy->done == 12 && busy->total == 570 && busy->text == "Making the pictures: menus");
    const auto windows = ReadProgress("failed\r\n0\r\n0\r\nNo room\r\n");
    CHECK(windows && windows->state == HdProgress::kFailed && windows->text == "No room");
    const auto done = ReadProgress("done\n570\n570\n\n");
    CHECK(done && done->state == HdProgress::kDone && done->text.empty());
    CHECK(!ReadProgress("") && !ReadProgress("busy\n1\n") && !ReadProgress("busy\nx\n2\n\n") && !ReadProgress("busy\n-1\n2\n\n"));
    CHECK(!ReadProgress("what\n1\n2\n\n"));
    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
