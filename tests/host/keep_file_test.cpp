// A player's file that can't be read stays, next to the one that's saved over it.
#include "colours/keep_file.h"

#include <fstream>
#include <iterator>

#include "check.h"

using namespace sf3tsoereborn::colours;

int main()
{
    const auto folder = std::filesystem::temp_directory_path() / "sf3-keep-file-test";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    const auto write = [&](const char* name, const char* text) { std::ofstream(folder / name) << text; };
    const auto read = [&](const char* name) {
        std::ifstream in(folder / name);
        return std::string{std::istreambuf_iterator<char>(in), {}};
    };
    CHECK(KeepUnreadable(folder / "02.txt") && std::filesystem::is_empty(folder));  // nothing there, nothing to keep
    write("02.txt", "from a newer version");
    CHECK(KeepUnreadable(folder / "02.txt") && read("02.unread-1.txt") == "from a newer version" && read("02.txt") == "from a newer version");
    write("02.txt", "another");
    CHECK(KeepUnreadable(folder / "02.txt") && read("02.unread-2.txt") == "another" && read("02.unread-1.txt") == "from a newer version");
    std::filesystem::remove_all(folder);
    if (!g_failed) std::puts("keep file OK");
    return g_failed != 0;
}
