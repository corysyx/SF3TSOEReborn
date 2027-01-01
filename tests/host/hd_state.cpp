// hd_state <game folder> [--delete]: what the game's menu would say of the HD pictures there, and with --delete what the button
// "Delete HD pictures and start again" takes away. For checks of scripts/hd_menus.py in real folders; see docs/hd-menus.md.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>

#include "menu/hd_pictures.h"

using namespace sf3tsoereborn::menu;

int main(int count, char** words)
{
    if (count < 2) return 2;
    const std::filesystem::path game = words[1];
    if (count > 2 && !std::strcmp(words[2], "--delete")) {
        std::string problem;
        const HdFiles ours = OurHdFiles(game / "mods", game);
        const size_t left = DeleteHdFiles(ours, &problem);
        std::printf("deleted %zu files, %zu left %s\n", ours.files.size() - left, left, problem.c_str());
    }
    const HdState state = HdPicturesIn(game / "mods" / "hd-menus", "3");
    constexpr const char* kKinds[] = {"none", "old", "some", "ready"};
    std::ifstream in(game / "data" / "hd-tries.txt", std::ios::binary);
    HdTries tries = ReadHdTries(std::string{std::istreambuf_iterator<char>(in), {}});
    const bool may = MayStartByItself(tries, state.on_disk);
    const bool wants = state.kind == HdPictures::kOld || state.kind == HdPictures::kSome;
    std::printf("%s found=%zu gone=%zu left=%d total=%d version=%s%s starts=%s | %s\n", kKinds[static_cast<int>(state.kind)], state.on_disk, state.gone,
                state.left, state.total, state.version.empty() ? "none" : state.version.c_str(), state.stopped ? " stopped" : "",
                !wants ? "no" : state.stopped ? "no:stopped" : may ? "yes" : "no:gave-up", HdStateWords(state).c_str());
    return 0;
}
