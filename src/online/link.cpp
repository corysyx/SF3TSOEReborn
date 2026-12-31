#include "link.h"

#include <algorithm>
#include <array>
#include <condition_variable>
#include <mutex>
#include <random>
#include <span>
#include <thread>

#include "link_wire.h"
#include "live_socket.h"

namespace sf3tsoereborn::online {

namespace {

using Clock = std::chrono::steady_clock;
using std::chrono::milliseconds;
using State = LinkStatus::State;

constexpr milliseconds kKnockEvery{250};
constexpr milliseconds kPingEvery{500};
constexpr milliseconds kSessionEvery{1000};
constexpr milliseconds kColoursEvery{250};    // a few KB at most, so there is no answer to it
constexpr milliseconds kSessionAgain{100};  // until the other side has said it arrived
constexpr milliseconds kAskAddressEvery{500};     // until the first answer
constexpr milliseconds kKeepAddressEvery{15000};  // then, so that the router keeps our place

template <typename T>
void FillRandom(T& bytes) {
  std::random_device device;
  for (auto& byte : bytes) byte = uint8_t(device());
}

std::span<const uint8_t> Bytes(const std::string& text) {
  return {reinterpret_cast<const uint8_t*>(text.data()), text.size()};
}

// Something to do again every so often.
class Every {
 public:
  explicit Every(milliseconds time) : time_(time) {}
  bool Due(Clock::time_point now) {
    if (now < next_) return false;
    next_ = now + time_;
    return true;
  }
  milliseconds Time() const { return time_; }

 private:
  milliseconds time_;
  Clock::time_point next_{};
};

}  // namespace

// One session of hosting or joining. Lives until its threads are done, even after the Link has let go of it.
class Link::Run : public std::enable_shared_from_this<Run> {
 public:
  Run(LinkOptions options, JoinCode code, bool host) : options_(std::move(options)), code_(code), host_(host) {
    if (!options_.version) options_.version = kOnlineVersion;
    status_.state = State::kStarting;
    status_.message = host ? "Getting your code..." : "Starting...";
  }

  void Start() {
    std::thread([self = shared_from_this()] { self->Work(); }).detach();
  }

  void Stop() {
    const std::lock_guard lock(mutex_);
    stop_ = true;
  }

  void WaitDone(milliseconds longest) {
    std::unique_lock lock(mutex_);
    changed_.wait_for(lock, longest, [&] { return done_ && router_done_; });
  }

  LinkStatus Status() const {
    const std::lock_guard lock(mutex_);
    return status_;
  }

  void AddCandidates(const JoinCode& code) {
    const std::lock_guard lock(mutex_);
    for (const NetAddress& address : {code.internet, code.home}) AddCandidate(address);
  }

  void SetSession(std::string packed) {
    const std::lock_guard lock(mutex_);
    if (packed == session_) return;
    session_ = std::move(packed);
    session_changed_ = true;
    peer_has_session_ = false;
  }
  bool PeerHasSession() const {
    const std::lock_guard lock(mutex_);
    return status_.state == State::kConnected && peer_has_session_;
  }
  std::string PeerSession() const {
    const std::lock_guard lock(mutex_);
    return status_.state == State::kConnected ? peer_session_ : std::string();
  }
  void SetColours(std::string packed) {
    const std::lock_guard lock(mutex_);
    if (packed == colours_) return;
    colour_parts_ = SplitColours(packed);
    colours_ = std::move(packed);
    send_colours_ = Every(kColoursEvery);  // now
  }
  std::string PeerColours() const {
    const std::lock_guard lock(mutex_);
    return status_.state == State::kConnected ? peer_colours_ : std::string();
  }
  std::optional<std::pair<std::string, std::string>> Moves() const {
    const std::lock_guard lock(mutex_);
    if (!peer_moves_) return std::nullopt;
    return std::pair{options_.moves, *peer_moves_};
  }
  std::optional<std::pair<uint8_t, uint8_t>> Packs() const {
    const std::lock_guard lock(mutex_);
    if (!peer_moves_) return std::nullopt;
    return std::pair{options_.packs, peer_packs_};
  }
  std::optional<std::pair<uint64_t, uint64_t>> Stages() const {
    const std::lock_guard lock(mutex_);
    if (!peer_moves_) return std::nullopt;
    return std::pair{options_.stages, peer_stages_};
  }
  uint64_t token() const { return code_.token; }
  bool host() const { return host_; }

