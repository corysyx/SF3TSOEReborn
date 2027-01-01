// The playlists of Content > Music: songs with a name, for any number of places, and their part of the menu. The rest is in music_choice.cpp.
#include <algorithm>
#include <iterator>
#include <utility>

#include "colours/colour_editor.h"
#include "menu/music_choice.h"
#include "menu/music_setups.h"

namespace sf3tsoereborn::menu {

using P = colours::Presses;

const std::array<ReadyMade, 5>& ReadyMades()
{
    static constexpr std::array<ReadyMade, 5> kReady{{
        {"favourites", "FAVOURITES", "The songs that you marked as favourites"},
        {"arcade", "3RD STRIKE ARCADE", "Every stage's song as in the arcade"},
        {"three-games", "ALL THREE GAMES", "The stages' songs of New Generation, 2nd Impact and 3rd Strike"},
        {"bosses", "BOSSES", "Gill, Akuma and Q"},
        {"hidden", "HIDDEN MUSIC", "Bonus games, endings and others, without the short ones"},
    }};
    return kReady;
}

std::string NameFrom(std::string_view text)
{
    std::string name;
    for (char c : text) {
        if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
        const bool may = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || std::string_view("-'!.").find(c) != std::string_view::npos || (c == ' ' && !name.empty() && name.back() != ' ');
        if (may && name.size() < kNameLength) name += c;
    }
    while (name.ends_with(' ')) name.pop_back();
    return name;
}

SongList PlaylistSongs(const SongList& library, const MusicOptions& options, std::string_view id)
{
    if (const auto own = std::ranges::find(options.playlists, id, &Playlist::id); own != options.playlists.end()) return own->songs;
    if (id == "favourites") return options.favourites;
    SongList songs;
    std::ranges::copy_if(library, std::back_inserter(songs), [&](const SongRef& ref) {
        const bool stage = ref.set != kOtherSongs && ref.from < 16, three = ref.set == kArcade || ref.set == kSecondImpact || ref.set == kNewGeneration;
        if (id == "arcade") return stage && ref.set == kArcade;
        if (id == "three-games") return stage && three;
        if (id == "bosses") return stage && three && (ref.from == 7 || ref.from == 13 || ref.from == 15);
        return id == "hidden" && ref.set == kOtherSongs && ShownSet(ref) == kOtherSongs;  // 3rd Strike's own: what's made from a disc isn't added to a list by itself
    });
    return songs;
}

std::string PlaylistName(const MusicOptions& options, std::string_view id)
{
    if (const auto own = std::ranges::find(options.playlists, id, &Playlist::id); own != options.playlists.end()) return own->name;
    for (const ReadyMade& ready : ReadyMades())
        if (id == ready.id) return ready.name;
    return "";
}

std::string MusicMenu::ListOf(const Entry& entry) const
{
    if (entry.Theme()) {
        const auto theme = options_.themes.find(entry.fighter);
        return theme == options_.themes.end() ? "" : theme->second.list;
    }
    const auto found = entry.Everything() ? options_.plays.end() : options_.plays.find(entry.Key());
    return found == options_.plays.end() ? "" : found->second;
}

std::vector<std::string> MusicMenu::ListRows() const
{
    std::vector<std::string> rows;
    for (const Playlist& list : options_.playlists) rows.push_back(list.id);
    rows.emplace_back();
    for (const ReadyMade& ready : ReadyMades()) rows.emplace_back(ready.id);
    return rows;
}

bool MusicMenu::Yours(std::string_view id) const { return std::ranges::find(options_.playlists, id, &Playlist::id) != options_.playlists.end(); }

Playlist* MusicMenu::Find(std::string_view id)
{
    const auto found = std::ranges::find(options_.playlists, id, &Playlist::id);
    return found == options_.playlists.end() ? nullptr : &*found;
}

std::vector<const MusicMenu::Entry*> MusicMenu::UsedIn(std::string_view id) const
{
    std::vector<const Entry*> used;
    for (const Group& group : groups_)
        for (const Entry& entry : group.entries)
            if (!id.empty() && ListOf(entry) == id) used.push_back(&entry);
    return used;
}

std::string MusicMenu::ListsWith(const SongRef& ref) const
{
    std::string names;
    int count = 0;
    for (const Playlist& list : options_.playlists)
        if (std::ranges::find(list.songs, ref) != list.songs.end() && ++count <= 2) names += (names.empty() ? "" : ", ") + list.name;
    return count > 2 ? names + " and " + std::to_string(count - 2) + " more" : names;
}

SongList MusicMenu::ToBegin() const
{
    const SongList chosen = Chosen(Here());
    if (OrderHere(Here()) == Order::kRandom && chosen.empty()) return {};  // any song plays there: that's none to begin with
    return chosen.empty() ? InUse(Here()) : chosen;
}

void MusicMenu::PutPlaylist(const Entry& entry, const std::string& id)
{
    if (entry.Theme()) {
        Theme& theme = options_.themes[entry.fighter];
        theme.songs.clear();
        theme.list = id;
        return;
    }
    // Its order stays. But who picks a playlist wants to hear that, and not any song.
    const auto found = options_.orders.find(entry.Key());
    const auto order = found == options_.orders.end() || found->second == Order::kRandom ? std::nullopt : std::optional(found->second);
    Put(entry, {});
    options_.plays[entry.Key()] = id;
    options_.orders.erase(entry.Key());
    if (order) options_.orders[entry.Key()] = *order;
}

void MusicMenu::ToRow(std::string_view id)
{
    const auto rows = ListRows();
    const auto at = id.empty() ? rows.begin() : std::ranges::find(rows, id);
    list_at_ = at == rows.end() ? 0 : int(at - rows.begin());
}

void MusicMenu::ToLists(std::string_view at, Page from)
{
    page_ = Page::kLists;
    lists_from_ = from;
    in_songs_ = false;
    do_at_ = -1;
    song_at_ = 0;
    ToRow(at);
}

// Songs may have gone or come while the cursor was elsewhere.
void MusicMenu::Tidy()
{
    list_at_ = std::clamp(list_at_, 0, int(ListRows().size()) - 1);
    const int songs = int(SongsIn(ListHere()).size()), last = Yours(ListHere()) ? songs : songs - 1;
    song_at_ = std::clamp(song_at_, 0, std::max(0, last));
    in_songs_ &= last >= 0;
}

MusicMenu::Wish MusicMenu::ListenTo(std::string_view id)
{
    if (playing_) return Quiet(Wish::kNothing);
    const SongList songs = PlayableIn(id);
    return songs.empty() ? Wish::kNothing : Listen(songs[0]);
}

// Picking for a place, the tab with the playlists
MusicMenu::Wish MusicMenu::PressPicker(uint32_t buttons, bool asked)
{
    const Entry& here = Here();
    const auto rows = ListRows();
    const std::string id = rows[size_t(list_at_)];
    if (buttons & P::kStart) {
        ToLists(id, Page::kSongs);
        return Quiet(Wish::kNothing);
    }
    if (buttons & P::kA) {
        if (id.empty()) {
            if (!Full()) Name("", "", ToBegin(), Page::kSongs);
            return Quiet(Wish::kNothing);
        }
        if (ListOf(here) == id && OrderHere(here) != Order::kRandom) return Wish::kNothing;
        if (PlayableIn(id).empty()) return Wish::kNothing;
        if (ListOf(here).empty() && Chosen(here).size() > 1 && !asked) {
            asking_ = P::kA;
            return Wish::kNothing;
        }
        PutPlaylist(here, id);
        return Wish::kSave;
    }
    if (buttons & P::kY) {
        if (id.empty() || ListOf(here) != id) return Wish::kNothing;
        Reset(here);
        return Wish::kSave;
    }
    if (buttons & P::kX) return ListenTo(id);
    const int count = int(rows.size());
    if (buttons & (P::kUp | P::kDown)) list_at_ = (list_at_ + (buttons & P::kDown ? 1 : count - 1)) % count;
    return Wish::kNothing;
}

MusicMenu::Wish MusicMenu::PressLists(uint32_t buttons)
{
    const auto rows = ListRows();
    const std::string id = rows[size_t(list_at_)];
    if (buttons & P::kB) {
        if (!std::exchange(in_songs_, false)) {
            page_ = lists_from_;
            tab_ = kPlaylists;  // where it was opened, if songs were being picked
            ShowSongs({});
        }
        return Quiet(Wish::kNothing);
    }
    if (buttons & P::kStart) {
        if (!id.empty()) do_at_ = 0;
        return Wish::kNothing;
    }
    if (!in_songs_) {
        if (buttons & P::kX) return ListenTo(id);
        if (buttons & (P::kA | P::kRight)) {
            if (!id.empty()) {
                in_songs_ = Yours(id) || !SongsIn(id).empty();
                song_at_ = 0;
            } else if (buttons & P::kA && !Full()) {
                Name("", "", {}, Page::kLists);
                return Quiet(Wish::kNothing);
            }
            return Wish::kNothing;
        }
        const int count = int(rows.size());
        if (!(buttons & (P::kUp | P::kDown))) return Wish::kNothing;
        list_at_ = (list_at_ + (buttons & P::kDown ? 1 : count - 1)) % count;
        song_at_ = 0;
        return Quiet(Wish::kNothing);
    }

    Playlist* const own = Find(id);
    const SongList songs = SongsIn(id);
    const int count = int(songs.size()), all = own ? count + 1 : count;
    if (buttons & P::kLeft) {
        in_songs_ = false;
        return Wish::kNothing;
    }
    if (buttons & (P::kUp | P::kDown)) {
        if (all) song_at_ = (song_at_ + (buttons & P::kDown ? 1 : all - 1)) % all;
        return Wish::kNothing;
    }
    if (song_at_ >= count) {
        if (!own || !(buttons & P::kA)) return buttons & P::kX ? Quiet(Wish::kNothing) : Wish::kNothing;
        picking_ = id;
        if (tab_ == kPlaylists) tab_ = kAll;
        page_ = Page::kSongs;
        ShowSongs(count ? std::optional(songs.back()) : std::nullopt);
        return Quiet(Wish::kNothing);
    }
    if (buttons & (P::kA | P::kX)) return SongsOf(packs_, songs[size_t(song_at_)]).empty() ? Quiet(Wish::kNothing) : Listen(songs[size_t(song_at_)]);
    if (!own) return Wish::kNothing;
    if (buttons & P::kY) {
        own->songs.erase(own->songs.begin() + song_at_);
        return Wish::kSave;
    }
    if (buttons & (P::kLT | P::kRT)) {
        const int to = song_at_ + (buttons & P::kRT ? 1 : -1);
        if (to < 0 || to >= count) return Wish::kNothing;
        std::swap(own->songs[size_t(song_at_)], own->songs[size_t(to)]);
        song_at_ = to;
        return Wish::kSave;
    }
    return Wish::kNothing;
}

std::vector<MusicMenu::Do> MusicMenu::Doings() const
{
    if (Yours(ListHere())) return {Do::kUseIn, Do::kName, Do::kCopy, Do::kDelete};
    return {Do::kUseIn, Do::kCopy};
}

MusicMenu::Wish MusicMenu::PressDoings(uint32_t buttons)
{
    const uint32_t was = std::exchange(asking_, 0);
    const bool asked = was & buttons;
    const std::string id = ListHere();
    const auto doings = Doings();
    const int count = int(doings.size());
    if (buttons & (P::kB | P::kStart)) {
        if (!was) do_at_ = -1;
        return Wish::kNothing;
    }
    if (buttons & (P::kUp | P::kDown)) {
        do_at_ = (do_at_ + (buttons & P::kDown ? 1 : count - 1)) % count;
        return Wish::kNothing;
    }
    if (!(buttons & P::kA)) return Wish::kNothing;
    switch (doings[size_t(do_at_)]) {
    case Do::kUseIn:
        if (PlayableIn(id).empty()) return Wish::kNothing;
        copy_list_ = id;
        copy_group_ = copy_at_ = 0;
        ticked_.clear();
        page_ = Page::kCopy;
        break;
    case Do::kName: Name(id, ListName(id), {}, Page::kLists); break;
    case Do::kCopy: {
        if (Full()) return Wish::kNothing;
        std::string name = ListName(id);
        for (int number = 2; std::ranges::find(options_.playlists, name, &Playlist::name) != options_.playlists.end() || name == ListName(id); ++number) {
            const std::string end = " " + std::to_string(number);
            name = NameFrom(ListName(id).substr(0, kNameLength - end.size())) + end;
        }
        Name("", name, SongsIn(id), Page::kLists);
        break;
    }
    case Do::kDelete:
        if (!asked) {
            asking_ = P::kA;
            return Wish::kNothing;
        }
        // An order without several songs to put in it goes as well; RANDOM stays.
        for (const Group& group : groups_)
            for (const Entry& entry : group.entries)
                if (ListOf(entry) == id) Put(entry, {});
        std::erase_if(options_.plays, [&](const auto& use) { return use.second == id; });  // and of stages that aren't on this PC now
        std::erase_if(options_.themes, [&](const auto& theme) { return theme.second.list == id; });
        std::erase_if(options_.playlists, [&](const Playlist& list) { return list.id == id; });
        do_at_ = -1;
        in_songs_ = false;
        Tidy();
        playing_.reset();
        return Wish::kSave;
    }
    do_at_ = -1;
    return Quiet(Wish::kNothing);
}

void MusicMenu::Name(std::string id, std::string name, SongList songs, Page from)
{
    named_ = NameFor::kList;
    naming_ = std::move(id);
    typed_ = std::move(name);
    begin_ = std::move(songs);
    naming_from_ = from;
    key_ = 0;
    taken_ = false;
    page_ = Page::kNaming;
}

std::string MusicMenu::Suggested() const
{
    if (named_ == NameFor::kSetup) return setup_named_;
    if (named_ == NameFor::kSetupCopy) return FreeSetupName(setups_, setup_named_);
    if (named_ == NameFor::kNewSetup)
        for (int number = 1;; ++number)
            if (std::string name = "SETUP " + std::to_string(number); !FindSetup(setups_, name)) return name;
    if (!naming_.empty()) return ListName(naming_);
    for (int number = 1;; ++number)
        if (std::string name = "PLAYLIST " + std::to_string(number); std::ranges::find(options_.playlists, name, &Playlist::name) == options_.playlists.end()) return name;
}

MusicMenu::Wish MusicMenu::PressNaming(uint32_t buttons)
{
    taken_ = false;
    if (buttons & P::kB) {
        page_ = naming_from_;
        return Wish::kNothing;
    }
    if (buttons & P::kStart) {
        std::string name = NameFrom(typed_);
        if (name.empty()) name = Suggested();
        if (named_ != NameFor::kList) {
            taken_ = FindSetup(setups_, name) && !(named_ == NameFor::kSetup && name == setup_named_);
            if (taken_) return Wish::kNothing;
            page_ = naming_from_;
            return NameSetup(std::move(name));
        }
        taken_ = std::ranges::any_of(options_.playlists, [&](const Playlist& list) { return list.name == name && list.id != naming_; }) ||
                 std::ranges::any_of(ReadyMades(), [&](const ReadyMade& ready) { return name == ready.name; });
        if (taken_) return Wish::kNothing;
        page_ = naming_from_;
        if (Playlist* const list = Find(naming_)) {
            if (list->name == name) return Wish::kNothing;
            list->name = std::move(name);
            return Wish::kSave;
        }
        const std::string id = NewListId();
        options_.playlists.push_back({id, std::move(name), std::move(begin_)});
        ToRow(id);
        song_at_ = 0;
        // Made while picking for a place, it's for that place. Else its songs come next.
        if (naming_from_ == Page::kSongs) PutPlaylist(Here(), id);
        else in_songs_ = true;
        return Wish::kSave;
    }
    if (buttons & P::kX) {
        if (!typed_.empty()) typed_.pop_back();
    } else if (buttons & (P::kA | P::kY)) {
        const char c = buttons & P::kA ? kKeys[KeyRow()][KeyColumn()] : ' ';
        if (typed_.size() < kNameLength && (c != ' ' || (!typed_.empty() && typed_.back() != ' '))) typed_ += c;
    } else if (buttons & (P::kUp | P::kDown)) {
        key_ = (key_ + (buttons & P::kDown ? kKeysInRow : (kKeyRows - 1) * kKeysInRow)) % (kKeyRows * kKeysInRow);
    } else if (buttons & (P::kLeft | P::kRight)) {
        key_ = KeyRow() * kKeysInRow + (KeyColumn() + (buttons & P::kRight ? 1 : kKeysInRow - 1)) % kKeysInRow;
    }
    return Wish::kNothing;
}

}  // namespace sf3tsoereborn::menu
