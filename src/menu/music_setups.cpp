#include "menu/music_setups.h"

#include <algorithm>
#include <fstream>
#include <functional>
#include <set>
#include <utility>

#include "colours/colour_editor.h"

namespace sf3tsoereborn::menu {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view kBegin = "music-setups", kNoName = "SETUP", kNoList = "PLAYLIST";
constexpr int kVersion = 1;

bool Digits(std::string_view text) { return !text.empty() && std::ranges::all_of(text, [](char c) { return c >= '0' && c <= '9'; }); }
// The first word of a line that a newer version may have added
bool Word(std::string_view text)
{
    const auto may = [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; };
    return !text.empty() && text.size() <= 20 && std::ranges::all_of(text, may);
}
bool Plain(std::string_view line) { return std::ranges::all_of(line, [](char c) { return c >= ' ' && c <= '~'; }); }

// The name, or with a number after it as long as it's taken. It stays as long as a name may be.
std::string Free(std::string_view wanted, std::string_view or_else, const std::function<bool(const std::string&)>& taken)
{
    std::string name = NameFrom(wanted);
    if (name.empty()) name = or_else;
    const std::string base = name;
    for (int number = 2; taken(name); ++number) {
        const std::string end = " " + std::to_string(number);
        name = base.substr(0, kNameLength - end.size());
        while (name.ends_with(' ')) name.pop_back();
        name += end;
    }
    return name;
}

bool Has(const MusicSetups& setups, std::string_view name)
{
    return std::ranges::find(setups.setups, name, &MusicSetup::name) != setups.setups.end();
}

std::string Block(const MusicSetup& setup, bool shared)
{
    MusicOptions options = setup.options;
    if (shared) options.advanced = false, options.sort = Sort::kName;
    std::string text = "setup " + setup.name + "\nchoice " + ToText(setup.choice) + "\noptions " + ToText(options) + "\n";
    for (const std::string& line : setup.more) text += line + "\n";
    return text + "end\n";
}

fs::path With(fs::path file, const char* end) { return file += end; }

// Never more of a file than we would take: a friend's may be anything. Nothing: it can't be read, or it's empty.
struct Read {
    std::optional<std::string> text;
    bool too_big = false;
};
Read TextOf(const fs::path& file, size_t most)
{
    std::ifstream in(file, std::ios::binary);
    if (!in) return {};
    std::string text(most + 1, '\0');
    in.read(text.data(), std::streamsize(text.size()));
    text.resize(size_t(std::max<std::streamsize>(in.gcount(), 0)));
    if (text.size() > most) return {std::nullopt, true};
    if (text.empty()) return {};
    return {std::move(text), false};
}

SetupsText From(const fs::path& file, size_t most, bool* too_big = nullptr)
{
    const Read read = TextOf(file, most);
    if (too_big) *too_big = read.too_big;
    return read.text ? MusicSetupsFrom(*read.text) : SetupsText{};
}

// Whole or not at all. `backup`: the one that's there is good, and stays as "<file>.bak"; a broken one never takes the place of a good backup.
bool Write(const fs::path& file, const std::string& text, size_t most, bool backup)
{
    // What we wouldn't read again mustn't take the place of what we can.
    if (text.size() > most || !MusicSetupsFrom(text).Whole()) return false;
    std::error_code error;
    fs::create_directories(file.parent_path(), error);
    const fs::path fresh = With(file, ".new");
    {
        std::ofstream out(fresh, std::ios::binary);
        out << text;
        out.close();
        if (!out) {
            fs::remove(fresh, error);
            return false;
        }
    }
    // The disk may have been full without saying so.
    if (const Read back = TextOf(fresh, most); !back.text || *back.text != text) {
        fs::remove(fresh, error);
        return false;
    }
    if (backup) fs::copy_file(file, With(file, ".bak"), fs::copy_options::overwrite_existing, error);
    error.clear();
    fs::rename(fresh, file, error);
    if (error) {
        std::error_code ignored;
        fs::remove(fresh, ignored);
    }
    return !error;
}

}  // namespace

std::string ToText(const MusicSetups& setups, const SetupChange* begun)
{
    std::string text = std::string(kBegin) + " 1\n";
    if (Has(setups, setups.current)) text += "current " + setups.current + "\n";
    if (begun && Has(setups, begun->next))
        text += "next " + begun->next + "\nwas-choice " + ToText(begun->choice) + "\nwas-options " + ToText(begun->options) + "\nnew-options " +
                ToText(begun->after) + "\n";
    for (const MusicSetup& setup : setups.setups) text += Block(setup, false);
    // The last line says how many there are: a file that ends before it was cut off, also when it ends between two setups.
    return text + "setups " + std::to_string(setups.setups.size()) + "\n";
}

