// Stands between the game and the toolkit's Xbox Live functions. With online_enabled on, some calls get our own answers
// (live_answers.h) and the game is told that Xbox Live is connected (live_signal.h); every other call goes to the
// toolkit's own version. With online_log_calls on, each call is written to logs/live_calls.log.
//
// How it works: the game's code calls these functions by name (__imp__...). A definition in the game's program wins over
// the one in the toolkit's library, as src/xbox_live.cpp already relies on. The library's own version is still there and
// is found by name at run time.

#include "live_intercept.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <span>
#include <string>
#include <system_error>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xnotifylistener.h>

#include "live_answers.h"
#include "live_log.h"
#include "live_player.h"
#include "live_signal.h"
#include "play_online.h"
#include "colours/colour_screen.h"
#include "moves/move_screen.h"
#include "lobby/lobby_rules.h"
#include "menu/button_icons.h"
#include "menu/menu_pad.h"
#include "menu/menu_pages.h"
#include "menu/music_screen.h"
#include "menu/pad_players.h"
#include "settings.h"

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#else
#include <dlfcn.h>
#endif

REXCVAR_DEFINE_BOOL(online_log_calls, false, "Online",
                    "Write every Xbox Live call the game makes to logs/live_calls.log");

REXCVAR_DEFINE_BOOL(online_enabled, true, "Online",
                    "Tell the game that Xbox Live is connected, so its online menus open");

REXCVAR_DEFINE_INT32(online_player, 0, "Online",
                     "For testing with several copies on one PC: this copy's player number, 1 to 4 (0 = off)");

REXCVAR_DEFINE_INT32(online_test_delay_ms, 0, "Online",
                     "For testing: hold every packet we send back this long, to act like a slow connection");

REXCVAR_DECLARE(std::string, user_name);  // xbox_live.cpp

namespace sf3tsoereborn::online {

namespace {

constexpr size_t kMaxLogLines = 20000;

// The toolkit's own version of a function this program also defines.
PPCFunc* OriginalImport(const char* name) {
  PPCFunc* found = nullptr;
#ifdef _WIN32
  std::array<HMODULE, 512> modules{};
  DWORD bytes = 0;
  if (K32EnumProcessModules(GetCurrentProcess(), modules.data(), sizeof(modules), &bytes)) {
    const HMODULE self = GetModuleHandleW(nullptr);
    const size_t count = std::min<size_t>(bytes / sizeof(HMODULE), modules.size());
    for (size_t i = 0; i < count && !found; ++i) {
      if (modules[i] != self) {
        found = reinterpret_cast<PPCFunc*>(GetProcAddress(modules[i], name));
      }
    }
  }
#else
  found = reinterpret_cast<PPCFunc*>(dlsym(RTLD_NEXT, name));
#endif
  if (found) {
    REXLOG_DEBUG("[online] found the toolkit's {}", name);
  } else {
    REXLOG_ERROR("[online] the toolkit's {} was not found; calls to it will fail", name);
  }
  return found;
}

class CallLog {
 public:
  void Write(std::string_view key, std::string line) {
    const std::lock_guard lock(mutex_);
    if (!opened_) Open();
    if (file_) Put(folder_.Add(key, std::move(line)));
  }
  ~CallLog() {
    const std::lock_guard lock(mutex_);
    if (file_) Put(folder_.Flush());
  }

 private:
  void Open() {
    opened_ = true;
    const std::filesystem::path path = rex::filesystem::GetExecutableFolder() / "logs" /
        (ThisPlayer() > 1 ? "live_calls_" + std::to_string(ThisPlayer()) + ".log" : "live_calls.log");
    std::error_code ignored;
    std::filesystem::create_directories(path.parent_path(), ignored);
    file_.open(path, std::ios::trunc);
    if (file_) {
      REXLOG_INFO("[online] writing Xbox Live calls to {}", path.string());
    } else {
      REXLOG_WARN("[online] cannot write {}; Xbox Live calls are not logged", path.string());
    }
  }
  void Put(const std::vector<std::string>& lines) {
    if (lines.empty()) return;
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start_).count();
    char time[32];
    std::snprintf(time, sizeof(time), "%9.3f ", seconds);
    for (const std::string& line : lines) file_ << time << line << '\n';
    file_.flush();
  }

