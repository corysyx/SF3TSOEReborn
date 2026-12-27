// The other player's ping in the lobby. The game measures it itself, but its first try only starts after 5 seconds and takes
// five answers, and until then the lobby shows "PING: ?". The link knows the ping already, so that is shown until the game
// has its own. The log says which pings were shown, and whether the game's own ever came.

#include <array>
#include <bit>
#include <cstdint>

#include <rex/hook.h>
#include <rex/logging.h>

#include "live_intercept.h"
#include "play_online.h"

#ifndef SF3TSOEREBORN_TU  // the addresses are for the game without a title update

// 0x82206B90 brings the lobby screen up to date after something in it changed. r3 is the lobby.
REX_EXTERN(__imp__sub_82206B90);

REX_HOOK_RAW(sub_82206B90)
{
    constexpr uint32_t kPlayers = 8;
    constexpr uint32_t kNameLengths = 0x98 + 0x10, kNameSize = 0x1C;  // eight names; a length of 0 is an empty place
    constexpr uint32_t kPings = 0x178;                                // eight times in seconds; -1 = not known
    constexpr uint32_t kConnections = 0x8335E62C;                     // a list; its first entry is this PC
    constexpr float kUnknown = -1.0f;

    using namespace sf3tsoereborn::online;
    if (!Enabled()) return __imp__sub_82206B90(ctx, base);

    const auto read = [base](uint32_t at) {
        return uint32_t(base[at]) << 24 | uint32_t(base[at + 1]) << 16 | uint32_t(base[at + 2]) << 8 | base[at + 3];
    };
    const auto write = [base](uint32_t at, uint32_t value) {
        for (int i = 0; i < 4; ++i) base[at + i] = uint8_t(value >> (24 - 8 * i));
    };
    const uint32_t lobby = ctx.r3.u32;
    const uint32_t list = read(kConnections);
    const uint32_t first = list ? read(list) : 0;
    const uint32_t own_place = first && first != list ? read(first + 0x38) : kPlayers;

    if (own_place < kPlayers) {
        // Through the link there is only one other player, so every other name is that friend.
        const LinkStatus link = OnlineStatus();
        for (uint32_t place = 0; place < kPlayers; ++place) {
            const uint32_t at = lobby + kPings + 4 * place;
            if (place == own_place || !read(lobby + kNameLengths + kNameSize * place)) continue;
            if (link.state == LinkStatus::State::kConnected && link.ping_ms >= 0 &&
                std::bit_cast<float>(read(at)) == kUnknown) {
                write(at, std::bit_cast<uint32_t>(float(link.ping_ms) / 1000.0f));
                REXLOG_INFO("[online] lobby ping of player {}: {} ms, from the link", place + 1, link.ping_ms);
            }
        }
    }

    std::array<uint32_t, kPlayers> before;
    for (uint32_t place = 0; place < kPlayers; ++place) before[place] = read(lobby + kPings + 4 * place);
    __imp__sub_82206B90(ctx, base);
    for (uint32_t place = 0; place < kPlayers; ++place) {
        const uint32_t now = read(lobby + kPings + 4 * place);
        if (now == before[place]) continue;
        REXLOG_INFO("[online] lobby ping of player {}: {:.0f} ms, measured by the game", place + 1,
                    std::bit_cast<float>(now) * 1000.0f);
    }
}

#endif
