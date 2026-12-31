#include "live_answers.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <vector>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xsocket.h>
#include <rex/system/xthread.h>

#include "live_intercept.h"
#include "live_player.h"
#include "live_session.h"
#include "live_socket.h"
#include "play_online.h"
#include "rules/rules_hook.h"
#include "session_folder.h"

REXCVAR_DECLARE(int32_t, online_test_delay_ms);  // live_intercept.cpp

namespace sf3tsoereborn::online {

namespace {

constexpr uint32_t kPending = 0x103;     // an XWSAOVERLAPPED's status while it waits (the game looks: 0x826B5C98)
constexpr uint32_t kCancelled = 0xC0000120;
constexpr uint32_t kOverflow = 0x80000005;
constexpr uint32_t kErrorIoPending = 997;
constexpr uint32_t kErrorIoIncomplete = 996;
constexpr uint32_t kErrorAborted = 995;
constexpr uint32_t kErrorTooBig = 10040;
constexpr uint32_t kErrorNotSocket = 10038;
constexpr uint32_t kErrorReset = 10054;

std::span<uint8_t> At(uint8_t* base, uint32_t address, size_t size) { return {base + address, size}; }
uint32_t Read(const uint8_t* base, uint32_t address) { return Load32({base + address, 4}, 0); }
void Write(uint8_t* base, uint32_t address, uint32_t value) {
  if (address) Store32(At(base, address, 4), 0, value);
}
void Write64(uint8_t* base, uint32_t address, uint64_t value) {
  Write(base, address, uint32_t(value >> 32));
  Write(base, address + 4, uint32_t(value));
}
// The arguments after the eighth are on the game's stack.
uint32_t StackArgument(const PPCContext& ctx, const uint8_t* base, int index) {
  return Read(base, ctx.r1.u32 + 0x54 + 8 * uint32_t(index - 8));
}
uint64_t Random64() {
  std::random_device device;
  return uint64_t(device()) << 32 | device();
}
std::string Ip(uint32_t ip, uint32_t port) {
  char text[32];
  std::snprintf(text, sizeof(text), "%u.%u.%u.%u:%u", unsigned(ip >> 24), unsigned(ip >> 16 & 255),
                unsigned(ip >> 8 & 255), unsigned(ip & 255), unsigned(port));
  return text;
}

// ---- Sessions ----

class Sessions {
 public:
  void SetContext(uint32_t id, uint32_t value) {
    const std::lock_guard lock(mutex_);
    contexts_[id] = value;
    if (hosted_) hosted_->contexts[id] = value;
    if (hosted_ && id == kGameTypeContext && UseChosenRules()) Publish();
    // Otherwise not published for this alone: the menus set contexts all the time, and a change shows at the next Publish.
  }
  void SetProperty(uint32_t id, uint32_t value) {
    const std::lock_guard lock(mutex_);
    properties_[id] = value;
    if (hosted_) hosted_->properties[id] = value;
  }
  // The host's dip switches go with the session; only the lobby's menu changes them after this. A friend can't find the session without also
  // getting them, so both PCs always have the same rules. Player matches only: ranked ones and tournaments have the arcade rules.
  void Host(const HostRequest& request, const std::optional<rules::RuleBytes>& chosen, uint8_t* base) {
    const std::lock_guard lock(mutex_);
    HostedSession session;
    session.info = MakeSessionInfo(PlayerAddress(ThisIdentity()), Random64());
    session.public_slots = std::min(request.public_slots, 64u);
    session.private_slots = std::min(request.private_slots, 64u);
    session.contexts = contexts_;
    session.properties = properties_;
    std::copy(session.info.begin(), session.info.end(), base + request.info);
    Write64(base, request.nonce, Random64());
    hosted_ = std::move(session);
    chosen_ = chosen;
    // What kind of match the menus are making: 1 a player match, 2 ranked, 3 a tournament. To Xbox Live a tournament is a player match too.
    constexpr uint32_t kMatchSettings = 0x83358604, kKind = 0x24, kTournament = 3;
    const uint32_t settings = Read(base, kMatchSettings);
    tournament_ = settings && Read(base, settings + kKind) == kTournament;
    joined_.reset();
    SetJoined(false);
    hosted_->rules = RulesText();
    TakeOwnRules();
    Publish();
    REXLOG_INFO("[online] hosting a session for {} players", hosted_->public_slots + hosted_->private_slots);
  }
  // Takes on the rules of the session the game is joining.
  void Join(const SessionInfo& info) {
    const auto same = [&](const HostedSession& session) { return session.info == info; };
    std::vector<HostedSession> known = Browse();  // the host may have changed something since the search
    auto session = std::find_if(known.begin(), known.end(), same);
    {
      const std::lock_guard lock(mutex_);
      joined_ = info;
      if (session == known.end()) {
        known = found_;
        session = std::find_if(known.begin(), known.end(), same);
      }
      joined_rules_ = session == known.end() ? std::nullopt : std::optional(session->rules);
    }
    SetJoined(true);
    PickSession(info);
    if (session == known.end()) {
      REXLOG_WARN("[rules] joining a match that no search found; using the arcade rules");
      rules::SetOnlineRules(rules::ArcadeRules());
      return;
    }
    rules::SetOnlineRules(rules::FromText(session->rules));
    REXLOG_INFO("[rules] the match we're joining has changed switches: {}",
                session->rules.empty() ? "none" : session->rules);
  }
  void Found(const std::vector<HostedSession>& sessions) {
    const std::lock_guard lock(mutex_);
    found_ = sessions;
  }
  void Players(int change) {
    const std::lock_guard lock(mutex_);
    if (!hosted_) return;
    hosted_->filled = uint32_t(std::max(0, int(hosted_->filled) + change));
    Publish();
    REXLOG_INFO("[online] our session now has {} players", hosted_->filled);
  }
  std::optional<rules::RuleBytes> Rules() {
    const std::lock_guard lock(mutex_);
    if (!hosted_ || !PlayerMatch()) return std::nullopt;
    return chosen_.value_or(rules::DefaultRules());
  }
  void ChangeRules(const rules::RuleBytes& changed) {
    const std::lock_guard lock(mutex_);
    if (!hosted_) return;
    chosen_ = changed;
    if (UseChosenRules()) Publish();
  }
  // The host can change the rules while we're in the lobby. The session itself stays the same one.
  bool Follow() {
    std::optional<SessionInfo> joined;
    {
      const std::lock_guard lock(mutex_);
      joined = joined_;
    }
    if (!joined) return false;
    for (const HostedSession& session : List()) {
      if (session.info != *joined) continue;
      const std::lock_guard lock(mutex_);
      const auto rules = rules::FromText(session.rules);
      if (joined_ != joined || session.rules == joined_rules_ || !rules) return false;
      joined_rules_ = session.rules;
      rules::SetOnlineRules(rules);
      REXLOG_INFO("[rules] the host changed the switches: {}", session.rules.empty() ? "none" : session.rules);
      return true;
    }
    return false;
  }
  void Close() {
    const std::lock_guard lock(mutex_);
    joined_.reset();
    SetJoined(false);
    if (!hosted_) return;
    hosted_.reset();
    OfferSession(std::nullopt);
    if (SeveralCopies()) Folder().Remove();
    REXLOG_INFO("[online] closed our session");
  }
  void Tick() {
    const std::lock_guard lock(mutex_);
    if (hosted_ && SeveralCopies()) Folder().Tick();
  }
  // For a search: that of the player we're linked to, and everybody's open ones.
  std::vector<HostedSession> Browse() {
    std::vector<HostedSession> sessions = List();
    for (HostedSession& session : OpenSessions()) {
      const auto same = [&](const HostedSession& one) { return one.info == session.info; };
      if (std::ranges::none_of(sessions, same)) sessions.push_back(std::move(session));
    }
    return sessions;
  }
  // The other player's session while linked to one; else, in a test, those of the other copies.
  std::vector<HostedSession> List() {
    if (auto session = FriendSession()) return {std::move(*session)};
    if (!SeveralCopies() || OnlineStatus().state == LinkStatus::State::kConnected) return {};
    const std::lock_guard lock(mutex_);
    return Folder().List();
  }

