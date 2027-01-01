// The part of hd_pictures.h that needs neither Windows nor the engine.
#include "menu/hd_pictures.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <string>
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

HdTries ReadHdTries(std::string_view file)
{
    HdTries tries;
    const size_t space = file.find(' ');
    if (space == std::string_view::npos) return tries;
    const std::string_view first = file.substr(0, space), second = file.substr(space + 1, file.find_first_of("\r\n", space) - space - 1);
    size_t pictures = 0;
    int count = 0;
    if (std::from_chars(first.data(), first.data() + first.size(), pictures).ec != std::errc() ||
        std::from_chars(second.data(), second.data() + second.size(), count).ec != std::errc() || count < 0)
        return tries;
    return {pictures, count};
}

std::string WriteHdTries(const HdTries& tries) { return std::to_string(tries.pictures) + " " + std::to_string(tries.tries) + "\n"; }

bool MayStartByItself(HdTries& tries, size_t pictures_now)
{
    if (pictures_now > tries.pictures) tries.tries = 0;  // the last start got somewhere
    tries.pictures = pictures_now;
    if (tries.tries >= kHdTries) return false;
    ++tries.tries;
    return true;
}

const char* HdWaitingNote(HdWaits why)
{
    switch (why) {
    case HdWaits::kOld: return "HD PICTURES NEED AN UPDATE:  ESC, EXTRAS";
    case HdWaits::kStopped: return "HD PICTURES AREN'T FINISHED, AS YOU STOPPED THEM:  ESC, EXTRAS, GO ON";
    case HdWaits::kGaveUp: return "HD PICTURES DIDN'T GET ON IN 3 STARTS:  ESC, EXTRAS";
    default: return "";
    }
}

std::optional<uint32_t> ScriptOfAGame(std::string_view running)
{
    constexpr std::string_view kGame = "game ";
    if (!running.starts_with(kGame)) return {};
    running.remove_prefix(kGame.size());
    running = running.substr(0, running.find_first_of(" \r\n"));
    uint32_t number = 0;
    const auto [end, error] = std::from_chars(running.data(), running.data() + running.size(), number);
    if (error != std::errc() || end != running.data() + running.size() || !number) return {};
    return number;
}

namespace {

// The log's lines with their time in front; those of a mistake in the script have none and belong to the line before.
std::vector<std::string_view> TimedLines(std::string_view log)
{
    std::vector<std::string_view> lines;
    while (!log.empty()) {
        const size_t end = std::min(log.find('\n'), log.size());
        std::string_view line = log.substr(0, end);
        log.remove_prefix(std::min(end + 1, log.size()));
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        if (line.size() > 9 && std::isdigit(static_cast<unsigned char>(line[0])) && line[2] == ':' && line[5] == ':') lines.push_back(line);
    }
    return lines;
}

std::string Short(std::string_view line, size_t length = 200)
{
    return std::string(line.substr(0, length)) + (line.size() > length ? "..." : "");
}

std::string Ago(long long seconds)
{
    if (seconds < 0) return "";
    if (seconds < 120) return std::to_string(seconds) + " seconds ago";
    if (seconds < 7200) return std::to_string(seconds / 60) + " minutes ago";
    if (seconds < 172800) return std::to_string(seconds / 3600) + " hours ago";
    return std::to_string(seconds / 86400) + " days ago";
}

}  // namespace

std::string HdReportHead(const HdReportFacts& facts)
{
    const HdState& have = facts.pictures;
    constexpr const char* kKinds[] = {"none", "from an older version", "some", "all"};
    const auto lines = TimedLines(facts.log);
    // What the upscaler itself saw, which can be fewer cards than the PC has
    std::string_view saw, error;
    for (const auto line : lines) {
        constexpr std::string_view kCards = "graphics cards: ";
        if (const size_t at = line.find(kCards); at != std::string_view::npos) saw = line.substr(at + kCards.size());
        const std::string_view text = line.substr(9);
        const auto has = [text](std::string_view words) { return text.find(words) != std::string_view::npos; };
        const bool broken = has(" broken,") && !has(" 0 broken,");  // "12 good, 0 broken, 3 still to do" is no error
        if (text.starts_with("STOPPED: ") || text.starts_with("Traceback") || has(" failed") || has("stuck") || has("couldn't") || broken) error = line;
    }
    std::string head = "1 Version: game " + facts.game_version + ", tool " + facts.tool_version + ", pictures made by " +
                       (have.version.empty() ? "none" : have.version) + "\n";
    head += "2 Graphics: " + (facts.graphics.empty() ? "not known" : facts.graphics) + "; cards: " + (facts.cards.empty() ? "not known" : facts.cards) +
            "; the AI tool saw: " + (saw.empty() ? "not yet known" : Short(saw, 120)) + "\n";
    head += "3 Pictures: " + std::string(kKinds[static_cast<int>(have.kind)]) + "; " + std::to_string(have.on_disk) + " made and found, " +
            std::to_string(have.gone) + " listed as made but gone, " +
            (have.left >= 0 ? std::to_string(have.left) + " still to make" + (have.total >= 0 ? " of " + std::to_string(have.total) : "") : "none known to be missing") +
            (have.others ? ", " + std::to_string(have.others) + " not ours" : "") + "; " + (facts.on ? "switched on" : "SWITCHED OFF in the menu") +
            (facts.shown ? "" : ", not shown in this run") + (have.stopped ? ", stopped by the player" : "") + "\n";
    head += "4 Last error: " + (error.empty() ? std::string(facts.log_age < 0 ? "there's no log" : "none in the log") : Short(error)) + "\n";
    head += "5 Last step: " + (lines.empty() ? std::string("none") : Short(lines.back())) +
            (facts.log_age >= 0 ? " (log written " + Ago(facts.log_age) + ")" : "") + "; now: " + facts.now + "\n";
    return head;
}

}  // namespace sf3tsoereborn::menu
