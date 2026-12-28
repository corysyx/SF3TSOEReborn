// The part of hd_pictures.h that needs neither Windows nor the engine.
#include "menu/hd_pictures.h"

#include <charconv>

namespace sf3tsoereborn::menu {

std::optional<HdProgress> ReadProgress(std::string_view file)
{
    std::string_view lines[4];
    for (auto& line : lines) {
        const size_t end = file.find('\n');
        if (end == std::string_view::npos) return {};
        line = file.substr(0, end);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        file.remove_prefix(end + 1);
    }
    HdProgress progress;
    if (lines[0] == "busy") progress.state = HdProgress::kBusy;
    else if (lines[0] == "done") progress.state = HdProgress::kDone;
    else if (lines[0] == "failed") progress.state = HdProgress::kFailed;
    else return {};
    const auto number = [](std::string_view text, int& out) {
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), out);
        return error == std::errc() && end == text.data() + text.size() && out >= 0;
    };
    if (!number(lines[1], progress.done) || !number(lines[2], progress.total)) return {};
    progress.text = lines[3];
    return progress;
}

}  // namespace sf3tsoereborn::menu
