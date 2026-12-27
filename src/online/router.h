// Asks the home router (by UPnP) to let other players' packets through while we host.
#pragma once

#include <cstdint>
#include <optional>

#include "link.h"

namespace sf3tsoereborn::online {

// A PortOpener for the link. Takes a few seconds. Nothing when the router doesn't allow it. The port is only opened with a
// time limit, so it closes by itself if the game crashes.
std::optional<OpenedPort> OpenRouterPort(uint16_t port, uint32_t home_ip);

}  // namespace sf3tsoereborn::online