std::string SharedText(const MusicSetup& setup) { return std::string(kBegin) + " 1\n" + Block(setup, true) + "setups 1\n"; }

SetupsText MusicSetupsFrom(std::string_view text)
{
    SetupsText read;
    // Zeros are what a file is full of after the power went. Nothing of ours has them.
    if (text.find('\0') != std::string_view::npos) return read;
    std::optional<MusicSetup> open;  // the one whose lines these are
    bool skipping = false, first = true, has_choice = false, has_options = false;
    std::string current, next;
    SetupChange begun;
    size_t blocks = 0;  // that began, whatever became of them
    const auto leave_out = [&] {
        open.reset();
        skipping = true;
        ++read.left_out;
    };
    while (!text.empty()) {
        std::string_view line = text.substr(0, text.find('\n'));
        text.remove_prefix(std::min(line.size() + 1, text.size()));
        while (line.ends_with('\r') || line.ends_with(' ')) line.remove_suffix(1);
        if (line.empty()) continue;
        const std::string_view word = line.substr(0, line.find(' '));
        const std::string_view rest = word.size() < line.size() ? line.substr(word.size() + 1) : std::string_view();
        if (first) {
            if (word != kBegin) return read;
            read.ours = true;
            first = false;
            // A number after ours: its writer knows something that we don't, and what we'd write back could lose it.
            read.newer = Digits(rest) && (rest.size() > 4 || std::stoi(std::string(rest)) > kVersion);
            continue;
        }
        if (word == "setups" && !open) {
            // Only as the very last line, and only with the right number, is it the end of a whole file.
            const bool last = text.find_first_not_of(" \r\n") == std::string_view::npos;
            read.closed = last && Digits(rest) && rest.size() < 4 && size_t(std::stoi(std::string(rest))) == blocks;
            skipping = false;
            continue;
        }
        read.closed = false;
        if (word == "setup") {
            ++blocks;
            if (open) ++read.left_out;  // the one before has no end: it was cut off
            open.reset();
            skipping = false;
            has_choice = has_options = false;
            if (!Plain(line) || read.setups.setups.size() >= kMostSetups) {
                leave_out();
                continue;
            }
            open.emplace();
            open->name = Free(rest, kNoName, [&](const std::string& name) { return Has(read.setups, name); });
            continue;
        }
        if (skipping) continue;
        if (!open) {
            if (word == "current" && Plain(line)) current = NameFrom(rest);
            if (word == "next" && Plain(line)) next = NameFrom(rest);
            if (word == "was-choice" && Plain(line)) begun.choice = MusicChoiceFrom(rest);
            if (word == "was-options" && Plain(line)) begun.options = MusicOptionsFrom(rest).value_or(MusicOptions{});
            if (word == "new-options" && Plain(line)) begun.after = MusicOptionsFrom(rest).value_or(MusicOptions{});
            continue;
        }
        // Something that isn't text in the middle of one: it's damaged, and half a setup would silently play other songs.
        if (!Plain(line)) {
            leave_out();
            continue;
        }
        if (word == "end") {
            read.setups.setups.push_back(std::move(*open));
            open.reset();
        } else if (word == "choice") {
            if (!std::exchange(has_choice, true)) open->choice = MusicChoiceFrom(rest);
        } else if (word == "options") {
            if (has_options) continue;
            if (auto options = MusicOptionsFrom(rest)) open->options = std::move(*options), has_options = true;
        } else if (Word(word) && open->more.size() < kMostMore && line.size() <= kMoreLength) {
            open->more.emplace_back(line);
        }
    }
    if (open) ++read.left_out;
    if (Has(read.setups, current)) read.setups.current = std::move(current);
    if (Has(read.setups, next)) {
        begun.next = std::move(next);
        read.begun = std::move(begun);
    }
    return read;
}

bool SaveMusicSetups(const fs::path& file, const MusicSetups& setups, const SetupChange* begun)
{
    const SetupsText there = From(file, kSetupsBytes);
    if (there.newer) return false;  // a newer version's: not ours to write over
    return Write(file, ToText(setups, begun), kSetupsBytes, there.Whole());
}
bool SaveShared(const fs::path& file, const MusicSetup& setup) { return Write(file, SharedText(setup), kSharedBytes, false); }