  std::mutex mutex_;
  CallFolder folder_{kMaxLogLines};
  std::ofstream file_;
  bool opened_ = false;
  std::chrono::steady_clock::time_point start_ = std::chrono::steady_clock::now();
};

CallLog& Log() {
  static CallLog log;
  return log;
}

uint32_t Read32(const uint8_t* base, uint32_t address) {
  if (!address) return 0;
  const uint8_t* p = base + address;
  return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
}

// What a call's log line shows besides its arguments and result. Runs before the call unless it says otherwise.
enum class Extra {
  kNone,
  kMessageSync,   // XMsgInProcessCall(app, message, buffer, length)
  kMessageAsync,  // XMsgStartIORequest(app, message, overlapped, buffer, length)
  kAddress5,      // a socket address in argument 3 (r5)
  kAddress8,      // argument 6 (r8)
  kAddress9,      // argument 7 (r9)
  kNotify,        // after the call: XNotifyGetNext's notification
  kQuiet,         // not logged as a call: made for every packet, and the answer logs what matters
};

std::string Address(const uint8_t* base, uint32_t address) {
  if (!address) return "";
  const uint8_t* p = base + address;
  char text[40];
  std::snprintf(text, sizeof(text), " %u.%u.%u.%u:%u", p[4], p[5], p[6], p[7], unsigned(p[2]) << 8 | p[3]);
  return text;
}

std::string Message(const uint8_t* base, uint32_t app, uint32_t message, uint32_t buffer, uint32_t length) {
  if (!buffer || length > 0x1000) length = 0;  // some messages pass a value here, not a buffer
  return DescribeMessage(app, message, std::span(base + buffer, length));
}

void Unknown(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = 120; }  // ERROR_CALL_NOT_IMPLEMENTED

// `answer` is ours, or null for a call that is only watched.
void Call(PPCFunc* original, Answer* answer, const char* name, size_t arg_count, Extra extra, PPCContext& ctx,
          uint8_t* base) {
  if (!original) original = &Unknown;
  const auto run = [&] {
    if (answer && Enabled()) {
      answer(original, ctx, base);
    } else {
      original(ctx, base);
    }
  };
  if (!LoggingCalls() || extra == Extra::kQuiet) return run();
  const uint32_t args[8] = {ctx.r3.u32, ctx.r4.u32, ctx.r5.u32, ctx.r6.u32,
                            ctx.r7.u32, ctx.r8.u32, ctx.r9.u32, ctx.r10.u32};
  std::string more;
  switch (extra) {
    case Extra::kMessageSync: more = Message(base, args[0], args[1], args[2], args[3]); break;
    case Extra::kMessageAsync: more = Message(base, args[0], args[1], args[3], args[4]); break;
    case Extra::kAddress5: more = Address(base, args[2]); break;
    case Extra::kAddress8: more = Address(base, args[5]); break;
    case Extra::kAddress9: more = Address(base, args[6]); break;
    default: break;
  }
  run();
  const uint32_t result = ctx.r3.u32;
  if (extra == Extra::kNotify && result) {
    char text[48];
    std::snprintf(text, sizeof(text), " id %08x value %08x", unsigned(Read32(base, args[2])),
                  unsigned(Read32(base, args[3])));
    more = text;
  }
  const std::span<const uint32_t> shown(args, arg_count);
  const std::string key = FormatCall(name, shown, 0);
  Log().Write(key.substr(0, key.rfind(" ->")), FormatCall(name, shown, result) + more);
}

ConnectionSignal& Signal() {
  static ConnectionSignal signal;
  return signal;
}

// Puts the "connected" notification in the listener's queue when it is time; the call that follows finds it.
void SignalIfDue(uint32_t handle) {
  if (!Enabled()) return;
  if (Signal().Listens(handle) && InviteAccepted()) {
    if (auto listener = REX_KERNEL_OBJECTS()->LookupObject<rex::system::XNotifyListener>(handle)) {
      listener->EnqueueNotification(kNotifyInviteAccepted, 0);
      REXLOG_INFO("[online] told the game that an invite was accepted");
    }
  }
  if (!Signal().OnLook(handle)) return;
  if (auto listener = REX_KERNEL_OBJECTS()->LookupObject<rex::system::XNotifyListener>(handle)) {
    listener->EnqueueNotification(kNotifyLiveConnection, kLiveConnected);
    REXLOG_INFO("[online] told the game that Xbox Live is connected");
  }
}

// What player 1 used last, so that our menus show that one's buttons. Only a new press counts: a trigger that hangs is no use of it.
void SeeWhatIsUsed(const menu::PadState& pad, const menu::PadState& keys) {
  static std::atomic<uint32_t> pad_held = 0, keys_held = 0;
  const auto held = [](const menu::PadState& now, int trigger, int stick) {
    uint32_t all = now.buttons;
    int bit = 16;
    for (const int value : {int(now.left_trigger), int(now.right_trigger)}) all |= uint32_t(value > trigger) << bit++;
    for (const int value : {now.left_x, now.left_y, now.right_x, now.right_y}) all |= uint32_t(value > stick || value < -stick) << bit++;
    return all;
  };
  const uint32_t on_pad = held(pad, 100, 16000), on_keys = held(keys, 0, 0);
  const bool new_pad = on_pad & ~pad_held.exchange(on_pad), new_key = on_keys & ~keys_held.exchange(on_keys);
  if (new_key && !menu::KeysShown()) {
    ReadKeyNames();
    menu::ShowKeys(true);
  } else if (new_pad && !new_key && menu::KeysShown()) {
    menu::ShowKeys(false);
  }
}

}  // namespace

