#include "play_online.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <mutex>
#include <random>
#include <span>
#include <utility>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>

#include "live_intercept.h"
#include "link_wire.h"
#include "live_player.h"
#include "meeting_place.h"
#include "router.h"
#include "../colours/pack_looks.h"
#include "../menu/stage_choice.h"
#include "../moves/move_screen.h"

REXCVAR_DEFINE_STRING(online_server, "https://sf3-online.syxofficial.workers.dev", "Online",
                      "Address of the server that shows the open matches; empty = play with codes only");
REXCVAR_DEFINE_BOOL(online_friends, true, "Online", "Go online by itself, so that players find each other's matches without codes");
REXCVAR_DEFINE_BOOL(online_friends_only, false, "Online", "Only friends can find our matches");

namespace sf3tsoereborn::online {

namespace {

std::mutex g_mutex;
std::string g_offered;    // the game's open match, packed; empty = none
bool g_joined = false;    // the game is in, or going to, another player's match
struct Picked {
  uint64_t identity = 0;  // the player whose match the game is joining
  std::chrono::steady_clock::time_point since{};
  bool reached = false;
};
Picked g_picked;
std::optional<Invitation> g_invitation;  // the one last accepted
bool g_invite_accepted = false;          // and the game hasn't been told yet
bool g_by_itself = false;  // the link was started for a friend's or our open match, not by the player

std::mutex g_meeting_mutex;  // before g_mutex when both are needed
std::unique_ptr<MeetingPlace> g_meeting;

Link& TheLink() {
  static Link link;
  return link;
}

std::string RandomHex(int digits) {
  std::random_device random;
  std::string text;
  while (int(text.size()) < digits) {
    char part[9];
    std::snprintf(part, sizeof(part), "%08x", unsigned(random()));
    text += part;
  }
  text.resize(size_t(digits));
  return text;
}

// What the server knows this player by. It's secret: whoever has it can be them there. So never in a log.
std::string MeetingKey() {
  const std::filesystem::path path = rex::filesystem::GetExecutableFolder() / "online-key";
  std::string text;
  {
    std::ifstream in(path, std::ios::binary);
    text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  }
  if (text.size() != 64 || text.find_first_not_of("0123456789abcdef") != text.npos) {
    text = RandomHex(64);
    std::ofstream(path, std::ios::binary | std::ios::trunc) << text;
  }
  return text;
}

// A number of this PC's own, kept in a file so that it stays the same. The PC's name goes into it as well: a copied game
// folder must not make two players the same one.
uint64_t MakeIdentity() {
  const std::filesystem::path path = rex::filesystem::GetExecutableFolder() / "online-id";
  std::string text;
  {
    std::ifstream in(path, std::ios::binary);
    text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  }
  if (text.size() != 32) {
    text = RandomHex(32);
    std::ofstream(path, std::ios::binary | std::ios::trunc) << text;
  }
  for (const char* name : {"COMPUTERNAME", "HOSTNAME", "USERNAME"}) {
    if (const char* value = std::getenv(name)) text += value;
  }
  uint64_t hash = 14695981039346656037ull;  // FNV-1a
  for (const char c : text) hash = (hash ^ uint8_t(c)) * 1099511628211ull;
  const uint64_t identity = (hash ^ hash >> 40) & kIdentityMask;
  return identity ? identity : 1;
}

LinkOptions Options() {
  LinkOptions options;
  options.identity = ThisIdentity();
  options.game = {PlaceIp(ThisPlayer()), kGamePort};
  options.stand_in = {PlaceIp(LinkPlace(ThisPlayer())), kGamePort};
  options.port = uint16_t(options.port + ThisPlayer() - 1);
  options.open_port = &OpenRouterPort;
  options.moves = moves::PackedCustoms();
  options.packs = uint8_t(colours::PacksHere());
  options.stages = menu::StagesHere();
  return options;
}

}  // namespace

void HostOnline() {
  const std::lock_guard lock(g_mutex);
  REXLOG_INFO("[online] hosting for a friend");
  g_by_itself = false;
  TheLink().Host(Options());
}

std::optional<std::string> JoinOnline(std::string_view code) {
  const std::lock_guard lock(g_mutex);
  REXLOG_INFO("[online] joining a friend");
  g_by_itself = false;
  return TheLink().Join(code, Options());
}

std::optional<std::string> EnterOnlineReply(std::string_view code) {
  const std::lock_guard lock(g_mutex);
  return TheLink().EnterReply(code);
}

void StopOnline(std::chrono::milliseconds wait) {
  const std::lock_guard lock(g_mutex);
  TheLink().Stop(wait);
}

LinkStatus OnlineStatus() {
  static LinkStatus::State last = LinkStatus::State::kOff;
  const std::lock_guard lock(g_mutex);
  LinkStatus status = TheLink().Status();
  if (status.state != last) {
    last = status.state;
    REXLOG_INFO("[online] link: {}", status.message.empty() ? "off" : status.message);
  }
  return status;
}

namespace {

void Act(const Meeting::Wish& wish) {
  using Kind = Meeting::Wish::Kind;
  const std::lock_guard lock(g_mutex);
  LinkOptions options = Options();
  options.offer_reply_after = std::chrono::milliseconds(300);  // the server takes it to the friend at once
  switch (wish.kind) {
    case Kind::kNothing: return;
    case Kind::kHost:
      REXLOG_INFO("[online] our match is open: getting ready for whoever joins");
      g_by_itself = true;
      TheLink().Host(std::move(options));
      return;
    case Kind::kJoin:
      REXLOG_INFO("[online] connecting to the player whose match was picked");
      g_by_itself = true;
      TheLink().Join(wish.code, std::move(options));
      return;
    case Kind::kReply: TheLink().EnterReply(wish.code); return;
    case Kind::kStop:
      REXLOG_INFO("[online] no match any more: leaving the link");
      TheLink().Stop();
      return;
  }
}

}  // namespace

void KeepMeeting() {
  const std::lock_guard lock(g_meeting_mutex);
  const std::string server = REXCVAR_GET(online_server);
  const bool wanted = Enabled() && !SeveralCopies() && REXCVAR_GET(online_friends) && !server.empty();
  if (!wanted) {
    if (!g_meeting) return;
    g_meeting.reset();
    // Turned off by the player. A connected friend stays, for there may be a fight on.
    const std::lock_guard guard(g_mutex);
    if (g_by_itself && TheLink().Status().state != LinkStatus::State::kConnected) TheLink().Stop();
    return;
  }
  if (g_meeting) return;
  static bool bad = false;
  const auto address = ReadMeetingAddress(server);
  if (!address) {
    if (!bad) REXLOG_WARN("[online] the setting online_server isn't an address");
    bad = true;
    return;
  }
  MeetingOptions options;
  options.address = *address;
  options.key = MeetingKey();
  options.name = ThisPlayerName();
  options.version = kOnlineVersion;
  options.look = [] {
    MeetingOptions::Now now;
    now.link = OnlineStatus();
    const std::lock_guard guard(g_mutex);
    now.mine = {g_offered, g_joined, REXCVAR_GET(online_friends_only)};
    return now;
  };
  options.act = &Act;
  options.log = [](const std::string& text) { REXLOG_INFO("[online] {}", text); };
  g_meeting = std::make_unique<MeetingPlace>(std::move(options));
}

void EndMeeting() {
  const std::lock_guard lock(g_meeting_mutex);
  g_meeting.reset();
}

bool FriendsPossible() { return !SeveralCopies() && !REXCVAR_GET(online_server).empty(); }

MeetingView Friends() {
  const std::lock_guard lock(g_meeting_mutex);
  return g_meeting ? g_meeting->View() : MeetingView{};
}
void AddFriend(std::string_view name) {
  const std::lock_guard lock(g_meeting_mutex);
  if (g_meeting) g_meeting->Add(name);
}
std::optional<Opponent> CurrentOpponent() {
  if (OnlineStatus().state != LinkStatus::State::kConnected) return std::nullopt;
  return Friends().opponent;
}
void AddOpponent() {
  const std::lock_guard lock(g_meeting_mutex);
  if (g_meeting) g_meeting->AddOpponent();
}
void AcceptFriend(int id) {
  const std::lock_guard lock(g_meeting_mutex);
  if (g_meeting) g_meeting->Accept(id);
}
void RemoveFriend(int id) {
  const std::lock_guard lock(g_meeting_mutex);
  if (g_meeting) g_meeting->Remove(id);
}

void InviteFriend(int id) {
  const std::lock_guard lock(g_meeting_mutex);
  if (g_meeting) g_meeting->InviteFriend(id);
}

void AcceptInvite() {
  const std::lock_guard lock(g_meeting_mutex);
  if (!g_meeting) return;
  const auto invite = g_meeting->View().invite;
  g_meeting->CloseInvite();
  const auto session = invite ? UnpackSession(invite->session) : std::nullopt;
  const auto identity = session ? IdentityFromAddress(std::span(session->info).subspan(8)) : std::nullopt;
  if (!identity) return;
  REXLOG_INFO("[online] accepted the invite of {}", invite->label);
  const std::lock_guard guard(g_mutex);
  g_invitation = Invitation{*identity, session->info};
  g_invite_accepted = true;
}

void DeclineInvite() {
  const std::lock_guard lock(g_meeting_mutex);
  if (g_meeting) g_meeting->CloseInvite();
}

bool InviteAccepted() {
  const std::lock_guard lock(g_mutex);
  return std::exchange(g_invite_accepted, false);
}

std::optional<Invitation> AcceptedInvite() {
  const std::lock_guard lock(g_mutex);
  return g_invitation;
}

uint64_t ThisIdentity() {
  static const uint64_t identity = SeveralCopies() ? CopyIdentity(ThisPlayer()) : MakeIdentity();
  return identity;
}

std::optional<uint32_t> IpOf(uint64_t identity) {
  if (identity == ThisIdentity()) return PlaceIp(ThisPlayer());
  if (OnlineStatus().peer == identity) return PlaceIp(LinkPlace(ThisPlayer()));
  {
    const std::lock_guard lock(g_mutex);
    if (g_picked.identity == identity) return PlaceIp(LinkPlace(ThisPlayer()));
  }
  if (SeveralCopies()) {
    for (int copy = 1; copy <= kMaxCopies; ++copy) {
      if (identity == CopyIdentity(copy)) return PlaceIp(copy);
    }
  }
  return std::nullopt;
}

std::optional<uint64_t> IdentityAt(uint32_t ip) {
  const auto place = PlaceFromIp(ip);
  if (ip == 0x7F000001 || place == ThisPlayer()) return ThisIdentity();
  if (!place) return std::nullopt;
  if (place == LinkPlace(ThisPlayer())) {
    uint64_t peer = OnlineStatus().peer;
    const std::lock_guard lock(g_mutex);
    if (!peer) peer = g_picked.identity;
    return peer ? std::optional(peer) : std::nullopt;
  }
  if (SeveralCopies() && *place <= kMaxCopies) return CopyIdentity(*place);
  return std::nullopt;
}

void OfferSession(const std::optional<HostedSession>& session) {
  const std::lock_guard lock(g_mutex);
  g_offered = session ? PackSession(*session) : std::string();
  if (session) g_picked = {};
  TheLink().SetSession(g_offered);
}

std::vector<HostedSession> OpenSessions() {
  std::vector<HostedSession> sessions;
  const uint64_t peer = OnlineStatus().peer;
  for (const OpenMatch& match : Friends().matches) {
    auto session = UnpackSession(match.session);
    const auto identity = session ? IdentityFromAddress(std::span(session->info).subspan(8)) : std::nullopt;
    if (identity && *identity != peer && *identity != ThisIdentity()) sessions.push_back(std::move(*session));
  }
  return sessions;
}

void PickSession(const SessionInfo& info) {
  const auto identity = IdentityFromAddress(std::span(info).subspan(8));
  if (!identity || OnlineStatus().peer == *identity) return;  // the link to them is there already
  const std::lock_guard lock(g_meeting_mutex);
  if (!g_meeting) return;
  for (const OpenMatch& match : g_meeting->View().matches) {
    const auto session = UnpackSession(match.session);
    if (!session || session->info != info) continue;
    REXLOG_INFO("[online] joining the match of {}", match.label);
    {
      const std::lock_guard guard(g_mutex);
      g_picked = {*identity, std::chrono::steady_clock::now(), false};
    }
    g_meeting->Pick(match.id);
    return;
  }
  REXLOG_WARN("[online] that match is gone");
}

void SetJoined(bool joined) {
  const std::lock_guard lock(g_mutex);
  g_joined = joined;
  if (!joined) g_picked = {};
}

Reach ReachOf(uint32_t ip) {
  const LinkStatus link = OnlineStatus();
  Picked picked;
  {
    const std::lock_guard lock(g_mutex);
    if (ip != PlaceIp(LinkPlace(ThisPlayer())) || !g_picked.identity || g_picked.reached) return Reach::kReady;
    if (link.state == LinkStatus::State::kConnected && link.peer == g_picked.identity) {
      g_picked.reached = true;
      REXLOG_INFO("[online] connected after {} ms",
                  std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - g_picked.since).count());
      return Reach::kReady;
    }
    picked = g_picked;
  }
  const std::lock_guard lock(g_meeting_mutex);
  const bool may_come = g_meeting && g_meeting->Reaching() && std::chrono::steady_clock::now() - picked.since < std::chrono::seconds(15);
  return may_come ? Reach::kWaiting : Reach::kNever;
}