SavedSetups ReadMusicSetups(const fs::path& file)
{
    // Who takes the file away wants to start afresh, so then the backup doesn't count.
    if (std::error_code error; !fs::exists(file, error)) return {};
    bool too_big = false;
    SetupsText here = From(file, kSetupsBytes, &too_big);
    // Not a broken one: somebody made it so, and it stays as it is.
    if (too_big) return {SavedSetups::kTooBig, {}, 0};
    if (here.newer) return {SavedSetups::kNewer, std::move(here.setups), here.left_out};
    if (here.Whole()) return {SavedSetups::kFile, std::move(here.setups), 0, std::move(here.begun)};
    SetupsText before = From(With(file, ".bak"), kSetupsBytes);
    if (before.Whole() && !before.newer) return {SavedSetups::kBackup, std::move(before.setups), 0, std::move(before.begun)};
    // Neither is whole: what can be read, and it says so. At least one is said to be missing when only the last line is.
    if (here.ours) return {SavedSetups::kFile, std::move(here.setups), std::max(here.left_out, size_t(1)), std::move(here.begun)};
    if (before.ours && !before.newer)
        return {SavedSetups::kBackup, std::move(before.setups), std::max(before.left_out, size_t(1)), std::move(before.begun)};
    return {SavedSetups::kBroken, {}, 0};
}

SavedSetups ReadShared(const fs::path& file)
{
    if (std::error_code error; !fs::is_regular_file(file, error)) return {};
    bool too_big = false;
    SetupsText here = From(file, kSharedBytes, &too_big);
    if (too_big) return {SavedSetups::kTooBig, {}, 0};
    if (!here.ours) return {SavedSetups::kBroken, {}, 0};
    here.setups.current.clear();  // which one a friend last used says nothing here
    return {SavedSetups::kFile, std::move(here.setups), here.left_out};
}

const MusicSetup* FindSetup(const MusicSetups& setups, std::string_view name)
{
    const auto found = std::ranges::find(setups.setups, name, &MusicSetup::name);
    return found == setups.setups.end() ? nullptr : &*found;
}

std::string FreeSetupName(const MusicSetups& setups, std::string_view wanted)
{
    return Free(wanted, kNoName, [&](const std::string& name) { return Has(setups, name); });
}

bool KeepSetup(MusicSetups& setups, std::string_view name, const MusicChoice& choice, const MusicOptions& options)
{
    const std::string fit = NameFrom(name);
    if (fit.empty()) return false;
    auto found = std::ranges::find(setups.setups, fit, &MusicSetup::name);
    if (found == setups.setups.end()) {
        if (setups.setups.size() >= kMostSetups) return false;
        found = setups.setups.insert(setups.setups.end(), MusicSetup{fit, {}, {}, {}});
    }
    found->choice = choice;  // its lines of a newer version stay: they aren't ours to drop
    found->options = options;
    setups.current = fit;
    return true;
}

bool RenameSetup(MusicSetups& setups, std::string_view from, std::string_view to)
{
    const std::string fit = NameFrom(to);
    const auto found = std::ranges::find(setups.setups, from, &MusicSetup::name);
    if (fit.empty() || found == setups.setups.end() || (fit != found->name && Has(setups, fit))) return false;
    if (setups.current == found->name) setups.current = fit;
    found->name = fit;
    return true;
}

bool RemoveSetup(MusicSetups& setups, std::string_view name)
{
    const std::string gone(name);  // `name` may be the one's own, which goes
    if (!std::erase_if(setups.setups, [&](const MusicSetup& setup) { return setup.name == gone; })) return false;
    if (setups.current == gone) setups.current.clear();
    return true;
}

MusicOptions SetupPart(const MusicOptions& options, const std::vector<Playlist>& playlists)
{
    MusicOptions part;
    // The very playlist that was meant, not only one with its number: a number can come again (an older version gives a new playlist the first
    // that's free, and so did a crash in the middle of deleting one). What the setup noted of it has the same name still, or the same songs.
    const auto there = [&](const std::string& id) {
        const auto list = std::ranges::find(playlists, id, &Playlist::id);
        if (list == playlists.end()) return std::ranges::any_of(ReadyMades(), [&](const ReadyMade& ready) { return id == ready.id; });
        const auto noted = std::ranges::find(options.playlists, id, &Playlist::id);
        return noted == options.playlists.end() || noted->name == list->name || (!list->songs.empty() && noted->songs == list->songs);
    };
    std::set<std::string, std::less<>> used;
    part.orders = options.orders;
    for (const auto& [place, id] : options.plays) {
        if (there(id)) {
            part.plays[place] = id;
            used.insert(id);
        } else if (const auto order = part.orders.find(place); order != part.orders.end() && order->second != Order::kRandom) {
            part.orders.erase(order);  // an order without songs to put in it goes as well, as when the playlist is deleted here
        }
    }
    for (const auto& [fighter, theme] : options.themes) {
        if (theme.Empty() || (!theme.list.empty() && !there(theme.list))) continue;
        part.themes[fighter] = theme;
        if (!theme.list.empty()) used.insert(theme.list);
    }
    part.no_themes = options.no_themes;
    part.with_themes = options.with_themes;
    part.theirs = options.theirs;
    for (const Playlist& list : playlists)
        if (used.contains(list.id) && part.playlists.size() < kMostPlaylists) part.playlists.push_back(list);
    return part;
}

