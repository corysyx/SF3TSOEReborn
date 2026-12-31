// Playing with a friend at another home: what the menu shows and does, and what the game's calls need to know.
// Every function may be called from any thread.
#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "link.h"
#include "live_session.h"
#include "meeting.h"

namespace sf3tsoereborn::online {

// For the menu
void HostOnline();
std::optional<std::string> JoinOnline(std::string_view code);        // gives what is wrong with the code
std::optional<std::string> EnterOnlineReply(std::string_view code);  // the same
void StopOnline(std::chrono::milliseconds wait = std::chrono::milliseconds(0));
LinkStatus OnlineStatus();

// Matches without codes (meeting.h). Goes online by itself; call often. Does nothing without a server's address, with several
// copies on one PC, or with the setting online_friends off.
void KeepMeeting();
void EndMeeting();
bool FriendsPossible();  // there is a server to find them with
MeetingView Friends();
void AddFriend(std::string_view name);
// Who we're connected to, once the server has said, and asking them to be friends.
std::optional<Opponent> CurrentOpponent();
void AddOpponent();
void AcceptFriend(int id);
void RemoveFriend(int id);
// To our open match. They see it on screen, and in the menu.
void InviteFriend(int id);
// Yes to Friends().invite: the game itself then goes to that match, as on the console after accepting an invite there. Or no.
void AcceptInvite();
void DeclineInvite();
// For the game's calls: true once after each yes, and then who asked and to what, until the next one.
bool InviteAccepted();
struct Invitation { uint64_t from = 0; SessionInfo session{}; };
std::optional<Invitation> AcceptedInvite();

// For the game's calls
uint64_t ThisIdentity();
// Where the game finds a player on this PC: this copy, the friend through the link, or another copy in a test.
std::optional<uint32_t> IpOf(uint64_t identity);
std::optional<uint64_t> IdentityAt(uint32_t ip);
// Everybody's open sessions, as the server last showed them. Not the one of a player we're linked to.
std::vector<HostedSession> OpenSessions();
// The game is joining this session: connects to whoever made it, in the background.
void PickSession(const SessionInfo& info);
// The game has joined a session, or has left it.
void SetJoined(bool joined);
// Whether the game can talk to the player at this address now. kWaiting: soon, it should go on trying.
enum class Reach { kWaiting, kReady, kNever };
Reach ReachOf(uint32_t ip);
// Our open session for others to find; nothing = closed.
void OfferSession(const std::optional<HostedSession>& session);
// The friend's PC has it, as last given.
bool SessionArrived();
// The friend's open session, while connected.
std::optional<HostedSession> FriendSession();
// Our effect colours for the friend to see, and the friend's while connected; packed by colours/colour_set.h. Empty = none.
void OfferColours(std::string packed);
std::string FriendColours();
// The versions of the fighters that each made (moves/move_list.h), packed, as they were when the two connected. Nothing if they never did.
struct TwoMoves { std::string ours, theirs; };
std::optional<TwoMoves> SharedMoves();
// The same for the colour packs that each has (colours/pack_looks.h)
struct TwoPacks { uint8_t ours, theirs; };
std::optional<TwoPacks> SharedPacks();
// And for the old stages (menu/stage_choice.h)
struct TwoStages { uint64_t ours, theirs; };
std::optional<TwoStages> SharedStages();

}  // namespace sf3tsoereborn::online