bool SessionArrived() {
  const std::lock_guard lock(g_mutex);
  return TheLink().PeerHasSession();
}

std::optional<HostedSession> FriendSession() {
  std::string packed;
  {
    const std::lock_guard lock(g_mutex);
    packed = TheLink().PeerSession();
  }
  return packed.empty() ? std::nullopt : UnpackSession(packed);
}

void OfferColours(std::string packed) {
  const std::lock_guard lock(g_mutex);
  TheLink().SetColours(std::move(packed));
}

std::string FriendColours() {
  const std::lock_guard lock(g_mutex);
  return TheLink().PeerColours();
}

std::optional<TwoMoves> SharedMoves() {
  const std::lock_guard lock(g_mutex);
  auto both = TheLink().Moves();
  if (!both) return std::nullopt;
  return TwoMoves{std::move(both->first), std::move(both->second)};
}

std::optional<TwoPacks> SharedPacks() {
  const std::lock_guard lock(g_mutex);
  const auto both = TheLink().Packs();
  if (!both) return std::nullopt;
  return TwoPacks{both->first, both->second};
}

std::optional<TwoStages> SharedStages() {
  const std::lock_guard lock(g_mutex);
  const auto both = TheLink().Stages();
  if (!both) return std::nullopt;
  return TwoStages{both->first, both->second};
}

}  // namespace sf3tsoereborn::online
