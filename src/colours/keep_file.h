// A player's file that can't be read (from a newer version, or changed by hand) is never lost: a copy stays next to it. Standard library only.
#pragma once

#include <filesystem>
#include <string>
#include <system_error>

namespace sf3tsoereborn::colours {

// 02.txt becomes 02.unread-1.txt, or the next number that's free. False: it couldn't be copied, so it must not be written over.
inline bool KeepUnreadable(const std::filesystem::path& path)
{
    std::error_code error;
    if (!std::filesystem::exists(path, error)) return !error;
    for (int number = 1; number < 1000; ++number) {
        auto copy = path;
        copy.replace_extension(".unread-" + std::to_string(number) + ".txt");
        if (std::filesystem::exists(copy, error)) continue;
        return std::filesystem::copy_file(path, copy, error) && !error;
    }
    return false;
}

}  // namespace sf3tsoereborn::colours
