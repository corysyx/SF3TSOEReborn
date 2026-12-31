// Which files scripts/hd_menus.py has made, and nothing else: "Delete HD pictures" may only take those. Needs neither Windows nor the engine.
#include "menu/hd_pictures.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <fstream>
#include <iterator>
#include <functional>
#include <set>
#include <string>
#include <string_view>
#include <system_error>

namespace sf3tsoereborn::menu {
namespace {

namespace fs = std::filesystem;

// Of the thing itself and not of what it points to. A link or a junction is neither a file nor a folder here, so it's never followed or taken.
fs::file_type Kind(const fs::path& path)
{
    std::error_code error;
    const auto status = fs::symlink_status(path, error);
    return error ? fs::file_type::none : status.type();
}

std::vector<fs::path> Inside(const fs::path& folder)
{
    std::vector<fs::path> found;
    std::error_code error;
    for (fs::directory_iterator each(folder, error), end; !error && each != end; each.increment(error)) found.push_back(each->path());
    return found;
}

std::string Name(const fs::path& path)
{
    const auto text = path.filename().u8string();
    return {text.begin(), text.end()};
}

bool Take(HdFiles& ours, const fs::path& file)
{
    if (Kind(file) != fs::file_type::regular) return false;
    std::error_code error;
    const auto size = fs::file_size(file, error);
    if (!error) ours.bytes += size;
    ours.files.push_back(file);
    return true;
}

// A folder that only the script fills
void TakeAll(HdFiles& ours, const fs::path& folder)
{
    if (Kind(folder) != fs::file_type::directory) return;
    ours.folders.push_back(folder);
    for (const auto& each : Inside(folder)) {
        if (Kind(each) == fs::file_type::directory) TakeAll(ours, each);
        else Take(ours, each);
    }
}

// The script puts numbers behind a name when the first one is taken: realesrgan-1234-5678
std::string WithoutNumbers(std::string name)
{
    for (;;) {
        const size_t dash = name.rfind('-');
        if (dash == std::string::npos || dash + 1 == name.size() || name.find_first_not_of("0123456789", dash + 1) != std::string::npos) return name;
        name.resize(dash);
    }
}

void TakeUpscaler(HdFiles& ours, const fs::path& folder)
{
    ours.folders.push_back(folder);
    for (const auto& each : Inside(folder)) {
        const std::string name = Name(each);
        if (name == "models" && Kind(each) == fs::file_type::directory) {
            ours.folders.push_back(each);
            for (const auto& model : Inside(each))
                if (model.extension() == ".param" || model.extension() == ".bin") Take(ours, model);
        } else if (name.starts_with("realesrgan-ncnn-vulkan") || name.starts_with("vcomp") || name == "complete") {
            Take(ours, each);
        }
    }
}

void TakeTools(HdFiles& ours, const fs::path& folder)
{
    if (Kind(folder) != fs::file_type::directory) return;
    ours.folders.push_back(folder);
    for (const auto& each : Inside(folder)) {
        const std::string name = Name(each);
        if (Kind(each) != fs::file_type::directory) {
            const bool zip = name.starts_with("realesrgan-ncnn-vulkan-") && (name.ends_with(".zip") || name.ends_with(".zip.part"));
            if (zip || name == "lock" || name == "running.txt") Take(ours, each);
            continue;
        }
        std::string plain = WithoutNumbers(name);
        if (plain.ends_with("-ncnn")) plain.resize(plain.size() - 5);
        const bool python = plain.size() > 6 && plain.starts_with("python") && plain.find_first_not_of("0123456789", 6) == std::string::npos;
        if (plain == "realesrgan") TakeUpscaler(ours, each);
        else if (python || plain == "work" || plain == "trial" || plain == "downloads") TakeAll(ours, each);
    }
}

bool PictureName(const std::string& name, std::string_view end)
{
    return name.size() == 16 + end.size() && name.ends_with(end) && name.find_first_not_of("0123456789abcdef") == 16;
}

// As write_dds() in the script begins one: plain dots, and exactly as long as they need
bool LooksLikeOurs(const fs::path& file)
{
    std::array<unsigned char, 128> head{};
    std::ifstream in(file, std::ios::binary);
    if (!in.read(reinterpret_cast<char*>(head.data()), head.size())) return false;
    const auto number = [&head](size_t at) {
        return uint32_t(head[at]) | uint32_t(head[at + 1]) << 8 | uint32_t(head[at + 2]) << 16 | uint32_t(head[at + 3]) << 24;
    };
    std::error_code error;
    const uint64_t dots = uint64_t(number(12)) * number(16);
    return !std::memcmp(head.data(), "DDS ", 4) && number(8) == 0x100F && number(80) == 0x41 && number(88) == 32 && number(92) == 0xFF &&
           fs::file_size(file, error) == 128 + dots * 4 && !error;
}

void TakePictures(HdFiles& ours, const fs::path& folder)
{
    if (Kind(folder) != fs::file_type::directory) return;
    const auto textures = folder / "textures";
    // The script's own list. Pictures from before there was one are known by their look.
    const bool listed = Kind(folder / "made.txt") == fs::file_type::regular;
    std::set<std::string> made;
    if (listed) {
        std::ifstream in(folder / "made.txt");
        made = {std::istream_iterator<std::string>(in), {}};
    }
    bool foreign = Kind(textures) != fs::file_type::directory && Kind(textures) != fs::file_type::not_found;
    if (Kind(textures) == fs::file_type::directory) {
        for (const auto& each : Inside(textures)) {
            const std::string name = Name(each);
            const bool picture = PictureName(name, ".dds") && (!listed || made.contains(name)) && LooksLikeOurs(each);
            if (picture && Take(ours, each)) ++ours.pictures;
            else if (picture || !PictureName(name, ".part") || !Take(ours, each)) foreign = true;
        }
        ours.folders.push_back(textures);
    }
    for (const char* name : {"version.txt", "left-as-they-are.txt", "unfinished.txt", "stopped.txt"}) Take(ours, folder / name);
    // Somebody's own pictures still need these two: the game takes no folder without mod.toml, and the list says that they aren't ours.
    if (!foreign)
        for (const char* name : {"mod.toml", "made.txt"}) Take(ours, folder / name);
    ours.folders.push_back(folder);
}

std::string Line(const fs::path& file)
{
    std::error_code error, other;
    const auto size = fs::file_size(file, error);
    const auto time = fs::last_write_time(file, other);
    if (error || other) return {};
    const auto path = file.generic_u8string();
    return std::to_string(size) + " " + std::to_string(time.time_since_epoch().count()) + " " + std::string(path.begin(), path.end());
}

}  // namespace

std::string ListHdFiles(const HdFiles& ours)
{
    std::string list;
    for (const auto& file : ours.files)
        if (const std::string line = Kind(file) == fs::file_type::regular ? Line(file) : std::string(); !line.empty()) list += line + "\n";
    return list;
}

HdFiles ListedHdFiles(const HdFiles& now, std::string_view list)
{
    std::set<std::string, std::less<>> lines;
    while (!list.empty()) {
        const size_t end = std::min(list.find('\n'), list.size());
        lines.emplace(list.substr(0, end && list[end - 1] == '\r' ? end - 1 : end));
        list.remove_prefix(std::min(end + 1, list.size()));
    }
    HdFiles some{.files = {}, .folders = now.folders};
    for (const auto& file : now.files)
        if (const std::string line = Line(file); !line.empty() && lines.contains(line)) some.files.push_back(file);
    return some;
}

HdFiles OurHdFiles(const fs::path& mods, const fs::path& game)
{
    HdFiles ours;
    // Somewhere else than where they should be, when a folder on the way is a link: hands off.
    const auto there = [](const fs::path& base, const fs::path& below) {
        std::error_code error;
        const auto real = fs::weakly_canonical(base / below, error);
        const auto wanted = error ? fs::path() : fs::weakly_canonical(base, error);
        return !error && real == wanted / below;
    };
    if (there(mods, "hd-menus")) TakePictures(ours, mods / "hd-menus");
    for (const fs::path& below : {fs::path("tools") / "hd-menus", fs::path("data") / "hd-tools"})
        if (there(game, below)) TakeTools(ours, game / below);
    for (const char* name : {"hd-pictures.txt", "hd-pictures.part"})
        if (there(game, "data")) Take(ours, game / "data" / name);
    return ours;
}

size_t DeleteHdFiles(const HdFiles& ours, std::string* first_problem)
{
    size_t left = 0;
    for (const auto& file : ours.files) {
        std::error_code error;
        if (Kind(file) == fs::file_type::regular) {  // still, and no link in its place by now
            fs::permissions(file, fs::perms::owner_write, fs::perm_options::add, error);  // Windows doesn't delete a read-only file
            fs::remove(file, error);
        }
        if (Kind(file) != fs::file_type::regular) continue;
        if (!left++ && first_problem) *first_problem = Name(file) + ": " + error.message();
    }
    // The innermost first. This never takes a folder that something is still in.
    auto folders = ours.folders;
    std::ranges::sort(folders, [](const fs::path& a, const fs::path& b) { return a.native().size() > b.native().size(); });
    for (const auto& folder : folders) {
        std::error_code error;
        if (Kind(folder) == fs::file_type::directory && fs::is_empty(folder, error)) fs::remove(folder, error);
    }
    return left;
}

}  // namespace sf3tsoereborn::menu
