// Two links on this PC, each with a pretend game, a pretend address server and a pretend router. No internet.
#include <array>
#include <atomic>
#include <string>
#include <thread>

#include "check.h"
#include "online/link.h"
#include "online/link_wire.h"
#include "online/live_player.h"
#include "online/live_socket.h"

using namespace sf3tsoereborn::online;
using namespace std::chrono_literals;
using State = LinkStatus::State;

namespace {

constexpr uint16_t kPort = 21100;
constexpr uint32_t kThisPc = 0x7F000001;

bool Until(const std::function<bool()>& right, std::chrono::milliseconds longest = 4000ms) {
  const auto end = std::chrono::steady_clock::now() + longest;
  while (!right()) {
    if (std::chrono::steady_clock::now() > end) return false;
    std::this_thread::sleep_for(2ms);
  }
  return true;
}

// Answers "what is my address?".
class AddressServer {
 public:
  AddressServer() : socket_(*OpenSocket({kThisPc, 0})), thread_([this] { Run(); }) {}
  ~AddressServer() {
    stop_ = true;
    thread_.join();
    ShutSocket(socket_);
  }
  uint16_t port() const { return SocketPort(socket_); }

 private:
  void Run() {
    while (!stop_) {
      WaitForPacket(std::array{socket_}, 20ms);
      std::array<uint8_t, 64> request;
      const auto received = ReceiveNow(socket_, request);
      if (!received || received->size != 20) continue;
      std::vector<uint8_t> answer = {1, 1, 0, 12};
      answer.insert(answer.end(), request.begin() + 4, request.begin() + 20);
      const uint32_t ip = received->from.ip ^ 0x2112A442, port = received->from.port ^ 0x2112;
      for (const uint32_t byte : {0u, 0x20u, 0u, 8u, 0u, 1u, port >> 8, port, ip >> 24, ip >> 16, ip >> 8, ip}) {
        answer.push_back(uint8_t(byte));
      }
      SendPacket(socket_, answer, received->from);
    }
  }
  NativeSocket socket_;
  std::atomic<bool> stop_ = false;
  std::thread thread_;
};

// The internet between the joining side and the host, which a test can cut.
class Wire {
 public:
  explicit Wire(NetAddress host)
      : host_(host), near_(*OpenSocket({kThisPc, 0})), far_(*OpenSocket({kThisPc, 0})), thread_([this] { Run(); }) {}
  ~Wire() {
    stop_ = true;
    thread_.join();
    ShutSocket(near_);
    ShutSocket(far_);
  }
  NetAddress Address() const { return {kThisPc, SocketPort(near_)}; }
  std::atomic<bool> cut = false;

