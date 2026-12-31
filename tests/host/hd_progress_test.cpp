#include <algorithm>
#include <string>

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
    CHECK(done->help.empty() && ReadProgress("failed\n0\n0\nNo way\nupscaler\n")->help == "upscaler");
    CHECK(ReadProgress("failed\r\n0\r\n0\r\nNo way\r\npython\r\n")->help == "python");

    // As setup.py writes it
    CHECK(PythonFromPlayBat("@echo off\r\ncd /d \"%~dp0\"\r\n"
                            "\"C:\\Python315\\python.exe\" scripts\\run.py\r\nif errorlevel 1 pause\r\n") == "C:\\Python315\\python.exe");
    CHECK(PythonFromPlayBat("\"C:\\With space\\python3.13.exe\"") == "C:\\With space\\python3.13.exe");
    CHECK(PythonFromPlayBat("").empty() && PythonFromPlayBat("start \"a.exe").empty() && PythonFromPlayBat("\"%~dp0\"").empty());

    // The part of all the work came later: an older script doesn't write it
    CHECK(busy->part < 0 && done->part < 0 && ReadProgress("busy\n1\n2\nText\n\n345\n")->part == 0.345f);
    CHECK(ReadProgress("busy\r\n1\r\n2\r\nText\r\n\r\n1000\r\n")->part == 1.0f && ReadProgress("busy\n1\n2\nText\n\n\n")->part < 0);

    CHECK(ShortLog("18:00:00 a\n18:00:01 b\n") == "18:00:01 b\n18:00:00 a\n" && ShortLog("").empty() && ShortLog("a").size() == 2);
    // What belongs together stays in its order
    CHECK(ShortLog("18:00:00 a\n18:00:01 Traceback\n  line 1\nError\n18:00:02 end\n") == "18:00:02 end\n18:00:01 Traceback\n  line 1\nError\n18:00:00 a\n");
    std::string log;
    for (int i = 0; i < 2000; ++i) log += "18:00:00 line " + std::to_string(i) + "\n";
    const std::string brief = ShortLog(log);
    CHECK(brief.starts_with("18:00:00 line 1999\n") && brief.find(" line 1970\n...\nThe start of the log:\n18:00:00 line 0\n") != std::string::npos);
    CHECK(std::ranges::count(brief, '\n') == 30 + 2 + 14 && brief.ends_with(" line 13\n"));
    CHECK(ShortLog("18:00:00 " + std::string(5000, 'x')).size() < 300);
    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