MusicOptions UsedOptions(const MusicSetup& setup, const MusicOptions& now)
{
    MusicOptions part = SetupPart(setup.options, now.playlists), options = now;
    options.orders = std::move(part.orders);
    options.plays = std::move(part.plays);
    options.themes = std::move(part.themes);
    options.no_themes = std::move(part.no_themes);
    options.with_themes = std::move(part.with_themes);
    options.theirs = part.theirs;
    return options;
}

void KeepNow(MusicSetups& setups, const MusicChoice& choice, const MusicOptions& options, bool others)
{
    // What plays must be somebody's: a new one rather than another one's music lost under it.
    if (!Has(setups, setups.current)) {
        setups.current = FreeSetupName(setups, NameFrom(setups.current).empty() ? kFirstSetup : setups.current);
        setups.setups.insert(setups.setups.begin(), MusicSetup{setups.current, {}, {}, {}});
    }
    for (MusicSetup& setup : setups.setups) {
        if (setup.name == setups.current) setup.choice = choice;
        if (setup.name != setups.current && !others) continue;
        setup.options = SetupPart(setup.name == setups.current ? options : setup.options, options.playlists);
    }
}

MusicFiles MusicFilesIn(const fs::path& data) { return {data / "music-choice.txt", data / "music-options.txt", data / "music-setups.txt"}; }

ReadMusicNow ReadMusic(const MusicFiles& files)
{
    ReadMusicNow read;
    MusicNow& now = read.now;
    auto options_read = ReadMusicOptions(files.options);
    const bool no_options = !options_read;
    if (options_read) now.options = std::move(*options_read);
    SavedMusic choice = ReadMusicChoice(files.choice);
    read.choice_from = choice.from;
    now.choice = std::move(choice.choice);
    SavedSetups saved = ReadMusicSetups(files.setups);
    std::error_code error;
    switch (saved.from) {
    case SavedSetups::kNone: break;
    case SavedSetups::kBroken:
        // It may have been somebody's: a copy stays when ours takes its place.
        fs::copy_file(files.setups, With(files.setups, ".unread"), fs::copy_options::overwrite_existing, error);
        read.said = "the setups' file couldn't be read, and there's none from before: what plays now is kept as the only setup";
        break;
    case SavedSetups::kTooBig:
    case SavedSetups::kNewer:
        read.fixed = true;
        now.setups.current = saved.setups.current.empty() ? kFirstSetup : saved.setups.current;
        now.setups.setups = {MusicSetup{now.setups.current, {}, {}, {}}};
        read.said = saved.from == SavedSetups::kNewer ? "the setups' file is a newer version's: it's left as it is, and what plays now stays"
                                                      : "the setups' file is bigger than it can be: it's left as it is, and what plays now stays";
        break;
    case SavedSetups::kFile:
    case SavedSetups::kBackup:
        now.setups = std::move(saved.setups);
        if (saved.from == SavedSetups::kBackup) read.said = "the setups' file couldn't be read; the one from before counts, and what plays now stays";
        else if (saved.left_out) read.said = std::to_string(saved.left_out) + " setups couldn't be read and are left out; what plays now stays";
        if (const MusicSetup* const to = saved.begun ? FindSetup(now.setups, saved.begun->next) : nullptr) {
            // Each of the two files is as it was before the change or as it was to be after it: the crash was in the middle, and what the
            // setups' file noted says what to play. Anything else: the change was made, the setups' file couldn't be written after it, and the
            // player went on.
            const SetupChange& begun = *saved.begun;
            const bool cut_short =
                (now.choice == begun.choice || now.choice == to->choice) && (now.options == begun.options || now.options == begun.after);
            now.setups.current = to->name;
            if (!cut_short) {
                read.stale = true;
                break;
            }
            const MusicChoice before = now.choice;
            const MusicOptions options = now.options;
            now.choice = to->choice;
            now.options = begun.after;
            KeepNow(now.setups, now.choice, now.options);
            read.finished = now.choice != before || now.options != options || saved.from == SavedSetups::kFile;
            // What plays first, as with any change; each of them also when the one before couldn't be written.
            const bool choice_saved = now.choice == before || SaveMusicChoice(files.choice, now.choice);
            const bool options_saved = now.options == options || SaveMusicOptions(files.options, now.options);
            read.stale = !SaveMusicSetups(files.setups, now.setups) || !choice_saved || !options_saved;
            if (read.finished) read.said = "a change to the setup " + now.setups.current + " was cut short; it's finished now";
            if (read.finished && read.stale) read.said += " (couldn't be saved)";
            break;
        }
        // What plays says whose it is, and the setups, which are from the backup or not whole, say another: they're from before. That one is in
        // use, or a new one of that name; the one that they name keeps what it has. A whole file of its own knows better than the word: the
        // options may be from their backup.
        const bool from_before = saved.from == SavedSetups::kBackup || saved.left_out;
        if (const std::string named = NameFrom(now.options.setup); from_before && !named.empty() && named != now.setups.current) {
            read.said = "the setups' file is from before the setup " + named + " was last in use: what plays now is that one's, and the others stay";
            now.setups.current = named;
            read.stale = true;
            break;
        }
        // A file of what plays now is gone or can't be read, and the setup in use is there: what it had when it was last kept plays, rather
        // than nothing. Only a file that can be read says otherwise.
        const bool no_choice_file = read.choice_from == SavedMusic::kNone || read.choice_from == SavedMusic::kBroken;
        if (const MusicSetup* const used = FindSetup(now.setups, now.setups.current); used && (no_options || no_choice_file)) {
            const bool no_choice = no_choice_file && used->choice != now.choice;
            if (no_choice_file) read.choice_from = SavedMusic::kFile;  // the setup stands in for it: it isn't a start afresh
            if (no_choice) now.choice = used->choice;
            // Without the options the playlists aren't known, which isn't the same as none: the setups that use some stay as they are in
            // their file, and it isn't written.
            const bool lists = std::ranges::any_of(now.setups.setups, [](const MusicSetup& setup) { return !setup.options.playlists.empty(); });
            const bool other = no_options && SetupPart(used->options, {}) != SetupPart(MusicOptions{}, {});
            if (no_options) now.options = UsedOptions(*used, now.options);
            if (no_options && lists) {
                read.fixed = true;
                now.setups.setups = {*used};
            }
            if (no_choice || other || read.fixed)
                read.said = std::string("what plays now couldn't be read: the setup ") + now.setups.current + " plays as it was last kept" +
                            (read.fixed ? "; the playlists aren't known, so the setups' file is left as it is" : "");
        }
        break;
    }
    KeepNow(now.setups, now.choice, now.options);
    return read;
}