 private:
  void Run() {
    NetAddress joiner;
    std::array<uint8_t, 2048> buffer;
    while (!stop_) {
      WaitForPacket(std::array{near_, far_}, 20ms);
      while (const auto received = ReceiveNow(near_, buffer)) {
        joiner = received->from;
        if (!cut) SendPacket(far_, std::span<const uint8_t>(buffer).first(received->size), host_);
      }
      while (const auto received = ReceiveNow(far_, buffer)) {
        if (!cut && joiner.Known()) SendPacket(near_, std::span<const uint8_t>(buffer).first(received->size), joiner);
      }
    }
  }
  NetAddress host_;
  NativeSocket near_, far_;
  std::atomic<bool> stop_ = false;
  std::thread thread_;
};

struct Side {
  int place;
  NativeSocket game;
  Link link;
  explicit Side(int n) : place(n), game(*OpenSocket({PlaceIp(n), kPort})) {}
  ~Side() {
    link.Stop(2s);
    ShutSocket(game);
  }
  LinkOptions Options(uint16_t server) const {
    LinkOptions options;
    options.identity = CopyIdentity(place);
    options.game = {PlaceIp(place), kPort};
    options.stand_in = {PlaceIp(LinkPlace(place)), kPort};
    options.port = 0;
    options.moves = "moves of " + std::to_string(place);
    options.packs = uint8_t(2 * place);
    options.stages = 0x100000001ull << place;
    options.home_ip = kThisPc;
    options.address_servers = {{"127.0.0.1", server}};
    options.lost_after = 1000ms;
    options.offer_reply_after = 600ms;
    options.give_up_finding = 1000ms;
    return options;
  }
  bool Is(State state) const { return link.Status().state == state; }
  void Send(const std::string& text) {
    SendPacket(game, {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, {PlaceIp(LinkPlace(place)), kPort});
  }
  std::string Receive() {
    std::array<uint8_t, 1500> buffer;
    std::string text;
    Until([&] {
      const auto received = ReceiveNow(game, buffer);
      if (!received) return false;
      CHECK(received->from == NetAddress{PlaceIp(LinkPlace(place)), kPort});  // it looks like the stand-in sent it
      text.assign(buffer.begin(), buffer.begin() + ptrdiff_t(received->size));
      return true;
    }, 1000ms);
    return text;
  }
};

std::string HostCode(Side& host, LinkOptions options) {
  host.link.Host(std::move(options));
  CHECK(Until([&] { return host.Is(State::kHosting) && !host.link.Status().code.empty(); }));
  return host.link.Status().code;
}

void PlayAndComeBack() {
  AddressServer server;
  Side one(1), two(2);
  one.link.SetSession("session of one");
  const std::string code = HostCode(one, one.Options(server.port()));
  const auto read = ReadCode(code);
  CHECK(read && read->internet.ip == kThisPc && read->internet.port == read->home.port);
  CHECK(!two.link.Join(code, two.Options(server.port())));
  CHECK(Until([&] { return one.Is(State::kConnected) && two.Is(State::kConnected); }));
  CHECK(one.link.Status().peer == CopyIdentity(2) && two.link.Status().peer == CopyIdentity(1));
  CHECK(Until([&] { return two.link.PeerSession() == "session of one"; }));
  CHECK(one.link.PeerSession().empty());
  // Both have the fighters' versions of both from the first moment on
  const std::string first = "moves of 1", second = "moves of 2";
  CHECK(one.link.Moves() == std::pair(first, second) && two.link.Moves() == std::pair(second, first));
  CHECK(one.link.Stages() == std::pair(uint64_t{0x200000002}, uint64_t{0x400000004}) && two.link.Stages() == std::pair(uint64_t{0x400000004}, uint64_t{0x200000002}));
  // The effect colours, both ways, before and after connecting; later ones too
  one.link.SetColours("red");
  two.link.SetColours("blue");
  CHECK(Until([&] { return two.link.PeerColours() == "red" && one.link.PeerColours() == "blue"; }));
  one.link.SetColours("green");
  CHECK(Until([&] { return two.link.PeerColours() == "green"; }));
  const std::string many(3000, 'c');  // more than one packet
  one.link.SetColours(many);
  CHECK(Until([&] { return two.link.PeerColours() == many; }));
  one.link.SetSession("full");
  CHECK(Until([&] { return two.link.PeerSession() == "full"; }, 200ms));  // changes go at once

  two.Send("hello");
  CHECK(one.Receive() == "hello");
  one.Send(std::string(1264, 'x'));  // the game's biggest packet
  CHECK(two.Receive() == std::string(1264, 'x'));
  const auto start = std::chrono::steady_clock::now();
  for (int i = 0; i < 200; ++i) {
    one.Send("ping" + std::to_string(i));
    CHECK(two.Receive() == "ping" + std::to_string(i));
    two.Send("pong");
    CHECK(one.Receive() == "pong");
  }
  const auto each = (std::chrono::steady_clock::now() - start) / 200;
  std::printf("there and back through both links: %.2f ms\n", std::chrono::duration<double, std::milli>(each).count());
  CHECK(each < 10ms);
  CHECK(Until([&] { return one.link.Status().ping_ms >= 0 && two.link.Status().ping_ms < 50; }));

  // A third player with the same code.
  Side three(3);
  CHECK(!three.link.Join(code, three.Options(server.port())));
  CHECK(Until([&] { return three.Is(State::kFailed); }));
  CHECK(one.Is(State::kConnected) && two.Is(State::kConnected));

  // Leaving is noticed at once, and the same code works again.
  two.link.Stop();
  CHECK(Until([&] { return one.Is(State::kHosting); }, 500ms));
  CHECK(one.link.Status().code == code);
  CHECK(!two.link.Join(code, two.Options(server.port())));
  CHECK(Until([&] { return one.Is(State::kConnected) && two.Is(State::kConnected); }));
  one.link.Stop();
  CHECK(Until([&] { return two.Is(State::kFailed); }, 500ms));
  CHECK(one.Is(State::kOff));
}

void ComesBackAfterALoss() {
  AddressServer server;
  Side one(1), two(2);
  one.link.SetSession("session of one");
  auto code = *ReadCode(HostCode(one, one.Options(server.port())));
  Wire wire(code.home);
  code.internet = code.home = wire.Address();
  CHECK(!two.link.Join(WriteCode(code), two.Options(server.port())));
  const auto both = [&] { return one.Is(State::kConnected) && two.Is(State::kConnected); };
  CHECK(Until(both));

  wire.cut = true;
  CHECK(Until([&] { return one.Is(State::kHosting) && two.Is(State::kJoining); }));
  CHECK(two.link.Status().message.find("lost") != std::string::npos);
  CHECK(two.link.Status().peer == 0 && two.link.PeerSession().empty());
  CHECK(!one.link.PeerHasSession());
  std::this_thread::sleep_for(300ms);
  CHECK(two.Is(State::kJoining));

  wire.cut = false;  // nobody enters anything
  CHECK(Until(both));
  CHECK(Until([&] { return two.link.PeerSession() == "session of one"; }));
  // A change made while nothing gets through: only "arrived" once it has.
  CHECK(Until([&] { return one.link.PeerHasSession(); }));
  wire.cut = true;
  one.link.SetSession("new rules");
  CHECK(!one.link.PeerHasSession());
  std::this_thread::sleep_for(300ms);
  CHECK(!one.link.PeerHasSession() && two.link.PeerSession() == "session of one");
  wire.cut = false;
  CHECK(Until([&] { return one.link.PeerHasSession(); }, 400ms));
  CHECK(two.link.PeerSession() == "new rules");
  one.link.SetSession("new rules");  // the same again is no change
  CHECK(one.link.PeerHasSession());
  two.Send("hello again");
  CHECK(one.Receive() == "hello again");

  // Only one side noticed the loss: the other still thinks they're connected.
  LinkOptions patient = one.Options(server.port());
  patient.lost_after = 60s;
  auto second = *ReadCode(HostCode(one, patient));
  Wire other(second.home);
  second.internet = second.home = other.Address();
  CHECK(!two.link.Join(WriteCode(second), two.Options(server.port())));
  CHECK(Until(both));
  other.cut = true;
  CHECK(Until([&] { return two.Is(State::kJoining); }));
  CHECK(one.Is(State::kConnected));
  other.cut = false;
  CHECK(Until(both));

  // A friend who leaves is gone; that isn't a loss.
  one.link.Stop();
  CHECK(Until([&] { return two.Is(State::kFailed); }, 500ms));
}

void StrangersAndSilence() {
  AddressServer server;
  Side one(1);
  const auto code = ReadCode(HostCode(one, one.Options(server.port())));
  const NativeSocket stranger = *OpenSocket({kThisPc, 0});
  const auto nothing_back = [&] {
    std::this_thread::sleep_for(60ms);
    std::array<uint8_t, 100> buffer;
    return !ReceiveNow(stranger, buffer);
  };
  // Without the token: no answer of any kind.
  const auto hello = WriteGreeting({kOnlineVersion, 99});
  SendPacket(stranger, WritePacket(code->token ^ 1, Packet::Type::kHello, hello), code->home);
  SendPacket(stranger, StunRequest({}), code->home);
  SendPacket(stranger, std::vector<uint8_t>(1500, 'S'), code->home);
  CHECK(nothing_back());
  // With it, but another version: refused, and the host is told why.
  SendPacket(stranger, WritePacket(code->token, Packet::Type::kHello, WriteGreeting({kOnlineVersion + 1, 99})), code->home);
  std::array<uint8_t, 100> buffer;
  std::optional<Received> answer;
  CHECK(Until([&] { return (answer = ReceiveNow(stranger, buffer)).has_value(); }));
  const auto refused = ReadPacket(std::span(buffer).first(answer->size), code->token);
  CHECK(refused && refused->type == Packet::Type::kRefused && one.Is(State::kHosting));
  CHECK(one.link.Status().message.find("different versions") != std::string::npos);
  // Joined, then silent: given up after a while, and ready for the next one.
  SendPacket(stranger, WritePacket(code->token, Packet::Type::kHello, hello), code->home);
  CHECK(Until([&] { return one.Is(State::kConnected); }));
  // Game packets from another address than the player's don't reach the game.
  const NativeSocket other = *OpenSocket({kThisPc, 0});
  SendPacket(other, WritePacket(code->token, Packet::Type::kGame, std::array{uint8_t('!')}), code->home);
  std::this_thread::sleep_for(50ms);
  CHECK(!ReceiveNow(one.game, buffer));
  CHECK(Until([&] { return one.Is(State::kHosting); }, 2500ms));
  ShutSocket(stranger);
  ShutSocket(other);
}

// Whoever has the older game, both read the same plain line, and nobody is connected.
void OtherVersion() {
  for (const uint32_t theirs : {kOnlineVersion - 1, kOnlineVersion + 1}) {
    AddressServer server;
    Side one(1), two(2);
    LinkOptions options = two.Options(server.port());
    options.version = theirs;
    CHECK(!two.link.Join(HostCode(one, one.Options(server.port())), options));
    CHECK(Until([&] { return two.Is(State::kFailed); }));
    CHECK(two.link.Status().message == kOtherVersion && one.link.Status().message == kOtherVersion && one.Is(State::kHosting));
  }
}

void ReplyCode() {
  AddressServer server;
  Side one(1), two(2);
  // The code points where nobody answers, as when the host's router lets nothing in.
  auto broken = *ReadCode(HostCode(one, one.Options(server.port())));
  const NativeSocket nobody = *OpenSocket({kThisPc, 0});
  broken.internet = broken.home = {kThisPc, SocketPort(nobody)};
  CHECK(!two.link.Join(WriteCode(broken), two.Options(server.port())));
  CHECK(Until([&] { return !two.link.Status().reply_code.empty(); }));
  CHECK(two.Is(State::kJoining));
  const std::string reply = two.link.Status().reply_code;
  CHECK(one.link.EnterReply("nonsense") && one.link.EnterReply(one.link.Status().code));
  CHECK(two.link.EnterReply(reply));                           // the wrong side
  CHECK(one.link.Join(reply, one.Options(server.port())));     // the wrong box; and hosting goes on
  CHECK(one.Is(State::kHosting));
  CHECK(!one.link.EnterReply(reply));
  CHECK(Until([&] { return one.Is(State::kConnected) && two.Is(State::kConnected); }));
  CHECK(two.link.Status().reply_code.empty());
  ShutSocket(nobody);
}

void Router() {
  AddressServer server;
  Side one(1);
  std::atomic<int> opened = 0, closed = 0;
  LinkOptions options = one.Options(server.port());
  options.open_port = [&](uint16_t port, uint32_t home) -> std::optional<OpenedPort> {
    CHECK(port != 0 && home == kThisPc);
    std::this_thread::sleep_for(100ms);
    ++opened;
    return OpenedPort{{kThisPc, 5555}, [&] { ++closed; }};
  };
  CHECK(ReadCode(HostCode(one, options))->internet == (NetAddress{kThisPc, 5555}));
  CHECK(opened == 1 && closed == 0);
  one.link.Stop(2s);
  CHECK(closed == 1);
  // Stopped while the router is still thinking: closed all the same.
  one.link.Host(options);
  std::this_thread::sleep_for(20ms);
  one.link.Stop(2s);
  CHECK(opened == 2 && closed == 2);
  // Behind a second router the opened port is no use.
  options.open_port = [](uint16_t, uint32_t) { return OpenedPort{{0x0A000001, 5555}, {}}; };
  CHECK(ReadCode(HostCode(one, options))->internet.ip == kThisPc);
  // No internet at all: still a code for the same home, and it says so.
  options.open_port = {};
  options.address_servers.clear();
  const auto home = ReadCode(HostCode(one, options));
  CHECK(!home->internet.Known() && home->home.Known());
  CHECK(one.link.Status().message.find("own home") != std::string::npos);
}

}  // namespace

int main() {
  PlayAndComeBack();
  ComesBackAfterALoss();
  StrangersAndSilence();
  OtherVersion();
  ReplyCode();
  Router();
  std::this_thread::sleep_for(100ms);
  if (!g_failed) std::printf("ok\n");
  return g_failed ? 1 : 0;
}
