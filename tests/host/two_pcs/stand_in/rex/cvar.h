#pragma once
#include <string>
// A setting is a variable. A text starts empty whatever its default is: the test must never call the real server.
#define REXCVAR_DEFINE_STRING(name, ...) std::string g_setting_##name
#define REXCVAR_DEFINE_BOOL(name, value, ...) bool g_setting_##name = value
#define REXCVAR_GET(name) g_setting_##name
