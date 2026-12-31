// "Delete HD pictures": takes what scripts/hd_menus.py has made, and nothing that lies beside it.
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>

#include "check.h"
#include "menu/hd_pictures.h"

using namespace sf3tsoereborn::menu;
namespace fs = std::filesystem;

namespace {

void Write(const fs::path& path, const std::string& text = "x")
{
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

// As write_dds() in the script
std::string Picture(unsigned char flags = 0x0F)
{
    std::string head(128, '\0');
    head.replace(0, 4, "DDS ");
    head[4] = 124, head[8] = char(flags), head[9] = 0x10, head[12] = 2, head[16] = 3;
    head[76] = 32, head[80] = 0x41, head[88] = 32, head[92] = char(0xFF);
    return head + std::string(2 * 3 * 4, 'p');
}

std::set<std::string> All(const fs::path& root)
{
    std::set<std::string> found;
    for (const auto& each : fs::recursive_directory_iterator(root)) found.insert(each.path().lexically_relative(root).generic_string());
    return found;
}

}  // namespace

int main()
{
    const fs::path root = fs::temp_directory_path() / "hd_files_test", game = root / "game é", mods = game / "mods", other = root / "elsewhere";
    fs::remove_all(root);

    // The player's
    Write(game / "sf3tsoereborn.exe");
    Write(game / "assets/zip/mainmenu.zip");
    Write(game / "settings.toml");
    Write(game / "data/colours.txt");
    Write(game / "logs/hd-menus.log");
    Write(mods / "mods.toml");
    Write(mods / "another/textures/0123456789abcdef.dds", Picture());
    Write(game / "tools/another/file.txt");
    Write(game / "tools/hd-menus/my notes.txt");
    Write(game / "tools/hd-menus/work of mine/file.txt");
    Write(game / "tools/hd-menus/realesrgan/my picture.png");
    Write(other / "keep.txt");
    Write(other / "0123456789abcdef.dds", Picture());
    const auto before = All(root);
    fs::create_directory_symlink(other, game / "tools/hd-menus/work");  // a link where the script has a folder
    fs::create_directories(game / "tools/hd-menus/python313");
    fs::create_directory_symlink(other, game / "tools/hd-menus/python313/numpy");

    // The script's
    const auto make = [&] {
        for (const char* name : {"mod.toml", "version.txt", "left-as-they-are.txt", "unfinished.txt", "stopped.txt"}) Write(mods / "hd-menus" / name);
        Write(mods / "hd-menus/textures/00000000000000aa.dds", Picture());
        Write(mods / "hd-menus/textures/00000000000000bb.dds", Picture());
        Write(mods / "hd-menus/textures/00000000000000bb.part");
        Write(game / "tools/hd-menus/lock");
        Write(game / "tools/hd-menus/running.txt");
        Write(game / "tools/hd-menus/realesrgan-ncnn-vulkan-20220424-windows.zip.part");
        Write(game / "tools/hd-menus/downloads/numpy.whl.part");
        Write(game / "tools/hd-menus/python313/xxhash/__init__.py");
        Write(game / "tools/hd-menus/python313-ncnn-12-34/ncnn/a.pyd");
        Write(game / "tools/hd-menus/realesrgan/realesrgan-ncnn-vulkan.exe");
        Write(game / "tools/hd-menus/realesrgan/models/a.bin");
        Write(game / "tools/hd-menus/realesrgan-77-88/complete");
        Write(game / "tools/hd-menus/work-1-2/now-3-4/in/1-colour.png");
        Write(game / "data/hd-tools/lock");
        Write(game / "data/hd-pictures.txt");
    };
    make();
    fs::permissions(game / "tools/hd-menus/realesrgan/models/a.bin", fs::perms::owner_read);
    HdFiles ours = OurHdFiles(mods, game);
    CHECK(ours.pictures == 2 && ours.files.size() == 20 && ours.bytes == 2 * 152 + 18);
    CHECK(DeleteHdFiles(ours, nullptr) == 0);
    auto after = All(root);
    // The links and the folder that one is in stay, and what they point to
    for (const char* link : {"game é/tools/hd-menus/work", "game é/tools/hd-menus/python313", "game é/tools/hd-menus/python313/numpy"}) CHECK(after.erase(link) == 1);
    CHECK(after == before);
    CHECK(OurHdFiles(mods, game).files.empty());

    // Somebody's own pictures in our folder: by the list, by their look, and by their name
    make();
    Write(mods / "hd-menus/made.txt", "00000000000000aa.dds\n00000000000000bb.dds\n00000000000000dd.dds\n");
    Write(mods / "hd-menus/textures/00000000000000cc.dds", Picture());      // not in the list
    Write(mods / "hd-menus/textures/00000000000000dd.dds", Picture(0x07));  // in it, but made with something else since
    Write(mods / "hd-menus/textures/readme.txt");
    ours = OurHdFiles(mods, game);
    CHECK(ours.pictures == 2 && DeleteHdFiles(ours, nullptr) == 0);
    const std::set<std::string> rest = {"mod.toml", "made.txt", "textures", "textures/00000000000000cc.dds", "textures/00000000000000dd.dds", "textures/readme.txt"};
    CHECK(All(mods / "hd-menus") == rest);

    // What was in use goes later, and only that: new pictures have the names of the old ones
    fs::remove_all(mods / "hd-menus");
    make();
    const auto one = mods / "hd-menus/textures/00000000000000aa.dds", two = mods / "hd-menus/textures/00000000000000bb.dds";
    const std::string list = "again\n" + ListHdFiles(OurHdFiles(mods, game));
    fs::last_write_time(two, fs::last_write_time(two) + std::chrono::seconds(5));
    Write(mods / "hd-menus/textures/00000000000000ee.dds", Picture());
    ours = ListedHdFiles(OurHdFiles(mods, game), list);
    std::string windows;  // as a text file is there
    for (const char c : list) windows += c == '\n' ? "\r\n" : std::string(1, c);
    CHECK(ListedHdFiles(OurHdFiles(mods, game), windows).files == ours.files);
    CHECK(ours.files.size() == 19 && std::ranges::count(ours.files, one) == 1 && std::ranges::count(ours.files, two) == 0);
    CHECK(DeleteHdFiles(ours, nullptr) == 0 && !fs::exists(one) && fs::exists(two) && OurHdFiles(mods, game).pictures == 2);
    CHECK(ListedHdFiles(OurHdFiles(mods, game), "again\n").files.empty() && ListedHdFiles(OurHdFiles(mods, game), "").files.empty());

    // The whole folder is a link to somewhere else: hands off
    fs::remove_all(mods / "hd-menus");
    Write(other / "textures/00000000000000aa.dds", Picture());
    Write(other / "version.txt");
    fs::create_directory_symlink(other, mods / "hd-menus");
    fs::rename(game / "tools", root / "tools");
    Write(root / "tools/hd-menus/lock");
    fs::create_directory_symlink(root / "tools", game / "tools");
    CHECK(OurHdFiles(mods, game).files.empty());

    fs::remove_all(root);
    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
