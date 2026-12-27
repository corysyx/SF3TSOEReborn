// What the rest of the project may use of the Xbox Live layer: who this copy is, and the call log.
#pragma once

#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>

namespace sf3tsoereborn::online {

// The setting online_enabled.
bool Enabled();
// This copy's player number, 1 unless the setting online_player says otherwise.
int ThisPlayer();
std::string ThisPlayerName();
// True when several copies run on this PC for a test (online_player is set).
bool SeveralCopies();

// True when the setting online_log_calls is on.
bool LoggingCalls();
// Adds one call to logs/live_calls.log. Does nothing when logging is off.
void LogCall(std::string_view name, std::initializer_list<uint32_t> args, uint32_t result);
// Adds a line of its own. Only written when it differs from the last line with the same key.
void LogNote(std::string_view key, std::string line);

}  // namespace sf3tsoereborn::online