namespace {

// The same but for what the one in use has: that's in the two files of what plays now
bool SameButNow(const MusicSetups& a, const MusicSetups& b)
{
    if (a.current != b.current || a.setups.size() != b.setups.size()) return false;
    for (size_t i = 0; i < a.setups.size(); ++i) {
        const MusicSetup &one = a.setups[i], &other = b.setups[i];
        if (one.name != other.name || one.more != other.more) return false;
        if (one.name != a.current && (one.choice != other.choice || one.options != other.options)) return false;
    }
    return true;
}

}  // namespace

std::vector<MusicWrite> WritesFor(const MusicNow& before, const MusicNow& after, bool fixed, bool stale)
{
    std::vector<MusicWrite> writes;
    const bool choice = before.choice != after.choice, options = before.options != after.options;
    // Another one is in use and something else plays, or both files of what plays change: the setups' file says first what it leads to.
    const bool begun = !fixed && ((before.setups.current != after.setups.current && (choice || options)) || (choice && options));
    if (begun) writes.push_back(MusicWrite::kSwitch);
    if (choice) writes.push_back(MusicWrite::kChoice);
    if (options) writes.push_back(MusicWrite::kOptions);
    if (!fixed && (begun || stale || !SameButNow(before.setups, after.setups))) writes.push_back(MusicWrite::kSetups);
    return writes;
}

bool Write(const MusicFiles& files, const MusicNow& before, const MusicNow& after, MusicWrite write)
{
    switch (write) {
    case MusicWrite::kChoice: return SaveMusicChoice(files.choice, after.choice);
    case MusicWrite::kOptions: return SaveMusicOptions(files.options, after.options);
    case MusicWrite::kSetups: return SaveMusicSetups(files.setups, after.setups);
    case MusicWrite::kSwitch: break;
    }
    // All setups as they will be, with what played before beside them. The one from before is still the one in use, unless it's the one that
    // is deleted; when it stays in use, it's that one with what it will have.
    MusicSetups begun = after.setups;
    begun.current = FindSetup(begun, before.setups.current) ? before.setups.current : std::string();
    for (MusicSetup& setup : begun.setups) {
        if (setup.name != before.setups.current || setup.name == after.setups.current) continue;
        setup.choice = before.choice;
        setup.options = SetupPart(before.options, after.options.playlists);
    }
    const SetupChange change{after.setups.current, before.choice, before.options, after.options};
    return SaveMusicSetups(files.setups, begun, &change);
}

