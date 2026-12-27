// Stands between the game and the toolkit's Xbox Live functions: each function here calls the toolkit's own version and,
// with online_log_calls on, writes the call to logs/live_calls.log. Three answers differ from the toolkit's, and only
// with online_enabled on: the "Xbox Live is connected" notification (live_signal.h), the session a host creates
// (live_session.h), and "listening" for other players' connection checks, which now succeeds.
//
// How it works: the game's code calls these functions by name (__imp__...). A definition in the game's program wins over
// the one in the toolkit's library, as src/xbox_live.cpp already relies on. The library's own version is still there and
// is found by name at run time.

#include "live_intercept.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <random>
#include <span>
#include <string>
#include <system_error>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xnotifylistener.h>

#include "live_log.h"
#include "live_session.h"
#include "live_signal.h"

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#else
#include <dlfcn.h>
#endif

REXCVAR_DEFINE_BOOL(online_log_calls, false, "Online",
                    "Write every Xbox Live call the game makes to logs/live_calls.log");

REXCVAR_DEFINE_BOOL(online_enabled, false, "Online",
                    "Tell the game that Xbox Live is connected, so its online menus open");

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
    const std::filesystem::path path = rex::filesystem::GetExecutableFolder() / "logs" / "live_calls.log";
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

void Call(PPCFunc* original, const char* name, size_t arg_count, Extra extra, PPCContext& ctx, uint8_t* base) {
  if (!LoggingCalls() || !original) {
    if (original) {
      original(ctx, base);
    } else {
      ctx.r3.u64 = 120;  // ERROR_CALL_NOT_IMPLEMENTED
    }
    return;
  }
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
  original(ctx, base);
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
  if (!REXCVAR_GET(online_enabled) || !Signal().OnLook(handle)) return;
  if (auto listener = REX_KERNEL_OBJECTS()->LookupObject<rex::system::XNotifyListener>(handle)) {
    listener->EnqueueNotification(kNotifyLiveConnection, kLiveConnected);
    REXLOG_INFO("[online] told the game that Xbox Live is connected");
  }
}

uint64_t Random64() {
  std::random_device device;
  return uint64_t(device()) << 32 | device();
}

// Fills in what the toolkit's session messages leave empty. Runs before the toolkit reports the message as done, because
// the game may read the answer as soon as that happens.
void AnswerSessionMessage(const PPCContext& ctx, uint8_t* base) {
  const uint32_t message = ctx.r4.u32, buffer = ctx.r6.u32, length = ctx.r7.u32;
  if (!REXCVAR_GET(online_enabled) || ctx.r3.u32 != kXgiApp || !buffer) return;
  if (message == kSessionCreate && length == 28) {
    if (const auto host = ReadHostRequest(std::span<const uint8_t>(base + buffer, length))) {
      WriteSessionInfo(std::span<uint8_t, kSessionInfoSize>(base + host->info, kSessionInfoSize), Random64());
      const uint64_t nonce = Random64();
      for (int i = 0; i < 8; ++i) base[host->nonce + i] = uint8_t(nonce >> (56 - 8 * i));
      REXLOG_INFO("[online] created a session for the game to host");
    }
  } else if (message == kSessionSearchEx && length == 36) {
    // No other players to find yet: say so, rather than leave whatever was in the game's buffer.
    const uint32_t size = Read32(base, buffer + 24), results = Read32(base, buffer + 28);
    if (results && size >= 8) std::fill_n(base + results, 8, uint8_t{0});
  }
}

// XNetQosListen: the toolkit always fails it, and the game then says "Failed to host game".
void ListenAnswer(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = 0; }

}  // namespace

bool LoggingCalls() { return REXCVAR_GET(online_log_calls); }

void LogCall(std::string_view name, std::initializer_list<uint32_t> args, uint32_t result) {
  if (!LoggingCalls()) return;
  const std::span<const uint32_t> shown(args.begin(), args.size());
  const std::string key = FormatCall(name, shown, 0);
  Log().Write(key.substr(0, key.rfind(" ->")), FormatCall(name, shown, result));
}

}  // namespace sf3tsoereborn::online

