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

    CHECK(ShortLog("a\nb\n") == "a\nb\n");
    std::string log;
    for (int i = 0; i < 2000; ++i) log += "line " + std::to_string(i) + "\n";
    const std::string brief = ShortLog(log);
    CHECK(brief.size() < 6100 && brief.starts_with("line 0\n") && brief.ends_with("line 1999\n") && brief.find("\n...\nline ") != std::string::npos);
    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