 private:
  void AddCandidate(NetAddress address) {
    if (address.Known() && candidates_.size() < 8 && std::ranges::find(candidates_, address) == candidates_.end()) {
      candidates_.push_back(address);
    }
  }

  // With the lock held.
  void Say(State state, std::string message) {
    status_.state = state;
    status_.message = std::move(message);
  }

  void Send(NetAddress to, Packet::Type type, std::span<const uint8_t> body = {}) {
    SendPacket(outside_, WritePacket(code_.token, type, body), to);
  }

  void Work() {
    if (Open()) {
      FindAddresses();
      for (;;) {
        const std::array sockets = {outside_, inside_};
        WaitForPacket(sockets, milliseconds(20));
        ReadOutside();
        ReadInside();
        const std::lock_guard lock(mutex_);
        if (stop_ || status_.state == State::kFailed) break;
        Step(Clock::now());
      }
      {
        const std::lock_guard lock(mutex_);
        if (peer_.Known()) {
          for (int i = 0; i < 3; ++i) Send(peer_, Packet::Type::kBye);
        }
      }
      ShutSocket(outside_);
      ShutSocket(inside_);
    }
    {
      const std::lock_guard lock(mutex_);
      if (status_.state != State::kFailed) status_ = {};
      stop_ = done_ = true;
    }
    changed_.notify_all();
  }

  bool Open() {
    // A run that was just stopped may still hold the addresses for a moment.
    std::optional<NativeSocket> inside, outside;
    for (int i = 0; i < 60 && !inside; ++i) {
      inside = OpenSocket(options_.stand_in);
      if (!inside) std::this_thread::sleep_for(milliseconds(50));
    }
    for (int i = 0; i < 10 && !outside; ++i) {
      outside = OpenSocket({0, options_.port});
      if (!outside) std::this_thread::sleep_for(milliseconds(50));
    }
    if (!outside) outside = OpenSocket({0, 0});
    if (inside && outside) {
      inside_ = *inside;
      outside_ = *outside;
      if (!options_.home_ip) options_.home_ip = HomeIp();
      own_home_ = {options_.home_ip, SocketPort(outside_)};
      return true;
    }
    if (inside) ShutSocket(*inside);
    if (outside) ShutSocket(*outside);
    const std::lock_guard lock(mutex_);
    Say(State::kFailed, "Couldn't open a connection on this PC. Close other copies of the game and try again.");
    return false;
  }

  // Name lookups and the router can take seconds, so each has a thread of its own.
  void FindAddresses() {
    FillRandom(stun_id_);
    started_ = Clock::now();
    std::thread([self = shared_from_this()] {
      for (const auto& [name, port] : self->options_.address_servers) {
        const auto server = FindServer(name.c_str(), port);
        const std::lock_guard lock(self->mutex_);
        if (server) self->stun_servers_.push_back(*server);
      }
      const std::lock_guard lock(self->mutex_);
      self->servers_looked_up_ = true;
    }).detach();
    if (!host_ || !options_.open_port || !own_home_.Known()) return;
    {
      const std::lock_guard lock(mutex_);
      router_done_ = false;
    }
    std::thread([self = shared_from_this()] {
      std::optional<OpenedPort> opened = self->options_.open_port(self->own_home_.port, self->own_home_.ip);
      std::unique_lock lock(self->mutex_);
      if (opened) self->router_outside_ = opened->outside;
      self->router_answered_ = true;
      if (opened) {
        self->changed_.wait(lock, [&] { return self->done_; });
        lock.unlock();
        if (opened->close) opened->close();
        lock.lock();
      }
      self->router_done_ = true;
      lock.unlock();
      self->changed_.notify_all();
    }).detach();
  }

  void ReadOutside() {
    std::array<uint8_t, 2048> buffer;
    for (int i = 0; i < 256; ++i) {
      const auto received = ReceiveNow(outside_, buffer);
      if (!received) return;
      if (received->status != Received::Status::kPacket) continue;
      const auto bytes = std::span<const uint8_t>(buffer).first(received->size);
      const std::lock_guard lock(mutex_);
      if (const auto own = ReadStunAnswer(bytes, stun_id_)) {
        if (own->Known()) stun_outside_ = *own;
      } else if (const auto packet = ReadPacket(bytes, code_.token)) {
        Handle(*packet, received->from);
      }
    }
  }

