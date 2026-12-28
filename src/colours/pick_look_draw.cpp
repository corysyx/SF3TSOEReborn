#include "colours/pick_look_draw.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>

#include "colours/fighters.h"
#include "lobby/canvas.h"

namespace sf3tsoereborn::colours {
namespace {

using namespace lobby;

constexpr ImU32 kInk = IM_COL32(0, 0, 0, 255);
ImU32 Full(Colour c) { return IM_COL32(ToFull(c.red), ToFull(c.green), ToFull(c.blue), 255); }

}  // namespace

std::array<int, 3> ShownColours(const Picture& picture, std::span<const Palette> looks, int columns)
{
    std::vector<std::pair<double, int>> worth;
    for (int i = 1; i < kColours; ++i) {
        double differs = 1;
        for (size_t look = 0; look < looks.size(); ++look) {
            if (int(look % size_t(kLooksEach)) >= columns || looks[look] == Palette{}) continue;
            const Colour a = looks[look][size_t(i)], b = looks[0][size_t(i)];
            differs += std::abs(a.red - b.red) + std::abs(a.green - b.green) + std::abs(a.blue - b.blue);
        }
        if (Brightness(looks[0][size_t(i)]) > 3) worth.push_back({differs * picture.dots[size_t(i)], i});
    }
    std::ranges::sort(worth, std::greater{});
    std::array<int, 3> shown{1, 1, 1};
    size_t found = 0;
    // Shades of one thing are next to each other, so not too close to one that's there already
    for (const int apart : {9, 1})
        for (const auto& [value, i] : worth) {
            if (found == shown.size()) return shown;
            if (std::all_of(shown.begin(), shown.begin() + long(found), [&](int other) { return std::abs(other - i) >= apart; })) shown[found++] = i;
        }
    return shown;
}

void DrawChip(Canvas& canvas, float x, float y, float right, float bottom, const Palette& colours, const std::array<int, 3>& shown, bool own)
{
    const float low = y + (bottom - y) * 0.55f, middle = (x + right) / 2;
    const auto fill = [&](float x1, float y1, float x2, float y2, int which) {
        const ImU32 colour = Full(colours[size_t(shown[size_t(which)])]);
        canvas.Box(x1, y1, x2, y2, colour, colour);
    };
    fill(x, y, right, low, 0), fill(x, low, middle, bottom, 1), fill(middle, low, right, bottom, 2);
    if (!own) return;
    const float size = (right - x) * 0.26f;
    canvas.Triangle(right - size - 4, y, right, y, right, y + size + 4, kInk);
    canvas.Triangle(right - size, y, right, y, right, y + size, kChanged);
}

void DrawPick(ImDrawList& list, const ImVec2& window, const PickView& view, const PickLooks& looks, int player, const Fonts& fonts)
{
    Canvas canvas(list, window, fonts);
    const float x = player ? 662.0f : 70.0f, right = x + 548, bottom = 674;
    const std::string who = std::string(player ? "2P   " : "1P   ") + (view.fighter < kFighters ? kRoster[size_t(view.fighter)].name : "");
    // Only as tall as his looks need, down to the same line for both players
    int rows = 0;
    for (int pack = 0; pack < kPacks; ++pack) rows += view.there.Has(pack);
    const float y = view.secret ? bottom - 74 : bottom - 88 - 58 * float(std::max(rows, 2));
    canvas.Box(x, y, right, bottom, IM_COL32(26, 26, 30, 244), IM_COL32(8, 8, 10, 250));
    canvas.Frame(x, y, right, bottom, IM_COL32(90, 90, 90, 255));
    canvas.Box(x, y, right, y + 30, IM_COL32(0xC4, 0x12, 0x18, 255), IM_COL32(0x9A, 0x0C, 0x12, 255));
    canvas.Text(x + 12, y + 15, 19, kWhite, who);
    if (view.secret) return canvas.Text((x + right) / 2, y + 52, 19, kText, "CHOOSING COLOURS", 0.5f);
    canvas.Text(right - 12, y + 15, 17, kWhite, "PICK YOUR COLOURS", 1);

    if (looks.picture) {
        const Picture& picture = *looks.picture;
        const float left = x + 8, end = x + 168, foot = bottom - 40;
        const float size = std::min({2.0f, (end - left) / float(picture.width), (foot - y - 38) / float(picture.height)});
        const float from = (left + end - size * float(picture.width)) / 2, top = foot - size * float(picture.height);
        std::array<ImU32, kColours> colours;
        for (size_t i = 0; i < colours.size(); ++i) colours[i] = Full(looks.colours[size_t(view.look)][i]);
        for (const Picture::Run& run : picture.runs) canvas.Dots(from, top, size, run.x, run.y, run.width, colours[run.colour]);
    }

    constexpr float kStep = 40.5f, kWide = 36, kHigh = 44;
    const float grid = x + 256;
    int row = 0;
    ImVec2 at{};
    for (int pack = 0; pack < kPacks; ++pack) {
        if (!view.there.Has(pack)) continue;
        const float top = y + 46 + 58 * float(row++);
        canvas.Text(grid - 14, top + kHigh / 2, 17, view.look / kLooksEach == pack ? kSelected : kText, PackName(pack), 1);
        for (int column = 0; column < view.there.columns; ++column) {
            const int look = pack * kLooksEach + column;
            const float left = grid + kStep * float(column);
            if (look == view.look) {
                at = {left, top};
                continue;
            }
            DrawChip(canvas, left, top, left + kWide, top + kHigh, looks.colours[size_t(look)], looks.shown, looks.own[size_t(look)]);
            if (look == view.taken) canvas.Box(left, top, left + kWide, top + kHigh, IM_COL32(0, 0, 0, 190), IM_COL32(0, 0, 0, 190));
        }
    }
    const bool taken = view.look == view.taken;
    canvas.Box(at.x - 7, at.y - 7, at.x + kWide + 7, at.y + kHigh + 7, kInk, kInk);
    canvas.Box(at.x - 5, at.y - 5, at.x + kWide + 5, at.y + kHigh + 5, taken ? kDim : kSelected, taken ? kDim : kSelected);
    DrawChip(canvas, at.x - 2, at.y - 2, at.x + kWide + 2, at.y + kHigh + 2, looks.colours[size_t(view.look)], looks.shown, looks.own[size_t(view.look)]);

    canvas.Box(x + 1, bottom - 34, right - 1, bottom - 1, kInk, kInk);
    const std::string name = (view.look < kLooksEach ? "ORIGINAL   " : "") + LookName(view.fighter, view.look);
    canvas.Text(x + 14, bottom - 17, 19, taken ? kDim : kSelected, name);
    canvas.Text(right - 14, bottom - 17, 15, kDim, taken ? (player ? "1P HAS THIS ONE" : "2P HAS THIS ONE") : "ARROWS CHANGE IT,  ANY ATTACK TAKES IT", 1);
}

}  // namespace sf3tsoereborn::colours
