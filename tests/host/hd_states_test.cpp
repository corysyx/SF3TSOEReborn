// The HD pictures' folders in every state that a player's PC can be in, also with what older versions of scripts/hd_menus.py left behind:
// what the menu says of each, that nothing is called ready or finished that isn't, and that "Delete HD pictures and start again" gets out of it.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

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
std::string Picture()
{
    std::string head(128, '\0');
    head.replace(0, 4, "DDS ");
    head[4] = 124, head[8] = 0x0F, head[9] = 0x10, head[12] = 2, head[16] = 3;
    head[76] = 32, head[80] = 0x41, head[88] = 32, head[92] = char(0xFF);
    return head + std::string(2 * 3 * 4, 'p');
}

std::string Name(int number)
{
    char name[32];
    std::snprintf(name, sizeof name, "%016x.dds", number);
    return name;
}

// `count` pictures; with `listed` the script's list names `listed` of them
void Pictures(const fs::path& mod, int count, int listed = -1)
{
    fs::create_directories(mod / "textures");
    for (int i = 0; i < count; ++i) Write(mod / "textures" / Name(i), Picture());
    if (listed < 0) return;
    std::string list;
    for (int i = 0; i < listed; ++i) list += Name(i) + "\n";
    Write(mod / "made.txt", list);
}

// What every version kept in the tools' folders, and the menu's own files
void Tools(const fs::path& game, bool newer)
{
    const fs::path tools = game / "tools" / "hd-menus";
    Write(tools / "realesrgan/realesrgan-ncnn-vulkan.exe");
    Write(tools / "realesrgan/models/realesrgan-x4plus.bin");
    Write(tools / "realesrgan/complete");
    Write(tools / "work/in/0-colour.png");   // the first versions: always the same folders, which an upscaler that still ran could hold
    Write(tools / "work/out/0-colour.png");
    Write(tools / "python313/numpy/__init__.py");
    if (!newer) return;
    Write(tools / "realesrgan-4242-1798729647443766/realesrgan-ncnn-vulkan.exe");
    Write(tools / "python313-2/numpy/__init__.py");
    Write(tools / "python313-ncnn/ncnn/__init__.py");
    Write(tools / "python313-4242-1798729647443766/PIL/Image.py");
    Write(tools / "work/now-4242-1798729647443766/in/3-alpha.png");
    Write(tools / "work/now-4242-1798729647443766/try0/3-alpha.png");
    Write(tools / "work/now-4242-1798729647443766/words.txt");
    Write(tools / "downloads/numpy-2.6.0-cp313-cp313-win_amd64.whl.part");
    Write(tools / "realesrgan-ncnn-vulkan-20220424-windows.zip.part");
    Write(tools / "lock", "");
    Write(tools / "running.txt", "game 4242\n");
    Write(game / "data/hd-tools/lock", "");
    Write(game / "data/hd-pictures.txt", "busy\n0\n577\nMaking the pictures\n");
    Write(game / "data/hd-pictures.part");
    Write(game / "data/hd-tries.txt", "0 3\n");
}

struct Case {
    const char* name;
    std::function<void(const fs::path& game, const fs::path& mod)> make;
    HdPictures kind;
    size_t on_disk, gone;
    int left;
    const char* words;  // part of what the menu says
};

}  // namespace

