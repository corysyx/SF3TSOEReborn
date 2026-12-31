// The part of hd_pictures.h that needs neither Windows nor the engine.
#include "menu/hd_pictures.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <vector>

constexpr size_t kLast = 30, kFirst = 14, kLineLength = 260;  // ShortLog: how many lines of the end and of the start, and how long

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
    if (const size_t end = file.find('\n'); end != std::string_view::npos) {
        progress.help = file.substr(0, end);
        file.remove_prefix(end + 1);
        if (const size_t last = file.find_first_of("\r\n"); last != std::string_view::npos)
            if (int part = 0; number(file.substr(0, last), part) && part <= 1000) progress.part = float(part) / 1000;
    }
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
    std::vector<std::string> entries;  // the lines that belong together, as those of a mistake in the script: only the first begins with the time
    std::vector<size_t> lines;
    while (!log.empty()) {
        const size_t end = std::min(log.find('\n'), log.size());
        std::string_view line = log.substr(0, end);
        log.remove_prefix(std::min(end + 1, log.size()));
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        const bool begins = line.size() > 8 && std::isdigit(static_cast<unsigned char>(line[0])) && line[2] == ':' && line[5] == ':';
        const std::string text = std::string(line.substr(0, kLineLength)) + (line.size() > kLineLength ? "..." : "") + "\n";
        if (begins || entries.empty()) {
            entries.push_back(text);
            lines.push_back(1);
        } else if (lines.back() < kLast) {
            entries.back() += text;
            ++lines.back();
        }
    }
    std::string out;
    size_t from = entries.size(), used = 0;
    while (from > 0 && used + lines[from - 1] <= kLast) used += lines[--from], out += entries[from];
    if (from == 0) return out;
    out += "...\nThe start of the log:\n";
    for (size_t i = 0; i < std::min(from, kFirst); ++i) out += entries[i];
    return out;
}

}  // namespace sf3tsoereborn::menu
