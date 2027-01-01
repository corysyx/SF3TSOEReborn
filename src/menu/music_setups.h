// Saved setups of Content > Music: what plays where, kept under a name, several of them, one of which is in use. What's kept, how it's read and
// written together with the two files that say what plays now, and their page of the menu (MusicMenu's, as music_lists.cpp has the playlists').
// Also one of them as a small text file for a friend, which no menu offers yet. Standard library only.
#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "menu/music_choice.h"

namespace sf3tsoereborn::menu {

inline constexpr size_t kSharedBytes = 256 * 1024;       // a friend's file: one setup with everything full is well below this
inline constexpr size_t kSetupsBytes = 4 * 1024 * 1024;  // the player's own file with all of them
inline constexpr size_t kMostMore = 8, kMoreLength = 2000;

// The file: "music-setups 1", "current NAME", then for each one "setup NAME", "choice ...", "options music-options ...", lines we don't know, "end".
// One without its "end" was cut off, and is left out. "next NAME" after "current": a switch to that one was begun, and the two files of what
// plays now may not have followed yet.
// The last line, "setups N", says how many there are: without it, or with another number, the file isn't whole.
// A change that was begun, for the setups' file to say before the two files of what plays follow: the setup that will be in use (it may be the
// one that is) and has the songs of after, what played before, and the options of after. In the file: "next NAME", "was-choice ...",
// "was-options ...", "new-options ...".
struct SetupChange {
    std::string next;
    MusicChoice choice;
    MusicOptions options, after;
};
std::string ToText(const MusicSetups& setups, const SetupChange* begun = nullptr);
std::string SharedText(const MusicSetup& setup);  // the same with one in it, without the view and the sorting
struct SetupsText {
    bool ours = false;    // it begins as such a file does
    MusicSetups setups;
    size_t left_out = 0;  // cut off, or more than kMostSetups
    std::optional<SetupChange> begun;  // when the setup that it leads to is there
    bool newer = false;   // written by a version after this one: what's read of it is only to be looked at
    bool closed = false;  // its last line is there, and says as many as there are
    bool Whole() const { return ours && !left_out && closed; }
};
SetupsText MusicSetupsFrom(std::string_view text);  // names are made fit, and one that comes twice gets a number

// The player's file. A new one is written next to it and takes its place when it's whole, and the one from before stays as "<file>.bak".
// False: nothing was changed (also when it would be more than can be read again).
bool SaveMusicSetups(const std::filesystem::path& file, const MusicSetups& setups, const SetupChange* begun = nullptr);
bool SaveShared(const std::filesystem::path& file, const MusicSetup& setup);  // for a friend: no backup, the same care
struct SavedSetups {
    enum { kNone, kFile, kBackup, kBroken, kTooBig, kNewer } from = kNone;  // kBroken: nothing of ours in it, nor in the one from before
    MusicSetups setups;
    size_t left_out = 0;
    std::optional<SetupChange> begun = {};  // as in SetupsText
};
SavedSetups ReadMusicSetups(const std::filesystem::path& file);  // a file that was cut off gives way to a whole backup
SavedSetups ReadShared(const std::filesystem::path& file);       // a friend's: never more than kSharedBytes of it is read, and there's no backup

const MusicSetup* FindSetup(const MusicSetups& setups, std::string_view name);
std::string FreeSetupName(const MusicSetups& setups, std::string_view wanted);  // that one, or with " 2", " 3"... when it's taken
// Keeps what's chosen now under this name, in the place of the one that has it. False: there's no room, or nothing is left of the name.
bool KeepSetup(MusicSetups& setups, std::string_view name, const MusicChoice& choice, const MusicOptions& options);
bool RenameSetup(MusicSetups& setups, std::string_view from, std::string_view to);  // false: taken, or not a name
bool RemoveSetup(MusicSetups& setups, std::string_view name);
// A setup's part of the options: the orders, which playlist a place or a theme has, the themes, where they count, and whose comes first. Of the
// playlists those that it uses, as they are in `playlists`: noted, so that it can be told later whether the one with that number is still the one
// that was meant. What points at one that `playlists` hasn't, or at another one under its number (neither the noted name nor the noted songs),
// goes, and the place is back to normal. Nothing of the favourites, "never play", the view, the sorting and the setup's name.
MusicOptions SetupPart(const MusicOptions& options, const std::vector<Playlist>& playlists);
// What to play with when a setup is switched to: its part, with the playlists, the favourites, "never play", the view and the sorting of now.
MusicOptions UsedOptions(const MusicSetup& setup, const MusicOptions& now);
// After any change: the one in use has what's chosen now, and no setup points at a playlist that's gone. Without one in use there's a new one.
// Without `others` only the one in use is looked at: for when no playlist came, went or got a new name since the last time.
void KeepNow(MusicSetups& setups, const MusicChoice& choice, const MusicOptions& options, bool others = true);

// The three files together. "music-choice.txt" and "music-options.txt" are what plays now, as before there were setups, and older versions go on
// reading and writing them; "music-setups.txt" has all setups, the one in use as it was when the file was last written.
struct MusicFiles {
    std::filesystem::path choice, options, setups;
};
MusicFiles MusicFilesIn(const std::filesystem::path& data);
struct MusicNow {
    MusicChoice choice;
    MusicOptions options;
    MusicSetups setups;  // as KeepNow leaves them
    bool operator==(const MusicNow&) const = default;
};
struct ReadMusicNow {
    MusicNow now;
    int choice_from = SavedMusic::kNone;
    bool fixed = false;   // the setups are a newer version's, more than we'd read, or use playlists that couldn't be read: the file is never
                          // written, and only the one in use is shown
    bool finished = false;  // a switch was cut short by a crash: it was made whole
    bool stale = false;   // and that couldn't be written: the setups' file is due with the next change
    std::string said;     // for the log, when the setups' file wasn't as it should be; empty: all is well
};
// Reads all three. What plays now is what the two files say, whatever the setups' file is like: without it, or with one that can't be read, there's
// one setup, kFirstSetup, with that music. Only a switch that was begun and not finished is finished here, from the setup as it was kept.
ReadMusicNow ReadMusic(const MusicFiles& files);
// What a change writes, in this order. Another setup in use, or both files of what plays changed (kSwitch): the setups with what was begun
// first, so that a crash after any of the writes leaves either the music of before or, after the next start, that of after, and each setup as it
// was. Anything else: the one file of what plays, then the setups if they changed.
enum class MusicWrite { kSwitch, kChoice, kOptions, kSetups };
std::vector<MusicWrite> WritesFor(const MusicNow& before, const MusicNow& after, bool fixed = false, bool stale = false);
bool Write(const MusicFiles& files, const MusicNow& before, const MusicNow& after, MusicWrite write);
struct StoredMusic {
    bool refused = false;  // a change to the setups couldn't be written, and nothing else was: all is as before
    bool choice = true, options = true, setups = true;  // false: that file couldn't be written
};
// `stale`: the setups' file couldn't be written last time, and is due. `most`: for the tests, stop after so many writes, as a crash would.
StoredMusic StoreMusic(const MusicFiles& files, const MusicNow& before, const MusicNow& after, bool fixed = false, bool stale = false,
                       size_t most = 99);

// A setup from elsewhere next to playlists that are here: those all stay, with their ids, and come first. Its own get ids that nothing has, and a
// number after a name that's taken; one that's the same as one here (name and songs) becomes that one. Where there's no room for one, the places
// that had it get its songs as their own. Everything that pointed at an id points at the new one.
MusicSetup WithPlaylists(MusicSetup theirs, const std::vector<Playlist>& own);
// A friend's setup among the player's: fitted as above, under a name that's free; nothing of the player's is changed. The name it got, or nothing
// when there's no room.
std::optional<std::string> TakeInSetup(MusicSetups& mine, const std::vector<Playlist>& own, MusicSetup theirs);

}  // namespace sf3tsoereborn::menu
