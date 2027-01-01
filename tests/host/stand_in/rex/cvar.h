// Stands in for the toolkit's settings: the test says what they are.
#pragma once
#include <map>
#include <string>
#include <string_view>
namespace rex::cvar {
inline std::map<std::string, std::string, std::less<>> g_flags;
inline std::string GetFlagByName(std::string_view name)
{
    const auto found = g_flags.find(name);
    return found == g_flags.end() ? std::string() : found->second;
}
}  // namespace rex::cvar
