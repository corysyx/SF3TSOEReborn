// The call log's entry point for the Xbox Live functions this project answers itself (src/xbox_live.cpp).
#pragma once

#include <cstdint>
#include <initializer_list>
#include <string_view>

namespace sf3tsoereborn::online {

// True when the setting online_log_calls is on.
bool LoggingCalls();
// Adds one call to logs/live_calls.log. Does nothing when logging is off.
void LogCall(std::string_view name, std::initializer_list<uint32_t> args, uint32_t result);

}  // namespace sf3tsoereborn::online
