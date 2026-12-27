#include "play_online.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <mutex>
#include <random>

#include <rex/filesystem.h>
#include <rex/logging.h>

#include "live_intercept.h"
#include "live_player.h"
#include "router.h"

namespace sf3tsoereborn::online {

namespace {

std::mutex g_mutex;

Link& TheLink() {
  static Link link;
  return link;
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
    std::random_device random;
    char part[9];
    text.clear();
    for (int i = 0; i < 4; ++i) {
      std::snprintf(part, sizeof(part), "%08x", unsigned(random()));
      text += part;
    }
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
  return options;
}

}  // namespace

void HostOnline() {
  const std::lock_guard lock(g_mutex);
  REXLOG_INFO("[online] hosting for a friend");
  TheLink().Host(Options());
}

std::optional<std::string> JoinOnline(std::string_view code) {
  const std::lock_guard lock(g_mutex);
  REXLOG_INFO("[online] joining a friend");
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

uint64_t ThisIdentity() {
  static const uint64_t identity = SeveralCopies() ? CopyIdentity(ThisPlayer()) : MakeIdentity();
  return identity;
}

std::optional<uint32_t> IpOf(uint64_t identity) {
  if (identity == ThisIdentity()) return PlaceIp(ThisPlayer());
  if (OnlineStatus().peer == identity) return PlaceIp(LinkPlace(ThisPlayer()));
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
    const uint64_t peer = OnlineStatus().peer;
    return peer ? std::optional(peer) : std::nullopt;
  }
  if (SeveralCopies() && *place <= kMaxCopies) return CopyIdentity(*place);
  return std::nullopt;
}

void OfferSession(const std::optional<HostedSession>& session) {
  const std::lock_guard lock(g_mutex);
  TheLink().SetSession(session ? PackSession(*session) : std::string());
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

}  // namespace sf3tsoereborn::online