// Defines __imp__<name>, passing the call on to the toolkit's own version.
#define SF3_WATCH(name, arg_count, extra)                                                                 \
  REX_HOOK_RAW(__imp__##name) {                                                                           \
    static PPCFunc* const original = sf3tsoereborn::online::OriginalImport("__imp__" #name);              \
    sf3tsoereborn::online::Call(original, #name, arg_count, sf3tsoereborn::online::Extra::extra, ctx, base); \
  }

// Application messages: every XSession and leaderboard call arrives here.
SF3_WATCH(XMsgInProcessCall, 4, kMessageSync)
REX_HOOK_RAW(__imp__XMsgStartIORequest) {
  static PPCFunc* const original = sf3tsoereborn::online::OriginalImport("__imp__XMsgStartIORequest");
  sf3tsoereborn::online::AnswerSessionMessage(ctx, base);
  sf3tsoereborn::online::Call(original, "XMsgStartIORequest", 5, sf3tsoereborn::online::Extra::kMessageAsync, ctx, base);
}
SF3_WATCH(XMsgCancelIORequest, 2, kNone)
REX_HOOK_RAW(__imp__XNotifyGetNext) {
  static PPCFunc* const original = sf3tsoereborn::online::OriginalImport("__imp__XNotifyGetNext");
  sf3tsoereborn::online::SignalIfDue(ctx.r3.u32);
  sf3tsoereborn::online::Call(original, "XNotifyGetNext", 4, sf3tsoereborn::online::Extra::kNotify, ctx, base);
}
REX_HOOK_RAW(__imp__XamNotifyCreateListener) {
  static PPCFunc* const original = sf3tsoereborn::online::OriginalImport("__imp__XamNotifyCreateListener");
  const uint64_t mask = ctx.r3.u64;
  sf3tsoereborn::online::Call(original, "XamNotifyCreateListener", 2, sf3tsoereborn::online::Extra::kNone, ctx, base);
  sf3tsoereborn::online::Signal().OnCreate(ctx.r3.u32, mask);
}

// Players and sessions
SF3_WATCH(XamUserGetXUID, 3, kNone)
SF3_WATCH(XamUserGetName, 3, kNone)
SF3_WATCH(XamSessionCreateHandle, 1, kNone)
SF3_WATCH(XamSessionRefObjByHandle, 2, kNone)

// Addresses, keys and connection quality
SF3_WATCH(NetDll_XNetStartup, 2, kNone)
SF3_WATCH(NetDll_XNetGetTitleXnAddr, 2, kNone)
SF3_WATCH(NetDll_XNetXnAddrToInAddr, 4, kNone)
SF3_WATCH(NetDll_XNetInAddrToXnAddr, 4, kNone)
SF3_WATCH(NetDll_XNetServerToInAddr, 4, kNone)
SF3_WATCH(NetDll_XNetRegisterKey, 3, kNone)
SF3_WATCH(NetDll_XNetUnregisterKey, 2, kNone)
SF3_WATCH(NetDll_XNetCreateKey, 3, kNone)
SF3_WATCH(NetDll_XNetConnect, 2, kNone)
SF3_WATCH(NetDll_XNetGetConnectStatus, 2, kNone)
REX_HOOK_RAW(__imp__NetDll_XNetQosListen) {
  static PPCFunc* const original = sf3tsoereborn::online::OriginalImport("__imp__NetDll_XNetQosListen");
  PPCFunc* const answer = REXCVAR_GET(online_enabled) ? &sf3tsoereborn::online::ListenAnswer : original;
  sf3tsoereborn::online::Call(answer, "NetDll_XNetQosListen", 6, sf3tsoereborn::online::Extra::kNone, ctx, base);
}
SF3_WATCH(NetDll_XNetQosLookup, 8, kNone)
SF3_WATCH(NetDll_XNetQosRelease, 2, kNone)
SF3_WATCH(NetDll_XNetGetEthernetLinkStatus, 1, kNone)
SF3_WATCH(NetDll_XNetDnsLookup, 4, kNone)

// Sockets
SF3_WATCH(NetDll_socket, 4, kNone)
SF3_WATCH(NetDll_bind, 4, kAddress5)
SF3_WATCH(NetDll_getsockname, 4, kNone)
SF3_WATCH(NetDll_sendto, 7, kAddress8)
SF3_WATCH(NetDll_recvfrom, 7, kNone)
SF3_WATCH(NetDll_WSASendTo, 8, kAddress9)
SF3_WATCH(NetDll_WSARecvFrom, 8, kNone)
SF3_WATCH(NetDll_WSAGetOverlappedResult, 6, kNone)
SF3_WATCH(NetDll_WSAEventSelect, 4, kNone)
SF3_WATCH(NetDll_closesocket, 2, kNone)