  void ReadInside() {
    std::array<uint8_t, 2048> buffer;
    for (int i = 0; i < 256; ++i) {
      const auto received = ReceiveNow(inside_, buffer);
      if (!received) return;
      if (received->status != Received::Status::kPacket || received->from != options_.game || !received->size ||
          received->size > kMaxBody) {
        continue;
      }
      const std::lock_guard lock(mutex_);
      if (status_.state == State::kConnected) {
        Send(peer_, Packet::Type::kGame, std::span<const uint8_t>(buffer).first(received->size));
      }
    }
  }

  void Connect(NetAddress from, uint64_t identity) {
    peer_ = from;
    status_.peer = identity;
    status_.ping_ms = -1;
    status_.reply_code.clear();
    peer_session_.clear();
    peer_colours_.clear();
    peer_parts_.Clear();
    session_changed_ = true;
    peer_has_session_ = false;
    heard_ = Clock::now();
    Say(State::kConnected, "Connected.");
  }

  void ForgetPeer() {
    peer_ = {};
    status_.peer = 0;
    status_.ping_ms = -1;
    peer_session_.clear();
  }

  // They said goodbye.
  void Left() {
    ForgetPeer();
    if (host_) {
      candidates_.clear();
      Say(State::kHosting, "Your friend left. The same code still works.");
    } else {
      Say(State::kFailed, "Your friend left.");
    }
  }

  // Nothing heard for a while. Both sides try the addresses that worked until they find each other again.
  void Lost(Clock::time_point now) {
    const NetAddress last = peer_;
    ForgetPeer();
    if (host_) {
      candidates_ = {last};
      Say(State::kHosting, "The connection was lost. Waiting for your friend to come back...");
    } else {
      AddCandidate(last);
      joining_since_ = now;
      Say(State::kJoining, "The connection was lost. Trying to get it back...");
    }
  }

  // With the lock held. The packet carries this session's token.
  void Handle(const Packet& packet, NetAddress from) {
    using Type = Packet::Type;
    const bool from_peer = peer_.Known() && from == peer_;
    if (from_peer) heard_ = Clock::now();
    switch (packet.type) {
      case Type::kHello: {
        const auto hello = ReadGreeting(packet.body);
        if (!host_ || !hello || hello->identity == options_.identity) return;
        if (hello->version != options_.version) {
          Send(from, Type::kRefused, std::array{uint8_t(Refusal::kVersion)});
          if (!peer_.Known()) status_.message = kOtherVersion;
          return;
        }
        // One friend at a time. Their Hellos may reach us by two ways (internet and home); the first one counts.
        if (peer_.Known() && !from_peer) {
          if (hello->identity != status_.peer) Send(from, Type::kRefused, std::array{uint8_t(Refusal::kFull)});
          return;
        }
        if (!peer_.Known()) Connect(from, hello->identity);
        peer_packs_ = hello->packs;
        peer_stages_ = hello->stages;
        peer_moves_ = hello->moves;  // also when it's the same friend again, with the game started anew
        Send(from, Type::kWelcome, WriteGreeting({options_.version, options_.identity, options_.moves, options_.packs, options_.stages}));
        return;
      }
      case Type::kWelcome: {
        const auto welcome = ReadGreeting(packet.body);
        if (host_ || peer_.Known() || !welcome || welcome->identity == options_.identity) return;
        Connect(from, welcome->identity);
        peer_packs_ = welcome->packs;
        peer_stages_ = welcome->stages;
        peer_moves_ = welcome->moves;
        return;
      }
      case Type::kRefused:
        if (host_ || peer_.Known()) return;
        Say(State::kFailed, packet.body[0] == uint8_t(Refusal::kVersion)
                                ? kOtherVersion
                                : "Someone else is already playing with this host.");
        return;
      case Type::kKnock:
        if (!host_ && !peer_.Known()) AddCandidate(from);
        return;
      default:
        break;
    }
    if (!from_peer) return;  // the rest only from the one we're connected to
    switch (packet.type) {
      case Type::kSession:
        peer_session_.assign(packet.body.begin(), packet.body.end());
        Send(peer_, Type::kSessionSeen, SessionSum(packet.body));
        break;
      case Type::kColours:
        if (auto whole = peer_parts_.Add(packet.body)) peer_colours_ = std::move(*whole);
        break;
      case Type::kSessionSeen:
        if (std::ranges::equal(packet.body, SessionSum(Bytes(session_)))) peer_has_session_ = true;
        break;
      case Type::kGame:
        SendPacket(inside_, packet.body, options_.game);
        break;
      case Type::kPing:
        Send(peer_, Type::kPong, packet.body);
        break;
      case Type::kPong: {
        const uint32_t sent = uint32_t(packet.body[0]) << 24 | uint32_t(packet.body[1]) << 16 |
                              uint32_t(packet.body[2]) << 8 | packet.body[3];
        const uint32_t took = Milliseconds() - sent;
        if (took < 10000) status_.ping_ms = status_.ping_ms < 0 ? int(took) : (status_.ping_ms * 3 + int(took)) / 4;
        break;
      }
      case Type::kBye:
        Left();
        break;
      default:
        break;
    }
  }