bool Enabled() { return REXCVAR_GET(online_enabled); }

bool SeveralCopies() { return Enabled() && REXCVAR_GET(online_player) > 0; }

int ThisPlayer() { return std::clamp(int(REXCVAR_GET(online_player)), 1, kMaxCopies); }

std::string ThisPlayerName() {
  return SeveralCopies() ? "Player " + std::to_string(ThisPlayer()) : REXCVAR_GET(user_name);
}

bool LoggingCalls() { return REXCVAR_GET(online_log_calls); }

void LogNote(std::string_view key, std::string line) {
  if (LoggingCalls()) Log().Write(key, std::move(line));
}

void LogCall(std::string_view name, std::initializer_list<uint32_t> args, uint32_t result) {
  if (!LoggingCalls()) return;
  const std::span<const uint32_t> shown(args.begin(), args.size());
  const std::string key = FormatCall(name, shown, 0);
  Log().Write(key.substr(0, key.rfind(" ->")), FormatCall(name, shown, result));
}

}  // namespace sf3tsoereborn::online

// Defines __imp__<name> with our own answer, a function of live_answers.h.
#define SF3_ANSWER(name, arg_count, extra, answer)                                                      \
  REX_HOOK_RAW(__imp__##name) {                                                                         \
    static PPCFunc* const original = sf3tsoereborn::online::OriginalImport("__imp__" #name);            \
    sf3tsoereborn::online::Call(original, answer, #name, arg_count, sf3tsoereborn::online::Extra::extra, \
                                ctx, base);                                                             \
  }
// Defines __imp__<name>, passing the call on to the toolkit's own version.
#define SF3_WATCH(name, arg_count, extra) SF3_ANSWER(name, arg_count, extra, nullptr)

// Application messages: every XSession and leaderboard call arrives here.
SF3_ANSWER(XMsgInProcessCall, 4, kMessageSync, sf3tsoereborn::online::DirectMessage)
SF3_ANSWER(XMsgStartIORequest, 5, kMessageAsync, sf3tsoereborn::online::StartMessage)
SF3_WATCH(XMsgCancelIORequest, 2, kNone)
REX_HOOK_RAW(__imp__XNotifyGetNext) {
  static PPCFunc* const original = sf3tsoereborn::online::OriginalImport("__imp__XNotifyGetNext");
  sf3tsoereborn::online::SignalIfDue(ctx.r3.u32);
  sf3tsoereborn::online::TickSessions();  // the game makes this call every frame
  sf3tsoereborn::lobby::OnFrame(ctx, base);
  sf3tsoereborn::menu::OnMusicFrame(ctx, base);
  sf3tsoereborn::online::Call(original, nullptr, "XNotifyGetNext", 4, sf3tsoereborn::online::Extra::kNotify, ctx,
                              base);
}
REX_HOOK_RAW(__imp__XamNotifyCreateListener) {
  static PPCFunc* const original = sf3tsoereborn::online::OriginalImport("__imp__XamNotifyCreateListener");
  const uint64_t mask = ctx.r3.u64;
  sf3tsoereborn::online::Call(original, nullptr, "XamNotifyCreateListener", 2, sf3tsoereborn::online::Extra::kNone,
                              ctx, base);
  sf3tsoereborn::online::Signal().OnCreate(ctx.r3.u32, mask);
}

// Players and sessions
SF3_ANSWER(XamUserGetXUID, 3, kNone, sf3tsoereborn::online::GetXuid)
SF3_ANSWER(XamUserGetName, 3, kNone, sf3tsoereborn::online::GetName)
SF3_WATCH(XamSessionCreateHandle, 1, kNone)
SF3_WATCH(XamSessionRefObjByHandle, 2, kNone)

// Addresses, keys and connection quality
SF3_WATCH(NetDll_XNetStartup, 2, kNone)
SF3_ANSWER(NetDll_XNetGetTitleXnAddr, 2, kNone, sf3tsoereborn::online::GetTitleAddress)
SF3_ANSWER(NetDll_XNetXnAddrToInAddr, 4, kNone, sf3tsoereborn::online::AddressToIp)
SF3_ANSWER(NetDll_XNetInAddrToXnAddr, 4, kNone, sf3tsoereborn::online::IpToAddress)
SF3_ANSWER(NetDll_XNetXnAddrToMachineId, 3, kNone, sf3tsoereborn::online::AddressToMachine)
SF3_ANSWER(NetDll_XNetUnregisterInAddr, 2, kNone, sf3tsoereborn::online::Succeed)
SF3_WATCH(NetDll_XNetServerToInAddr, 4, kNone)
SF3_ANSWER(NetDll_XNetRegisterKey, 3, kNone, sf3tsoereborn::online::Succeed)
SF3_ANSWER(NetDll_XNetUnregisterKey, 2, kNone, sf3tsoereborn::online::Succeed)
SF3_WATCH(NetDll_XNetCreateKey, 3, kNone)
SF3_ANSWER(NetDll_XNetConnect, 2, kNone, sf3tsoereborn::online::Succeed)
SF3_ANSWER(NetDll_XNetGetConnectStatus, 2, kQuiet, sf3tsoereborn::online::ConnectStatus)
SF3_ANSWER(NetDll_XNetQosListen, 6, kNone, sf3tsoereborn::online::QosListen)
SF3_ANSWER(NetDll_XNetQosLookup, 8, kNone, sf3tsoereborn::online::QosLookup)
SF3_WATCH(NetDll_XNetQosRelease, 2, kNone)
SF3_WATCH(NetDll_XNetGetEthernetLinkStatus, 1, kNone)
SF3_WATCH(NetDll_XNetDnsLookup, 4, kNone)

// Sockets
SF3_WATCH(NetDll_socket, 4, kNone)
SF3_ANSWER(NetDll_bind, 4, kAddress5, sf3tsoereborn::online::Bind)
SF3_WATCH(NetDll_getsockname, 4, kNone)
SF3_WATCH(NetDll_sendto, 7, kAddress8)
SF3_WATCH(NetDll_recvfrom, 7, kNone)
SF3_ANSWER(NetDll_WSASendTo, 8, kQuiet, sf3tsoereborn::online::SendTo)
SF3_ANSWER(NetDll_WSARecvFrom, 8, kQuiet, sf3tsoereborn::online::ReceiveFrom)
SF3_ANSWER(NetDll_WSAGetOverlappedResult, 6, kQuiet, sf3tsoereborn::online::OverlappedResult)
SF3_WATCH(NetDll_connect, 4, kAddress5)
SF3_WATCH(NetDll_listen, 3, kNone)
SF3_WATCH(NetDll_WSAEventSelect, 4, kNone)
SF3_ANSWER(NetDll_closesocket, 2, kNone, sf3tsoereborn::online::CloseSocket)

// The controller. While the host's switch menu in the lobby or the colour menu is open, the game sees one that nobody touches.
// The colour menu is there offline too.
// Every player's controller goes through what they set up in Esc, Controls, on its way; the keyboard is as its own keys say.
REX_HOOK_RAW(__imp__XamInputGetState) {  // (user, flags, state*)
  using namespace sf3tsoereborn;
  static PPCFunc* const original = online::OriginalImport("__imp__XamInputGetState");
  const uint32_t user = ctx.r3.u32, state = ctx.r5.u32;
  if (!original) return online::Unknown(ctx, base);
  const int player = (user & 0xFF) == 0xFF ? 0 : int(user & 0xFF);
  if (!state || player >= menu::kPlayers) {
    original(ctx, base);
    if (state && ctx.r3.u32 == 0 && menu::TheGate().Taken()) std::fill_n(base + state + 4, 12, uint8_t{0});
    return;
  }
  uint8_t* const pad = base + state + 4;  // after the packet number
  const auto word = [pad](int at) { return uint16_t(pad[at] << 8 | pad[at + 1]); };
  const auto read = [&] {
    return menu::PadState{word(0), pad[2], pad[3], int16_t(word(4)), int16_t(word(6)), int16_t(word(8)), int16_t(word(10))};
  };
  const PPCContext before = ctx;
  {
    const menu::ReadOnly only(menu::ReadOnly::What::kPads);
    original(ctx, base);
  }
  menu::PadState raw, keys;
  const bool from_pad = ctx.r3.u32 == 0;
  uint32_t packet = 0;
  const auto count = [&] {
    packet += uint32_t(base[state]) << 24 | uint32_t(base[state + 1]) << 16 | uint32_t(base[state + 2]) << 8 | base[state + 3];
  };
  if (from_pad) raw = read(), count();
  if (menu::KeyboardPlayer() == player) {
    PPCContext again = before;
    const menu::ReadOnly only(menu::ReadOnly::What::kKeyboard);
    original(again, base);
    if (again.r3.u32 == 0) keys = read(), count(), ctx.r3.u64 = 0;
  }
  if (player == 0) menu::SeeFirstPress(uint16_t(raw.buttons | keys.buttons));
  if (ctx.r3.u32 != 0) return;

  if (player == 0) online::SeeWhatIsUsed(raw, keys);

  // The Esc menu first: while it's open, what's pressed is for it and not for a menu under it. It goes by the buttons as they are, so
  // a mix-up can always be put right there.
  const menu::PadState both = menu::Together(raw, keys);
  bool taken = menu::TheGate().Take(both.buttons, both.left_trigger, both.right_trigger, player);
  if (player == 1) {  // Player 1's Start and Back open it by themselves (bind_menu_pad)
    static std::atomic<bool> held = false;
    const bool now = (both.buttons & (menu::kStart | menu::kBack)) == (menu::kStart | menu::kBack);
    if (now && !held.exchange(now)) menu::OpenOrClose();
    held = now;
  }
  if (taken && player == 0) colours::PadIsMenus();
  menu::PadState out;
  if (!taken) {
    out = menu::Together(menu::Applied(raw, menu::SetupOf(player)), keys);
    const lobby::Pad now{out.buttons, out.left_trigger, out.right_trigger, out.left_x, out.left_y};
    taken = player == 0 ? colours::TakePad(now) : colours::PadTaken();
    if (!taken) taken = player == 0 ? moves::TakePad(now) : moves::PadTaken();
    if (!taken) taken = player == 0 ? menu::TakeMusicPad(now) : menu::MusicPadTaken();
    if (!taken) taken = player == 0 ? lobby::TakePad(now) : lobby::PadTaken();
    if (taken) out = {};
  }
  const auto put = [&](uint32_t at, uint32_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) base[at + uint32_t(i)] = uint8_t(value >> (8 * (bytes - 1 - i)));
  };
  put(state, packet, 4);
  put(state + 4, out.buttons, 2);
  pad[2] = out.left_trigger, pad[3] = out.right_trigger;
  const int16_t sticks[] = {out.left_x, out.left_y, out.right_x, out.right_y};
  for (uint32_t i = 0; i < 4; ++i) put(state + 8 + 2 * i, uint16_t(sticks[i]), 2);
}
REX_HOOK_RAW(__imp__XamInputSetState) {  // (user, 0, the two motors*)
  using namespace sf3tsoereborn;
  static PPCFunc* const original = online::OriginalImport("__imp__XamInputSetState");
  if (!original) return online::Unknown(ctx, base);
  const int player = (ctx.r3.u32 & 0xFF) == 0xFF ? 0 : int(ctx.r3.u32 & 0xFF);
  const uint32_t motors = ctx.r5.u32;
  if (!motors || player >= menu::kPlayers || menu::SetupOf(player).vibration) return original(ctx, base);
  uint8_t own[4];
  std::copy_n(base + motors, 4, own);
  std::fill_n(base + motors, 4, uint8_t{0});
  original(ctx, base);
  std::copy_n(own, 4, base + motors);
}
REX_HOOK_RAW(__imp__XamInputGetKeystrokeEx) {
  static PPCFunc* const original = sf3tsoereborn::online::OriginalImport("__imp__XamInputGetKeystrokeEx");
  if (!original) return sf3tsoereborn::online::Unknown(ctx, base);
  original(ctx, base);
  if (sf3tsoereborn::menu::TheGate().Taken() || sf3tsoereborn::colours::PadTaken() || sf3tsoereborn::moves::PadTaken() || sf3tsoereborn::menu::MusicPadTaken() ||
      sf3tsoereborn::lobby::PadTaken()) ctx.r3.u64 = 4306;  // ERROR_EMPTY
}