StoredMusic StoreMusic(const MusicFiles& files, const MusicNow& before, const MusicNow& after, bool fixed, bool stale, size_t most)
{
    StoredMusic stored;
    const auto writes = WritesFor(before, after, fixed, stale);
    // Only the setups change: when that can't be written, nothing has happened.
    const auto has = [&](MusicWrite write) { return std::ranges::find(writes, write) != writes.end(); };
    const bool alone = !has(MusicWrite::kChoice) && !has(MusicWrite::kOptions);
    for (size_t i = 0; i < writes.size() && i < most; ++i) {
        if (Write(files, before, after, writes[i])) continue;
        // Another setup would be in use, or only the setups change: then nothing has happened. A change to the setup that stays in use goes on
        // without the setups' file, as before there were setups.
        const bool other = before.setups.current != after.setups.current;
        if ((writes[i] == MusicWrite::kSwitch && other) || (writes[i] == MusicWrite::kSetups && alone && !stale)) {
            stored.refused = true;
            return stored;
        }
        (writes[i] == MusicWrite::kChoice ? stored.choice : writes[i] == MusicWrite::kOptions ? stored.options : stored.setups) = false;
    }
    return stored;
}

MusicSetup WithPlaylists(MusicSetup theirs, const std::vector<Playlist>& own)
{
    std::vector<Playlist> all = own;
    if (all.size() > kMostPlaylists) all.resize(kMostPlaylists);
    const auto has_id = [&](const std::string& id) { return std::ranges::find(all, id, &Playlist::id) != all.end(); };
    const auto taken = [&](const std::string& name) {
        return std::ranges::find(all, name, &Playlist::name) != all.end() ||
               std::ranges::any_of(ReadyMades(), [&](const ReadyMade& ready) { return name == ready.name; });
    };
    std::map<std::string, std::string, std::less<>> now_is;  // their id: ours. Empty: there was no room
    std::map<std::string, SongList, std::less<>> songs_of;
    int number = 1;
    for (Playlist& list : theirs.options.playlists) {
        if (now_is.contains(list.id)) continue;
        songs_of[list.id] = list.songs;
        const std::string name = NameFrom(list.name);
        const auto same = std::ranges::find_if(all, [&](const Playlist& one) { return one.name == name && one.songs == list.songs; });
        if (same != all.end()) {
            now_is[list.id] = same->id;
            continue;
        }
        if (all.size() >= kMostPlaylists) {
            now_is[list.id] = "";
            continue;
        }
        while (has_id(std::to_string(number))) ++number;
        now_is[list.id] = std::to_string(number);
        all.push_back({std::to_string(number), Free(name, kNoList, taken), std::move(list.songs)});
    }
    theirs.options.playlists = std::move(all);

    std::map<std::string, std::string, std::less<>> plays;
    for (const auto& [place, id] : theirs.options.plays) {
        // A ready-made one is the same everywhere.
        if (!Digits(id)) {
            plays[place] = id;
            continue;
        }
        const auto found = now_is.find(id);
        if (found == now_is.end()) continue;  // it pointed at nothing
        if (!found->second.empty()) {
            plays[place] = found->second;
            continue;
        }
        // No room for the playlist: the place gets its songs, unless it has some.
        const SongList& songs = songs_of[id];
        if (Digits(place)) {
            const int at = place.size() <= 2 ? std::stoi(place) : kMusicPlaces;
            if (at < kMusicPlaces && theirs.choice.places[size_t(at)].empty()) theirs.choice.places[size_t(at)] = songs;
        } else if (!songs.empty()) {
            theirs.choice.old.try_emplace(place, songs);
        }
    }
    theirs.options.plays = std::move(plays);
    // A fighter's theme that's one of their playlists goes with it. No room for the playlist: the theme gets its songs.
    for (auto& [fighter, theme] : theirs.options.themes) {
        if (!Digits(theme.list)) continue;
        const auto found = now_is.find(theme.list);
        if (found != now_is.end() && !found->second.empty()) {
            theme.list = found->second;
            continue;
        }
        theme.songs = found == now_is.end() ? SongList() : songs_of[theme.list];
        theme.list.clear();
    }
    std::erase_if(theirs.options.themes, [](const auto& theme) { return theme.second.Empty(); });
    return theirs;
}

