#include "menu/menu_pages.h"

#include <mutex>
#include <utility>

#include "menu/menu_pad.h"

namespace sf3tsoereborn::menu {
namespace {

std::mutex g_mutex;
std::function<void()> g_open;
std::optional<MenuPage> g_page;

}  // namespace

bool OnScreenMessage(std::string_view name)
{
    std::optional<MenuPage> page;
    if (name == "OpenAchievements") page = MenuPage::kAchievements;
    else if (name == "OpenMarketplace") page = MenuPage::kExtras;
    else if (name == "LobbyInvitePlayer") page = MenuPage::kOnline;
    if (!page) return false;
    const std::lock_guard lock(g_mutex);
    if (!g_open) return false;
    if (TheGate().IsOpen()) return true;  // opening it again would close it
    g_page = page;
    g_open();
    return true;
}

void SetMenuOpener(std::function<void()> open)
{
    const std::lock_guard lock(g_mutex);
    g_open = std::move(open);
}

void OpenOrClose()
{
    const std::lock_guard lock(g_mutex);
    if (g_open) g_open();
}

std::optional<MenuPage> TakePage()
{
    const std::lock_guard lock(g_mutex);
    return std::exchange(g_page, std::nullopt);
}

}  // namespace sf3tsoereborn::menu
