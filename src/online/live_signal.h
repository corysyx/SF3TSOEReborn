// When to tell the game that Xbox Live is connected. Standard library only.
//
// The game waits for the system notification "Live connection changed: established" before it lets anyone past the
// online menu (it checks for it every frame, at 0x82474C40). The toolkit never sends it.
#pragma once

#include <cstdint>
#include <map>
#include <mutex>

namespace sf3tsoereborn::online {

inline constexpr uint32_t kNotifyLiveConnection = 0x02000001;  // XN_LIVE_CONNECTIONCHANGED
inline constexpr uint32_t kLiveConnected = 0x001510F0;         // XONLINE_S_LOGON_CONNECTION_ESTABLISHED
inline constexpr uint64_t kLiveArea = 1ull << 1;               // the listener mask bit for Xbox Live notifications
// Looks a listener makes before it is told: about a second, so the game has finished starting up.
inline constexpr int kLooksBeforeSignal = 60;

class ConnectionSignal {
 public:
  // The game made a listener for the notification areas in `mask`.
  void OnCreate(uint32_t handle, uint64_t mask) {
    const std::lock_guard lock(mutex_);
    looks_.erase(handle);  // handles are used again after a listener is closed
    if (mask & kLiveArea) looks_[handle] = 0;
  }
  // The game looked for a notification. True once for each Live listener: send the signal now.
  bool OnLook(uint32_t handle) {
    const std::lock_guard lock(mutex_);
    const auto it = looks_.find(handle);
    if (it == looks_.end()) return false;
    if (++it->second < kLooksBeforeSignal) return false;
    looks_.erase(it);
    return true;
  }

 private:
  std::mutex mutex_;
  std::map<uint32_t, int> looks_;
};

}  // namespace sf3tsoereborn::online