int main()
{
    const fs::path root = fs::temp_directory_path() / "hd_states_test";
    const std::vector<Case> cases = {
        {"nothing at all", [](auto&, auto&) {}, HdPictures::kNone, 0, 0, -1, ""},
        {"the first version: pictures without a version or a list",
         [](auto& game, auto& mod) { Pictures(mod, 40), Tools(game, false), Write(mod / "mod.toml"); }, HdPictures::kOld, 40, 0, -1, "Your pictures (40) are from an older version."},
        {"31 December, 15:07: version 2 written before a single picture, then stopped",
         [](auto& game, auto& mod) { Pictures(mod, 0), Tools(game, true), Write(mod / "version.txt", "2\n"), Write(mod / "stopped.txt"); }, HdPictures::kOld, 0, 0, -1,
         "none is finished"},
        {"version 2 with its pictures", [](auto& game, auto& mod) { Pictures(mod, 300), Tools(game, true), Write(mod / "version.txt", "2\r\n"); }, HdPictures::kOld, 300,
         0, -1, "Your pictures (300)"},
        {"today's, cut off before the first picture",
         [](auto& game, auto& mod) { Pictures(mod, 0, 0), Tools(game, true), Write(mod / "version.txt", "3\n"), Write(mod / "unfinished.txt", "577\n"); },
         HdPictures::kSome, 0, 0, 577, "None of your pictures is finished yet. 577 are still to make."},
        {"today's, cut off in the middle",
         [](auto& game, auto& mod) { Pictures(mod, 412, 412), Tools(game, true), Write(mod / "version.txt", "3\n"), Write(mod / "unfinished.txt", "158\n570\n"), Write(mod / "unfinished.txt.part"); },
         HdPictures::kSome, 412, 0, 158, "412 of your pictures are finished and show after a restart. 158 are still to make."},
        {"the same, and the player pressed Stop",
         [](auto& game, auto& mod) {
             Pictures(mod, 412, 412), Tools(game, true), Write(mod / "version.txt", "3\n"), Write(mod / "unfinished.txt", "158\n570\n"), Write(mod / "stopped.txt");
         },
         HdPictures::kSome, 412, 0, 158, "412 of your pictures"},
        // These two were "Ready, and up to date", with no button but Delete
        {"the right version and not one picture", [](auto&, auto& mod) { Pictures(mod, 0), Write(mod / "version.txt", "3\n"); }, HdPictures::kSome, 0, 0, -1,
         "None of your pictures is finished yet."},
        {"finished once, and 70 pictures were taken away since", [](auto&, auto& mod) { Pictures(mod, 500, 570), Write(mod / "version.txt", "3\n"); }, HdPictures::kSome,
         500, 70, -1, "70 that were made are gone"},
        {"all there", [](auto& game, auto& mod) { Pictures(mod, 570, 570), Tools(game, true), Write(mod / "version.txt", "3\n"); }, HdPictures::kReady, 570, 0, -1, ""},
        {"a half written number", [](auto&, auto& mod) { Pictures(mod, 5, 5), Write(mod / "version.txt", "3\n"), Write(mod / "unfinished.txt", ""); }, HdPictures::kSome, 5,
         0, -1, "The rest is still to make."},
    };
    for (const Case& each : cases) {
        fs::remove_all(root);
        const fs::path game = root / "game", mod = game / "mods" / "hd-menus";
        Write(game / "sf3tsoereborn.exe");
        Write(game / "data/settings.toml");
        Write(game / "mods/mods.toml");
        Write(game / "tools/hd-menus/my notes.txt");
        each.make(game, mod);
        const HdState state = HdPicturesIn(mod, "3");
        const std::string words = HdStateWords(state);
        const bool right = state.kind == each.kind && state.on_disk == each.on_disk && state.gone == each.gone && state.left == each.left &&
                           words.find(each.words) != std::string::npos && (*each.words || words.empty());
        if (!right) std::printf("%s: kind %d, %zu found, %zu gone, %d left, \"%s\"\n", each.name, int(state.kind), state.on_disk, state.gone, state.left, words.c_str());
        CHECK(right);
        CHECK(state.stopped == fs::exists(mod / "stopped.txt"));

        // The way out of it: what the button deletes leaves nothing of ours, so the next start is a PC's first.
        std::string problem;
        const HdFiles ours = OurHdFiles(game / "mods", game);
        CHECK(DeleteHdFiles(ours, &problem) == 0);
        const HdState after = HdPicturesIn(mod, "3");
        size_t rest = 0;
        for (const auto& file : fs::recursive_directory_iterator(game)) rest += file.is_regular_file();
        const bool clean = after.kind == HdPictures::kNone && !fs::exists(mod) && !fs::exists(game / "data/hd-tools") && rest == 4 &&
                           fs::exists(game / "tools/hd-menus/my notes.txt");
        if (!clean) {
            std::printf("%s: after Delete, %zu files are left:\n", each.name, rest);
            for (const auto& file : fs::recursive_directory_iterator(game))
                if (file.is_regular_file()) std::printf("  %s\n", file.path().lexically_relative(game).generic_string().c_str());
        }
        CHECK(clean);
    }
    fs::remove_all(root);

    // Somebody's own pictures in the folder: "Delete them" leaves those and a list that says that none is ours. That's nothing of ours.
    {
        const fs::path mod = root / "mods" / "hd-menus";
        Pictures(mod, 3, 0);
        CHECK(HdPicturesIn(mod, "3").kind == HdPictures::kNone && HdPicturesIn(mod, "3").others == 3 && HdPicturesIn(mod, "3").on_disk == 0);
        HdState one;
        one.kind = HdPictures::kSome, one.on_disk = 1, one.left = 1;
        CHECK(HdStateWords(one) == "1 of your pictures is finished and shows after a restart. 1 is still to make.");
        fs::remove_all(root);
    }

    // It starts by itself with the game until three starts in a row have brought no new picture. Then it waits for the player.
    HdTries tries = ReadHdTries("");
    CHECK(MayStartByItself(tries, 0) && MayStartByItself(tries, 0) && MayStartByItself(tries, 0) && !MayStartByItself(tries, 0) && !MayStartByItself(tries, 0));
    CHECK(WriteHdTries(tries) == "0 3\n" && ReadHdTries("0 3\n").tries == 3 && ReadHdTries("412 2\r\n").pictures == 412);
    CHECK(MayStartByItself(tries, 1) && tries.tries == 1 && tries.pictures == 1);  // one new picture, and it counts anew
    tries = ReadHdTries("412 3\n");
    CHECK(!MayStartByItself(tries, 412) && !MayStartByItself(tries, 400) && MayStartByItself(tries, 401));
    for (const char* broken : {"x", "12", "12 x", " ", "-1 -1", "5 -2"}) CHECK(ReadHdTries(broken).tries == 0);
    CHECK(std::string(HdWaitingNote(HdWaits::kStopped)).find("GO ON") != std::string::npos && !*HdWaitingNote(HdWaits::kNo));
    CHECK(*HdWaitingNote(HdWaits::kGaveUp) && *HdWaitingNote(HdWaits::kOld));

    // A script that a game left behind, and one in a window of the player's, which is theirs to close
    CHECK(ScriptOfAGame("game 4242\n") == 4242u && ScriptOfAGame("game 4242\r\n") == 4242u && !ScriptOfAGame("window 4242\n"));
    CHECK(!ScriptOfAGame("") && !ScriptOfAGame("game \n") && !ScriptOfAGame("game 12x\n") && !ScriptOfAGame("game 0\n") && !ScriptOfAGame("game -5\n"));

    // The report begins with the state, in five lines
    HdReportFacts facts;
    facts.game_version = "34 of Jan  1 2027", facts.tool_version = "3", facts.graphics = "setting any, runs on Vulkan";
    facts.cards = "NVIDIA Quadro T1000 with Max-Q Design 3935 MB, Intel(R) UHD Graphics 128 MB";
    facts.pictures = {HdPictures::kSome, 412, 2, 0, 158, 570, "3", true};
    facts.on = false, facts.now = "not running", facts.log_age = 200;
    const std::string log = "18:00:00 2026-12-31, HD pictures, version 3\n18:00:05 graphics cards: 0 NVIDIA Quadro T1000, 1 Intel(R) UHD Graphics\n"
                            "18:00:09 the upscaler picks the card, realesrgan-x4plus, parts 100: 0 good, 0 broken, 2 still to do. vkAllocateMemory failed -2\n"
                            "18:01:00 card 0, realesr-animevideov3, parts 64: 28 good, 0 broken, 0 still to do. \n"
                            "18:02:00 41.2% of all, picture 230 of 570 (menus), about 12 minutes left\n";
    facts.log = log;
    const std::string head = HdReportHead(facts);
    CHECK(std::ranges::count(head, '\n') == 5);
    CHECK(head.starts_with("1 Version: game 34 of Jan  1 2027, tool 3, pictures made by 3\n2 Graphics: setting any, runs on Vulkan; cards: NVIDIA Quadro T1000"));
    CHECK(head.find("the AI tool saw: 0 NVIDIA Quadro T1000, 1 Intel(R) UHD Graphics\n3 Pictures: some; 412 made and found, 2 listed as made but gone, 158 still to make of 570; "
                    "SWITCHED OFF in the menu, stopped by the player\n") != std::string::npos);
    CHECK(head.find("\n4 Last error: 18:00:09 the upscaler picks the card, realesrgan-x4plus, parts 100: 0 good, 0 broken, 2 still to do. vkAllocateMemory failed -2\n") !=
          std::string::npos);
    CHECK(head.ends_with("5 Last step: 18:02:00 41.2% of all, picture 230 of 570 (menus), about 12 minutes left (log written 3 minutes ago); now: not running\n"));
    HdReportFacts none;
    none.now = "not running";
    const std::string empty = HdReportHead(none);
    CHECK(std::ranges::count(empty, '\n') == 5 && empty.find("4 Last error: there's no log\n5 Last step: none; now: not running\n") != std::string::npos);
    CHECK(empty.find("3 Pictures: none; 0 made and found, 0 listed as made but gone, none known to be missing; switched on\n") != std::string::npos);
    facts.log = "18:00:00 start\n18:00:01 STOPPED: The AI upscaler couldn't be downloaded.\n18:00:02 Traceback (most recent call last):\n  File x\nOSError: y\n";
    CHECK(HdReportHead(facts).find("4 Last error: 18:00:02 Traceback (most recent call last):\n5 Last step: 18:00:02 Traceback") != std::string::npos);

    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