 private:
  bool PlayerMatch() const {
    const auto type = hosted_->contexts.find(kGameTypeContext);
    return !tournament_ && type != hosted_->contexts.end() && type->second == 1;
  }
  std::string RulesText() const { return rules::ToText(PlayerMatch() ? chosen_.value_or(rules::DefaultRules()) : rules::ArcadeRules()); }
  // From the text, as the friend's PC does it, so that both have the same
  void TakeOwnRules() {
    rules::SetOnlineRules(rules::FromText(hosted_->rules));
    REXLOG_INFO("[rules] our match{} has changed switches: {}", PlayerMatch() ? "" : " (ranked or a tournament)", hosted_->rules.empty() ? "none" : hosted_->rules);
  }
  // Gives our session the chosen rules when it's a player match, and those of the arcade otherwise. True when that changed something.
  bool UseChosenRules() {
    const std::string text = RulesText();
    if (text == hosted_->rules) return false;
    hosted_->rules = text;
    TakeOwnRules();
    return true;
  }
  // Made on first use, when the settings have been read.
  SessionFolder& Folder() {
    if (!folder_) folder_.emplace(rex::filesystem::GetExecutableFolder() / "sessions", ThisPlayer());
    return *folder_;
  }
  void Publish() {
    OfferSession(hosted_);
    if (SeveralCopies() && !Folder().Publish(*hosted_)) REXLOG_WARN("[online] cannot write to the sessions folder");
  }

