// The list of open sessions, shared by copies on one PC: one small file per hosted session in a folder. Standard
// library only.
#pragma once

#include <chrono>
#include <filesystem>
#include <optional>
#include <vector>

#include "live_session.h"

namespace sf3tsoereborn::online {

class SessionFolder {
 public:
  static constexpr std::chrono::seconds kRefresh{2};
  static constexpr std::chrono::seconds kExpiry{10};  // a file this old was left by a copy that closed or crashed

  // `player` names this copy's file; List() leaves it out.
  SessionFolder(std::filesystem::path folder, int player);

  bool Publish(const HostedSession& session);
  void Remove();
  // Call often: keeps the file fresh while a session is open.
  void Tick();
  std::vector<HostedSession> List() const;

 private:
  bool Write() const;
  std::filesystem::path folder_, file_;
  std::optional<HostedSession> open_;
  std::chrono::steady_clock::time_point written_{};
};

}  // namespace sf3tsoereborn::online