  uint32_t Milliseconds() const {
    return uint32_t(std::chrono::duration_cast<milliseconds>(Clock::now() - started_).count());
  }

  // With the lock held, many times a second.
  void Step(Clock::time_point now) {
    // Our own internet address: ask until answered, then now and then.
    if (ask_address_.Due(now)) {
      for (const NetAddress& server : stun_servers_) SendPacket(outside_, StunRequest(stun_id_), server);
      ask_address_ = Every(stun_outside_.Known() ? kKeepAddressEvery : kAskAddressEvery);
      ask_address_.Due(now);
    }
    const bool address_settled =
        (stun_outside_.Known() || now - started_ > options_.give_up_finding ||
         (servers_looked_up_ && stun_servers_.empty())) &&
        (!host_ || router_answered_ || router_done_ || now - started_ > options_.give_up_finding);

    if (status_.state == State::kStarting && (address_settled || !host_)) {
      if (host_) {
        Say(State::kHosting, "Waiting for your friend. Send them the code.");
      } else {
        Say(State::kJoining, "Looking for your friend...");
        joining_since_ = now;
      }
    }

    if (host_ && status_.state != State::kStarting) {
      // Behind a second router (some internet providers), the port opened on ours isn't reachable: then the address the
      // server saw is the better one.
      const bool opened = router_outside_.Known() &&
                          (!stun_outside_.Known() || router_outside_.ip == stun_outside_.ip);
      JoinCode code = code_;
      code.internet = opened ? router_outside_ : stun_outside_;
      code.home = own_home_;
      if (code != shown_ || status_.code.empty()) {
        shown_ = code;
        status_.code = WriteCode(code);
      }
      if (!code.internet.Known() && status_.state == State::kHosting) {
        status_.message = "Couldn't find your internet address, so this code only works in your own home.";
      }
    }

    if (status_.state == State::kConnected) {
      if (now - heard_ > options_.lost_after) {
        Lost(now);
        return;
      }
      if (ping_.Due(now)) {
        const uint32_t time = Milliseconds();
        Send(peer_, Packet::Type::kPing,
             std::array{uint8_t(time >> 24), uint8_t(time >> 16), uint8_t(time >> 8), uint8_t(time)});
      }
      if (session_changed_ || (peer_has_session_ && send_session_.Time() == kSessionAgain)) {
        send_session_ = Every(kSessionEvery);
      }
      if (send_session_.Due(now)) {
        session_changed_ = false;
        if (!peer_has_session_) {
          send_session_ = Every(kSessionAgain);
          send_session_.Due(now);
        }
        if (session_.size() <= kMaxBody) Send(peer_, Packet::Type::kSession, Bytes(session_));
      }
      if (!colour_parts_.empty() && send_colours_.Due(now))
        for (const auto& part : colour_parts_) Send(peer_, Packet::Type::kColours, part);
      return;
    }

    if (knock_.Due(now)) {
      for (const NetAddress& address : candidates_) {
        if (host_) {
          Send(address, Packet::Type::kKnock);
        } else {
          Send(address, Packet::Type::kHello, WriteGreeting({options_.version, options_.identity, options_.moves, options_.packs, options_.stages}));
        }
      }
    }
    if (status_.state == State::kJoining && address_settled && now - joining_since_ > options_.offer_reply_after &&
        status_.reply_code.empty()) {
      JoinCode reply{JoinCode::Kind::kReply, stun_outside_, own_home_, code_.token};
      status_.reply_code = WriteCode(reply);
      status_.message = "Can't reach your friend yet. Send them the reply code below, and keep this open.";
    }
  }