std::optional<std::string> TakeInSetup(MusicSetups& mine, const std::vector<Playlist>& own, MusicSetup theirs)
{
    if (mine.setups.size() >= kMostSetups) return {};
    theirs = WithPlaylists(std::move(theirs), own);
    theirs.name = FreeSetupName(mine, theirs.name);
    mine.setups.push_back(std::move(theirs));
    return mine.setups.back().name;
}

// Their page of the menu: the setups on the left, and on the right what's for all music: the playlists, whose theme plays, and starting again.

using P = colours::Presses;

void MusicMenu::SetSetups(const MusicSetups& setups, bool fixed)
{
    setups_ = setups;
    setups_fixed_ = fixed;
    KeepNow(setups_, choice_, options_);
    setup_at_ = std::clamp(setup_at_, 0, int(setups_.setups.size()) - (fixed ? 1 : 0));
}

void MusicMenu::TakeBack(const MusicChoice& choice, const MusicOptions& options, const MusicSetups& setups)
{
    choice_ = choice;
    options_ = options;
    SetSetups(setups, setups_fixed_);
    setup_do_at_ = -1;
    asking_ = 0;
    playing_.reset();
    not_saved_ = true;
}

std::string MusicMenu::UsedAfter(std::string_view name) const
{
    if (name != setups_.current) return setups_.current;
    const auto& all = setups_.setups;
    const auto at = std::ranges::find(all, name, &MusicSetup::name);
    if (at == all.end() || all.size() < 2) return "";
    return at == all.begin() ? at[1].name : at[-1].name;
}

std::vector<std::string> MusicMenu::SetupsWith(std::string_view list) const
{
    std::vector<std::string> names;
    for (const MusicSetup& setup : setups_.setups) {
        const bool uses = std::ranges::any_of(setup.options.plays, [&](const auto& use) { return use.second == list; }) ||
                          std::ranges::any_of(setup.options.themes, [&](const auto& theme) { return theme.second.list == list; });
        if (uses && setup.name != setups_.current) names.push_back(setup.name);
    }
    return names;
}

// A number for a new playlist: above every one that a playlist has, or that a place, a theme or any setup names. So none comes again, and
// nothing that still has a deleted one in mind finds the new one under its number.
std::string MusicMenu::NewListId() const
{
    int most = 0;
    const auto see = [&](const std::string& id) {
        if (!id.empty() && id.size() < 9 && id.find_first_not_of("0123456789") == std::string::npos) most = std::max(most, std::stoi(id));
    };
    const auto all = [&](const MusicOptions& options) {
        for (const Playlist& list : options.playlists) see(list.id);
        for (const auto& [place, id] : options.plays) see(id);
        for (const auto& [fighter, theme] : options.themes) see(theme.list);
    };
    all(options_);
    for (const MusicSetup& setup : setups_.setups) all(setup.options);
    return std::to_string(most + 1);
}

void MusicMenu::UseSetup(const std::string& name)
{
    KeepNow(setups_, choice_, options_);  // the one in use stays as it's left
    const MusicSetup* const found = FindSetup(setups_, name);
    if (!found) return;
    const MusicSetup to = *found;
    choice_ = to.choice;
    options_ = UsedOptions(to, options_);
    setups_.current = to.name;
    in_rows_ = false;
    playing_.reset();
}

MusicMenu::Wish MusicMenu::PressSetups(uint32_t buttons)
{
    const uint32_t was = std::exchange(asking_, 0);
    const bool asked = was & buttons;
    const int count = int(setups_.setups.size()), rows = setups_fixed_ ? count : count + 1;
    if (buttons & (P::kB | P::kStart)) {
        if (!was) page_ = Page::kPlaces;
        return Wish::kNothing;
    }
    const auto both = [&] {
        options_.theirs = !options_.theirs;
        return Wish::kSave;
    };
    if (buttons & (P::kUp | P::kDown)) {
        // One ring through both sides, so that every row is reached without left and right
        const int all = rows + kOptions, at = ((in_options_ ? rows + option_at_ : setup_at_) + (buttons & P::kDown ? 1 : all - 1)) % all;
        in_options_ = at >= rows;
        if (in_options_) option_at_ = Option(at - rows);
        else setup_at_ = at;
        return Wish::kNothing;
    }
    if (buttons & (P::kLeft | P::kRight)) {
        if (in_options_ && option_at_ == kBothOption) return both();
        in_options_ = buttons & P::kRight;
        return Wish::kNothing;
    }
    if (in_options_) {
        if (!(buttons & P::kA)) return Wish::kNothing;
        if (option_at_ == kListsOption) {
            ToLists(ListOf(Here()), Page::kSetups);
            return Quiet(Wish::kNothing);
        }
        if (option_at_ == kBothOption) return both();
        if (!asked) {
            asking_ = P::kA;
            return Wish::kNothing;
        }
        // This setup as if nothing had ever been chosen. The playlists, the favourites and the other setups aren't its own.
        choice_ = {};
        options_.orders.clear();
        options_.plays.clear();
        options_.themes.clear();
        options_.no_themes.clear();
        options_.with_themes.clear();
        options_.theirs = false;
        in_rows_ = false;
        playing_.reset();
        return Wish::kSave;
    }
    const bool fresh = setup_at_ >= count;
    if (buttons & P::kY) {
        if (!fresh && !setups_fixed_) setup_do_at_ = 0;
        return Wish::kNothing;
    }
    if (!(buttons & P::kA)) return Wish::kNothing;
    if (fresh) {
        if (SetupsFull()) return Wish::kNothing;
        Name("", "", {}, Page::kSetups);
        named_ = NameFor::kNewSetup;
        setup_named_.clear();
        return Quiet(Wish::kNothing);
    }
    const std::string name = setups_.setups[size_t(setup_at_)].name;
    if (name == setups_.current || setups_fixed_) return Wish::kNothing;
    UseSetup(name);
    return Wish::kSave;
}

