#include <fstream>
#include <string>

#include "check.h"
#include "online/session_folder.h"

using namespace sf3tsoereborn::online;
namespace fs = std::filesystem;

int main() {
  const fs::path folder = fs::temp_directory_path() / "sf3_session_folder_test";
  fs::remove_all(folder);
  SessionFolder one(folder, 1), two(folder, 2);
  CHECK(two.List().empty());  // no folder yet

  HostedSession session;
  session.info = MakeSessionInfo(PlayerAddress(1), 42);
  session.public_slots = 8;
  CHECK(one.Publish(session));
  CHECK(one.List().empty());  // not your own
  CHECK(two.List().size() == 1 && two.List()[0] == session);
  session.filled = 2;
  CHECK(one.Publish(session));  // over the old one
  CHECK(two.List().size() == 1 && two.List()[0].filled == 2);

  // Left by a copy that crashed.
  const fs::path file = folder / "player1.session";
  fs::last_write_time(file, fs::file_time_type::clock::now() - std::chrono::seconds(11));
  CHECK(two.List().empty());
  CHECK(one.Publish(session));

  std::ofstream(folder / "player3.session") << "half a fi";
  std::ofstream(folder / "notes.txt") << "not a session";
  CHECK(two.List().size() == 1);

  one.Remove();
  CHECK(two.List().empty() && !fs::exists(file));
  one.Remove();
  one.Tick();
  CHECK(!fs::exists(file));
  fs::remove_all(folder);
  if (!g_failed) std::printf("ok\n");
  return g_failed ? 1 : 0;
}
