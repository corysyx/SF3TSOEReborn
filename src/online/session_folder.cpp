#include "session_folder.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

namespace sf3tsoereborn::online {

namespace fs = std::filesystem;

SessionFolder::SessionFolder(fs::path folder, int player)
    : folder_(std::move(folder)), file_(folder_ / ("player" + std::to_string(player) + ".session")) {}

bool SessionFolder::Write() const {
  std::error_code error;
  fs::create_directories(folder_, error);
  // Written beside the real name and then renamed, so a reader never sees half a file.
  fs::path temporary = file_;
  temporary += ".new";
  {
    std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
    const std::string bytes = PackSession(*open_);
    out.write(bytes.data(), std::streamsize(bytes.size()));
    if (!out.flush()) return false;
  }
  fs::rename(temporary, file_, error);
  return !error;
}

bool SessionFolder::Publish(const HostedSession& session) {
  open_ = session;
  written_ = std::chrono::steady_clock::now();
  return Write();
}

void SessionFolder::Remove() {
  if (!open_) return;
  open_.reset();
  std::error_code ignored;
  fs::remove(file_, ignored);
}

void SessionFolder::Tick() {
  const auto now = std::chrono::steady_clock::now();
  if (!open_ || now - written_ < kRefresh) return;
  written_ = now;
  Write();
}

std::vector<HostedSession> SessionFolder::List() const {
  std::vector<HostedSession> sessions;
  std::error_code error;
  for (fs::directory_iterator entry(folder_, error), end; !error && entry != end; entry.increment(error)) {
    const fs::path& path = entry->path();
    if (path.extension() != ".session" || path == file_) continue;
    std::error_code unreadable;
    const auto age = fs::file_time_type::clock::now() - fs::last_write_time(path, unreadable);
    if (unreadable || age > kExpiry) continue;
    std::ifstream in(path, std::ios::binary);
    const std::string bytes{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (auto session = UnpackSession(bytes)) sessions.push_back(std::move(*session));
  }
  return sessions;
}

}  // namespace sf3tsoereborn::online
