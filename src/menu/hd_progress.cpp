// The part of hd_pictures.h that needs neither Windows nor the engine.
#include "menu/hd_pictures.h"

#include <charconv>

// ShortLog keeps this much of the start and of the end
constexpr size_t kStart = 1500, kEnd = 4500;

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
    if (const size_t end = file.find('\n'); end != std::string_view::npos) progress.help = file.substr(0, end);
    if (!progress.help.empty() && progress.help.back() == '\r') progress.help.pop_back();
    return progress;
}

std::string PythonFromPlayBat(std::string_view file)
{
    for (size_t from = 0; (from = file.find('"', from)) != std::string_view::npos;) {
        const size_t end = file.find_first_of("\"\n", from + 1);
        if (end == std::string_view::npos) break;
        const std::string_view text = file.substr(from + 1, end - from - 1);
        if (file[end] == '"' && text.ends_with(".exe")) return std::string(text);
        from = end + 1;
    }
    return {};
}

std::string ShortLog(std::string_view log)
{
    if (log.size() <= kStart + kEnd) return std::string(log);
    const size_t start = log.rfind('\n', kStart), end = log.find('\n', log.size() - kEnd);
    return std::string(log.substr(0, start == std::string_view::npos ? kStart : start)) + "\n...\n" +
           std::string(log.substr(end == std::string_view::npos ? log.size() - kEnd : end + 1));
}

}  // namespace sf3tsoereborn::menu