  static constexpr const char* kOtherVersion =
      "You and your friend have different versions. Both run Setup.bat, then try again.";

  LinkOptions options_;
  const JoinCode code_;  // hosting: only the token is used
  const bool host_;
  NativeSocket outside_ = 0, inside_ = 0;
  NetAddress own_home_;
  StunId stun_id_{};
  Clock::time_point started_{};

  mutable std::mutex mutex_;  // guards all below
  std::condition_variable changed_;
  LinkStatus status_;
  bool stop_ = false, done_ = false;
  bool router_answered_ = false, router_done_ = true, servers_looked_up_ = false;
  std::vector<NetAddress> stun_servers_, candidates_;
  NetAddress stun_outside_, router_outside_, peer_;
  JoinCode shown_;
  std::string session_, peer_session_, colours_, peer_colours_;
  std::vector<std::vector<uint8_t>> colour_parts_;
  ColourParts peer_parts_;
  std::optional<std::string> peer_moves_;
  uint8_t peer_packs_ = 0;
  uint64_t peer_stages_ = 0;
  bool session_changed_ = false, peer_has_session_ = false;
  Clock::time_point heard_{}, joining_since_{};
  Every ask_address_{kAskAddressEvery}, knock_{kKnockEvery}, ping_{kPingEvery}, send_session_{kSessionEvery},
      send_colours_{kColoursEvery};
};

Link::Link() = default;
Link::~Link() { Stop(); }

void Link::Host(LinkOptions options) {
  Stop();
  std::array<uint8_t, 5> random;
  FillRandom(random);
  JoinCode code;
  for (const uint8_t byte : random) code.token = code.token << 8 | byte;
  run_ = std::make_shared<Run>(std::move(options), code, true);
  run_->SetSession(session_);
  run_->SetColours(colours_);
  run_->Start();
}

std::optional<std::string> Link::Join(std::string_view text, LinkOptions options) {
  CodeProblem problem;
  const auto code = ReadCode(text, &problem);
  if (!code) {
    return problem == CodeProblem::kOtherVersion
               ? "This code is from another version of the game. Both run Setup.bat, then try again."
               : "That code isn't right. Copy the whole code again.";
  }
  if (code->kind != JoinCode::Kind::kHost) return "That's a reply code. The host enters it, on the Host page.";
  Stop();
  run_ = std::make_shared<Run>(std::move(options), *code, false);
  run_->AddCandidates(*code);
  run_->SetSession(session_);
  run_->SetColours(colours_);
  run_->Start();
  return std::nullopt;
}

std::optional<std::string> Link::EnterReply(std::string_view text) {
  const auto code = ReadCode(text);
  if (!code) return "That code isn't right. Copy the whole code again.";
  if (!run_ || !run_->host()) return "Press Host first.";
  if (code->kind != JoinCode::Kind::kReply) return "That's a host code, not a reply code.";
  if (code->token != run_->token()) return "That reply is for an older code. Send your friend the code shown now.";
  run_->AddCandidates(*code);
  return std::nullopt;
}

void Link::Stop(std::chrono::milliseconds wait) {
  if (!run_) return;
  run_->Stop();
  if (wait.count() > 0) run_->WaitDone(wait);
  run_.reset();
}

LinkStatus Link::Status() const { return run_ ? run_->Status() : LinkStatus{}; }

void Link::SetSession(std::string packed) {
  session_ = std::move(packed);
  if (run_) run_->SetSession(session_);
}

bool Link::PeerHasSession() const { return run_ && run_->PeerHasSession(); }

std::string Link::PeerSession() const { return run_ ? run_->PeerSession() : std::string(); }

void Link::SetColours(std::string packed) {
  colours_ = std::move(packed);
  if (run_) run_->SetColours(colours_);
}

std::optional<std::pair<std::string, std::string>> Link::Moves() const { return run_ ? run_->Moves() : std::nullopt; }
std::optional<std::pair<uint8_t, uint8_t>> Link::Packs() const { return run_ ? run_->Packs() : std::nullopt; }
std::optional<std::pair<uint64_t, uint64_t>> Link::Stages() const { return run_ ? run_->Stages() : std::nullopt; }

std::string Link::PeerColours() const { return run_ ? run_->PeerColours() : std::string(); }

}  // namespace sf3tsoereborn::online