  std::mutex mutex_;
  std::map<uint32_t, uint32_t> contexts_, properties_;
  std::optional<HostedSession> hosted_;
  std::optional<rules::RuleBytes> chosen_;  // the dip switches when hosted_ was made
  bool tournament_ = false;  // hosted_ is one
  std::vector<HostedSession> found_;  // by the last search
  std::optional<SessionInfo> joined_;  // the match we joined
  std::optional<std::string> joined_rules_;  // nothing: no search has found that match yet, so the first that does counts
  std::optional<SessionFolder> folder_;
};

Sessions& TheSessions() {
  static Sessions sessions;
  return sessions;
}

void Search(std::span<const uint8_t> message, uint8_t* base) {
  const uint32_t most = Load32(message, 8);
  const uint32_t contexts = Load32(message, 12) & 0xFFFF, context_address = Load32(message, 20);
  const uint32_t size = Load32(message, 24), results = Load32(message, 28);
  if (!results || size < 8 || size > 0x100000) return;
  std::map<uint32_t, uint32_t> wanted;
  if (context_address && contexts <= 64) wanted = ReadContexts(At(base, context_address, contexts * 8), contexts);
  std::vector<HostedSession> found = TheSessions().Browse();
  const size_t open = found.size();
  std::erase_if(found, [&](const HostedSession& session) {
    return !Matches(session, wanted) || !rules::FromText(session.rules);
  });
  if (found.size() > most) found.resize(most);
  TheSessions().Found(found);
  const size_t shown = WriteSearchResults(At(base, results, size), results, found);
  std::string note = "  search: " + std::to_string(open) + " open, " + std::to_string(shown) + " shown; asked for";
  for (const auto& [id, value] : wanted) {
    char text[32];
    std::snprintf(text, sizeof(text), " %x=%x", unsigned(id), unsigned(value));
    note += text;
  }
  LogNote("search", note);
}

// ---- Packets ----

std::optional<NativeSocket> Native(uint32_t handle) {
  auto socket = REX_KERNEL_OBJECTS()->LookupObject<rex::system::XSocket>(handle);
  if (!socket || socket->native_handle() == uint64_t(-1)) return std::nullopt;
  return socket->native_handle();
}

void SetError(uint32_t error) { rex::system::XThread::SetLastError(error); }

struct ReceiveTarget {
  uint32_t bytes, flags, from, from_length, overlapped;
};

// Tells the game a receive has ended. Its status goes last: the game may be watching it from another thread.
void Report(uint8_t* base, const ReceiveTarget& target, const Received& received) {
  if (received.status == Received::Status::kPacket || received.status == Received::Status::kTooBig) {
    if (target.from) {
      const auto address = At(base, target.from, 16);
      std::fill(address.begin(), address.end(), uint8_t{0});
      address[1] = 2;  // AF_INET
      address[2] = uint8_t(received.from.port >> 8), address[3] = uint8_t(received.from.port);
      Store32(address, 4, received.from.ip);
      Write(base, target.from_length, 16);
    }
    LogNote("packets from " + Ip(received.from.ip, received.from.port),
            "  packets from " + Ip(received.from.ip, received.from.port));
  }
  if (!target.overlapped) return;
  uint32_t status = 0;
  if (received.status == Received::Status::kTooBig) status = kOverflow;
  if (received.status == Received::Status::kClosed) status = kCancelled;
  if (received.status == Received::Status::kFailed) status = kCancelled;
  Write(base, target.overlapped + 4, uint32_t(received.size));
  std::atomic_ref<uint32_t> word(*reinterpret_cast<uint32_t*>(base + target.overlapped));
  uint32_t swapped;
  uint8_t bytes[4];
  Store32(bytes, 0, status);
  std::memcpy(&swapped, bytes, 4);
  word.store(swapped, std::memory_order_release);
}

}  // namespace

// ---- Players ----

void GetXuid(PPCFunc* original, PPCContext& ctx, uint8_t* base) {
  if (ctx.r3.u32 != 0 || !ctx.r5.u32) return original(ctx, base);
  Write64(base, ctx.r5.u32, PlayerXuid(ThisIdentity()));
  ctx.r3.u64 = 0;
}

void GetName(PPCFunc* original, PPCContext& ctx, uint8_t* base) {
  if (ctx.r3.u32 != 0 || !ctx.r4.u32 || !ctx.r5.u32) return original(ctx, base);
  const std::string name = ThisPlayerName();
  const auto buffer = At(base, ctx.r4.u32, std::min(ctx.r5.u32, 16u));
  std::fill(buffer.begin(), buffer.end(), uint8_t{0});
  std::copy_n(name.begin(), std::min(name.size(), buffer.size() - 1), buffer.begin());
  ctx.r3.u64 = 0;
}

void GetTitleAddress(PPCFunc*, PPCContext& ctx, uint8_t* base) {
  const LiveAddress address = PlayerAddress(ThisIdentity());
  std::copy(address.begin(), address.end(), base + ctx.r4.u32);
  ctx.r3.u64 = 4;  // XNET_GET_XNADDR_STATIC, what the toolkit gives
}

// (caller, XNADDR*, XNKID*, IN_ADDR* out)
void AddressToIp(PPCFunc*, PPCContext& ctx, uint8_t* base) {
  const auto identity = IdentityFromAddress(At(base, ctx.r4.u32, kAddressSize));
  const auto ip = identity ? IpOf(*identity) : std::nullopt;
  if (ip) Write(base, ctx.r6.u32, *ip);
  ctx.r3.u64 = ip ? 0 : 1;
}

// (caller, IN_ADDR, XNADDR* out, XNKID* out)
void IpToAddress(PPCFunc*, PPCContext& ctx, uint8_t* base) {
  const auto player = IdentityAt(ctx.r4.u32);
  if (player && ctx.r5.u32) {
    const LiveAddress address = PlayerAddress(*player);
    std::copy(address.begin(), address.end(), base + ctx.r5.u32);
  }
  if (player && ctx.r6.u32) {
    const auto id = At(base, ctx.r6.u32, 8);
    std::fill(id.begin(), id.end(), uint8_t{0});
  }
  ctx.r3.u64 = player ? 0 : 1;
}

// (caller, XNADDR*, ULONGLONG* out)
void AddressToMachine(PPCFunc*, PPCContext& ctx, uint8_t* base) {
  const auto player = IdentityFromAddress(At(base, ctx.r4.u32, kAddressSize));
  if (player) Write64(base, ctx.r5.u32, PlayerMachine(*player));
  ctx.r3.u64 = player ? 0 : 1;
}

// ---- Sessions ----

// (app, message, overlapped, buffer, length)
void StartMessage(PPCFunc* original, PPCContext& ctx, uint8_t* base) {
  const uint32_t message = ctx.r4.u32, overlapped = ctx.r5.u32, address = ctx.r6.u32, length = ctx.r7.u32;
  if (ctx.r3.u32 != kXgiApp || !address || length < 8 || length > 64) return original(ctx, base);
  const std::span<const uint8_t> buffer = At(base, address, length);
  // Answers are written before the toolkit reports the message as done: the game may read them as soon as that happens.
  switch (message) {
    case kSetContext:
      if (length >= 24) TheSessions().SetContext(Load32(buffer, 16), Load32(buffer, 20));
      break;
    case kSetProperty:
      if (length >= 28 && Load32(buffer, 20) == 4 && Load32(buffer, 24)) {
        TheSessions().SetProperty(Load32(buffer, 16), Read(base, Load32(buffer, 24)));
      }
      break;
    case kSessionCreate:
      if (const auto host = ReadHostRequest(buffer)) {
        TheSessions().Host(*host, rules::SavedRules(ctx, base), base);
      } else if (const auto joining = ReadJoinRequest(buffer)) {
        SessionInfo info;
        std::copy_n(base + *joining, info.size(), info.begin());
        TheSessions().Join(info);
      }
      break;
    case kSessionJoin:
      TheSessions().Players(int(std::min(Load32(buffer, 4), 64u)));
      break;
    case kSessionDelete:
      TheSessions().Close();
      rules::SetOnlineRules(std::nullopt);  // the match is over, for the friend's PC too
      break;
    case kSessionSearchEx:
      if (length >= 32) Search(buffer, base);
      break;
    case kSessionLeave:  // the toolkit doesn't know this one
      TheSessions().Players(-int(std::min(Load32(buffer, 4), 64u)));
      SetError(0);
      if (overlapped) {
        REX_KERNEL_STATE()->CompleteOverlappedImmediate(overlapped, 0);
        ctx.r3.u64 = kErrorIoPending;
      } else {
        ctx.r3.u64 = 0;
      }
      return;
    default:
      break;
  }
  original(ctx, base);
}

// (app, message, arguments, their list). XInviteGetAcceptedInfo, the only one of these that needs us, is made by sub_826984F0: the list
// has 16 bytes for each argument, with its value in the last 8. The first is the player, the second where the XINVITE_INFO goes.
void DirectMessage(PPCFunc* original, PPCContext& ctx, uint8_t* base) {
  constexpr uint32_t kLiveBaseApp = 0xFC, kInviteGetAccepted = 0x00058023, kTitle = 0x58410B16;
  if (ctx.r3.u32 != kLiveBaseApp || ctx.r4.u32 != kInviteGetAccepted) return original(ctx, base);
  const auto invite = AcceptedInvite();
  const uint32_t info = ctx.r6.u32 ? Read(base, ctx.r6.u32 + 0x1C) : 0;
  if (!invite || !info) {
    REXLOG_WARN("[online] the game asked for an invite that isn't there");
    ctx.r3.u64 = 0x80004005;  // E_FAIL
    return;
  }
  Write64(base, info, PlayerXuid(ThisIdentity()));
  Write64(base, info + 8, PlayerXuid(invite->from));
  Write(base, info + 0x10, kTitle);
  std::copy(invite->session.begin(), invite->session.end(), base + info + 0x14);
  Write(base, info + 0x50, 1);  // from inside a game
  REXLOG_INFO("[online] the game goes to the match we were invited to");
  ctx.r3.u64 = 0;
}

// The toolkit always fails this, and the game then says "Failed to host game".
void QosListen(PPCFunc*, PPCContext& ctx, uint8_t*) { ctx.r3.u64 = 0; }

// (caller, count, XNADDR**, XNKID**, XNKEY**, server count, servers, service ids, probes, bits per second, flags, event,
// XNQOS** out): how good the connection to each host is. Answered at once.
void QosLookup(PPCFunc*, PPCContext& ctx, uint8_t* base) {
  const uint32_t count = std::min(ctx.r4.u32, 128u), event = StackArgument(ctx, base, 11);
  const uint32_t out = StackArgument(ctx, base, 12);
  const uint32_t size = 8 + 24 * std::max(count, 1u);
  const uint32_t block = REX_KERNEL_MEMORY()->SystemHeapAlloc(size);
  if (!block || !out) {
    ctx.r3.u64 = 1;
    return;
  }
  const auto bytes = At(base, block, size);
  std::fill(bytes.begin(), bytes.end(), uint8_t{0});
  // Before we're connected to a host nobody knows; 50 is a guess in the middle. The lobby shows the real one.
  const int measured = OnlineStatus().ping_ms;
  const auto ping = uint16_t(measured < 0 ? 50 : std::clamp(measured, 1, 999));
  Store32(bytes, 0, count);  // the second word, how many are still being checked, stays 0
  for (uint32_t i = 0; i < count; ++i) {
    const auto entry = bytes.subspan(8 + 24 * i, 24);
    entry[0] = 0x03;               // finished, and the host answered
    entry[3] = entry[5] = 8;       // probes sent, received
    entry[12] = entry[14] = uint8_t(ping >> 8);  // fastest and middle round trip, milliseconds
    entry[13] = entry[15] = uint8_t(ping);
    Store32(entry, 16, 10000000);  // bits per second, up and down
    Store32(entry, 20, 10000000);
  }
  Write(base, out, block);
  if (event) REXLOG_WARN("[online] XNetQosLookup was given an event, which isn't supported yet");
  ctx.r3.u64 = 0;
}

void Succeed(PPCFunc*, PPCContext& ctx, uint8_t*) { ctx.r3.u64 = 0; }

// (caller, IN_ADDR). While it's "pending" the game keeps knocking without counting its tries (0x826AA010).
void ConnectStatus(PPCFunc*, PPCContext& ctx, uint8_t*) {
  const Reach reach = ReachOf(ctx.r4.u32);
  ctx.r3.u64 = reach == Reach::kWaiting ? 1 : reach == Reach::kReady ? 2 : 3;  // XNET_CONNECT_STATUS_PENDING, CONNECTED, LOST
}

void TickSessions() {
  TheSessions().Tick();
  KeepMeeting();
}

std::optional<rules::RuleBytes> HostedRules() { return TheSessions().Rules(); }
void ChangeHostedRules(const rules::RuleBytes& changed) { TheSessions().ChangeRules(changed); }
bool FriendHasSession() { return SessionArrived(); }
bool FollowHostRules() { return TheSessions().Follow(); }

// ---- Packets ----

// (caller, socket, sockaddr*, length): "any address" becomes this player's own.
void Bind(PPCFunc* original, PPCContext& ctx, uint8_t* base) {
  const uint32_t address = ctx.r5.u32;
  if (!address || Read(base, address + 4) != 0) return original(ctx, base);
  Write(base, address + 4, PlaceIp(ThisPlayer()));
  original(ctx, base);
  Write(base, address + 4, 0);
}

void CloseSocket(PPCFunc* original, PPCContext& ctx, uint8_t* base) {
  if (const auto socket = Native(ctx.r4.u32)) StopReceiving(*socket);
  original(ctx, base);
}

// (caller, socket, WSABUF*, count, bytes out, flags, sockaddr* out, its length, overlapped, completion routine)
void ReceiveFrom(PPCFunc*, PPCContext& ctx, uint8_t* base) {
  const auto socket = Native(ctx.r4.u32);
  const uint32_t buffers = ctx.r5.u32;
  const ReceiveTarget target{ctx.r7.u32, ctx.r8.u32, ctx.r9.u32, ctx.r10.u32, StackArgument(ctx, base, 8)};
  ctx.r3.s64 = -1;
  if (!socket || !buffers || ctx.r6.u32 != 1) {  // the game always gives one buffer
    SetError(kErrorNotSocket);
    return;
  }
  const auto buffer = At(base, Read(base, buffers + 4), Read(base, buffers));
  if (const auto received = ReceiveNow(*socket, buffer)) {
    if (received->status == Received::Status::kPacket) {
      Report(base, target, *received);
      Write(base, target.bytes, uint32_t(received->size));
      Write(base, target.flags, 0);
      ctx.r3.u64 = 0;
    } else {
      SetError(received->status == Received::Status::kTooBig ? kErrorTooBig : kErrorNotSocket);
    }
    return;
  }
  if (!target.overlapped) {
    SetError(10035);  // would have to wait
    return;
  }
  Write(base, target.overlapped + 4, 0);
  Write(base, target.overlapped, kPending);
  ReceiveLater(*socket, buffer, [base, target](const Received& received) {
    // Only what outlives the call: `bytes` and `flags` are on the stack of a function that has returned.
    Report(base, {0, 0, target.from, target.from_length, target.overlapped}, received);
  });
  SetError(kErrorIoPending);
}

// (caller, socket, overlapped, bytes out, wait, flags out)
void OverlappedResult(PPCFunc*, PPCContext& ctx, uint8_t* base) {
  const uint32_t overlapped = ctx.r5.u32, bytes = ctx.r6.u32, flags = ctx.r8.u32;
  const uint32_t status = Read(base, overlapped);
  ctx.r3.u64 = 0;
  if (status == kPending) {
    SetError(kErrorIoIncomplete);
    return;
  }
  Write(base, bytes, Read(base, overlapped + 4));
  Write(base, flags, 0);
  if (status == 0) {
    ctx.r3.u64 = 1;
  } else {
    SetError(status == kOverflow ? kErrorTooBig : kErrorAborted);
  }
}

// (caller, socket, WSABUF*, count, bytes out, flags, sockaddr*, its length, overlapped, completion routine)
void SendTo(PPCFunc*, PPCContext& ctx, uint8_t* base) {
  const auto socket = Native(ctx.r4.u32);
  const uint32_t buffers = ctx.r5.u32, count = ctx.r6.u32, bytes = ctx.r7.u32, address = ctx.r9.u32;
  ctx.r3.s64 = -1;
  if (!socket || !buffers || !address || count > 16) {
    SetError(kErrorNotSocket);
    return;
  }
  std::vector<uint8_t> packet;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t size = Read(base, buffers + 8 * i), data = Read(base, buffers + 8 * i + 4);
    if (size > 0x10000 || packet.size() + size > 0x10000) {
      SetError(kErrorTooBig);
      return;
    }
    packet.insert(packet.end(), base + data, base + data + size);
  }
  Sender to{Read(base, address + 4), uint16_t(Read(base, address) & 0xFFFF)};
  if (to.ip == 0x7F000001) to.ip = PlaceIp(ThisPlayer());  // "this console"
  const std::string name = Ip(to.ip, to.port);
  if (!PlaceFromIp(to.ip)) {  // the game only ever knows places on this PC (live_player.h)
    LogNote("not sent " + name, "  packets to " + name + " are not sent: not one of our players");
    SetError(kErrorReset);
    return;
  }
  const int delay = std::clamp(int(REXCVAR_GET(online_test_delay_ms)), 0, 1000);
  bool sent = true;
  if (delay) {
    SendPacketLater(*socket, packet, to, std::chrono::milliseconds(delay));
  } else {
    sent = SendPacket(*socket, packet, to);
  }
  LogNote("packets to " + name, "  packets to " + name + (sent ? "" : " (failed)"));
  Write(base, bytes, uint32_t(packet.size()));
  ctx.r3.u64 = 0;
}

}  // namespace sf3tsoereborn::online