MusicMenu::Wish MusicMenu::PressSetupDoings(uint32_t buttons)
{
    constexpr int kDoings = 3;
    const uint32_t was = std::exchange(asking_, 0);
    const bool asked = was & buttons;
    const std::string name = setups_.setups[size_t(setup_at_)].name;
    if (buttons & (P::kB | P::kY | P::kStart)) {
        if (!was) setup_do_at_ = -1;
        return Wish::kNothing;
    }
    if (buttons & (P::kUp | P::kDown)) {
        setup_do_at_ = (setup_do_at_ + (buttons & P::kDown ? 1 : kDoings - 1)) % kDoings;
        return Wish::kNothing;
    }
    if (!(buttons & P::kA)) return Wish::kNothing;
    switch (SetupDo(setup_do_at_)) {
    case SetupDo::kName:
        Name("", name, {}, Page::kSetups);
        named_ = NameFor::kSetup;
        setup_named_ = name;
        break;
    case SetupDo::kCopy:
        if (SetupsFull()) return Wish::kNothing;
        Name("", FreeSetupName(setups_, name), {}, Page::kSetups);
        named_ = NameFor::kSetupCopy;
        setup_named_ = name;
        break;
    case SetupDo::kDelete: {
        // One always stays: what plays is somebody's.
        if (setups_.setups.size() < 2) return Wish::kNothing;
        if (!asked) {
            asking_ = P::kA;
            return Wish::kNothing;
        }
        // Its music goes with it. When it's the one in use, the one that the question named is used from now on.
        const bool used = name == setups_.current;
        const std::string then = UsedAfter(name);
        if (used) UseSetup(then);
        RemoveSetup(setups_, name);
        const int left = int(setups_.setups.size());
        setup_at_ = used ? int(std::ranges::find(setups_.setups, then, &MusicSetup::name) - setups_.setups.begin()) : std::min(setup_at_, left - 1);
        setup_do_at_ = -1;
        return Wish::kSave;
    }
    }
    setup_do_at_ = -1;
    return Quiet(Wish::kNothing);
}

MusicMenu::Wish MusicMenu::NameSetup(std::string name)
{
    const auto to_row = [&](const std::string& at) {
        setup_at_ = int(std::ranges::find(setups_.setups, at, &MusicSetup::name) - setups_.setups.begin());
        in_options_ = false;
    };
    switch (named_) {
    case NameFor::kList: break;
    case NameFor::kSetup:
        if (name == setup_named_ || !RenameSetup(setups_, setup_named_, name)) return Wish::kNothing;
        return Wish::kSave;
    case NameFor::kNewSetup:
        // The music of now under a new name, and that's the one in use: the one from before stays as it is.
        if (SetupsFull()) return Wish::kNothing;
        KeepNow(setups_, choice_, options_);
        setups_.setups.push_back({name, choice_, SetupPart(options_, options_.playlists), {}});
        setups_.current = name;
        to_row(name);
        return Wish::kSave;
    case NameFor::kSetupCopy: {
        KeepNow(setups_, choice_, options_);
        const MusicSetup* const from = FindSetup(setups_, setup_named_);
        if (!from || SetupsFull()) return Wish::kNothing;
        MusicSetup copy = *from;
        copy.name = name;
        setups_.setups.push_back(std::move(copy));
        to_row(name);
        return Wish::kSave;
    }
    }
    return Wish::kNothing;
}

}  // namespace sf3tsoereborn::menu
