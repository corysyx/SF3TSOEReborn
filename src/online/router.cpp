#include "router.h"

#include <array>
#include <cstdio>
#include <memory>
#include <string>

#include "miniupnpc.h"
#include "upnpcommands.h"

namespace sf3tsoereborn::online {

namespace {

constexpr const char* kSeconds = "14400";  // four hours

struct Router {
  UPNPUrls urls{};
  IGDdatas data{};
  bool found = false;
  ~Router() {
    if (found) FreeUPNPUrls(&urls);
  }
  void Close(const std::string& port) {
    UPNP_DeletePortMapping(urls.controlURL, data.first.servicetype, port.c_str(), "UDP", nullptr);
  }
};

std::string IpText(uint32_t ip) {
  char text[16];
  std::snprintf(text, sizeof(text), "%u.%u.%u.%u", unsigned(ip >> 24), unsigned(ip >> 16 & 255), unsigned(ip >> 8 & 255),
                unsigned(ip & 255));
  return text;
}

uint32_t ReadIp(const char* text) {
  unsigned a, b, c, d;
  char more;
  if (std::sscanf(text, "%3u.%3u.%3u.%3u%c", &a, &b, &c, &d, &more) != 4 || a > 255 || b > 255 || c > 255 || d > 255) {
    return 0;
  }
  return a << 24 | b << 16 | c << 8 | d;
}

}  // namespace

std::optional<OpenedPort> OpenRouterPort(uint16_t port, uint32_t home_ip) {
  int error = 0;
  UPNPDev* const devices = upnpDiscover(2000, IpText(home_ip).c_str(), nullptr, UPNP_LOCAL_PORT_ANY, 0, 2, &error);
  if (!devices) return std::nullopt;
  const auto router = std::make_shared<Router>();
  std::array<char, 64> home{}, outside{};
  const int kind = UPNP_GetValidIGD(devices, &router->urls, &router->data, home.data(), int(home.size()), outside.data(),
                                    int(outside.size()));
  freeUPNPDevlist(devices);
  router->found = kind != UPNP_NO_IGD;
  if (kind != UPNP_CONNECTED_IGD && kind != UPNP_PRIVATEIP_IGD) return std::nullopt;
  const uint32_t outside_ip = ReadIp(outside.data());
  if (!outside_ip) return std::nullopt;

  const std::string inside = std::to_string(port);
  for (int i = 0; i < 5; ++i) {  // the same port on the outside, or the next ones if it's taken
    const auto wanted = uint16_t(port + i);
    if (wanted < 1024) break;
    const std::string text = std::to_string(wanted);
    const int result = UPNP_AddPortMapping(router->urls.controlURL, router->data.first.servicetype, text.c_str(),
                                           inside.c_str(), home.data(), "Street Fighter III online", "UDP", nullptr,
                                           kSeconds);
    if (result == UPNPCOMMAND_SUCCESS) {
      return OpenedPort{{outside_ip, wanted}, [router, text] { router->Close(text); }};
    }
    if (result != 718) break;  // 718: that port is in use by someone else
  }
  return std::nullopt;
}

}  // namespace sf3tsoereborn::online
