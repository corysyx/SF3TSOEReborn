// The game's options screen isn't in here. With screens.zip as an argument, checks the real one too.
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>

#include "check.h"
#include "lobby/game_font.h"
#include "video/crt_filter.h"
#include "video/final_picture_shader.h"
#include "video/final_picture_spirv.h"

using namespace sf3tsoereborn::video;

namespace {

void Put(std::vector<uint8_t>& to, uint32_t value, int bytes)
{
    for (int i = 0; i < bytes; ++i) to.push_back(uint8_t(value >> (8 * i)));
}

// A Flash file with one set of steps, which ends as the real one's does
std::vector<uint8_t> Movie(std::string_view name, std::vector<uint8_t> end)
{
    std::vector<uint8_t> steps{0x88};
    std::string words("\2\0btnArr6\0", 10);
    words += name;
    words += '\0';
    Put(steps, uint32_t(words.size()), 2);
    steps.insert(steps.end(), words.begin(), words.end());
    steps.resize(steps.size() + 80, 0x17);
    steps.insert(steps.end(), end.begin(), end.end());
    std::vector<uint8_t> flash{'G', 'F', 'X', 10, 0, 0, 0, 0, 0, 0, 24, 1, 0};
    Put(flash, 12 << 6 | 63, 2);
    Put(flash, uint32_t(steps.size()), 4);
    flash.insert(flash.end(), steps.begin(), steps.end());
    Put(flash, 0, 2);
    for (int i = 0; i < 4; ++i) flash[4 + size_t(i)] = uint8_t(flash.size() >> (8 * i));
    return flash;
}

bool Has(const std::vector<uint8_t>& data, std::string_view text)
{
    return std::string(data.begin(), data.end()).find(text) != std::string::npos;
}

}  // namespace

int main(int count, char** words)
{
    CHECK(RowOf("off") == 0 && RowOf("cabinet") == 5 && RowOf("lines") == 6 && RowOf("something") == 0);

    // The shader takes the kind as the whole part and the strength from the rest
    for (int kind = 1; kind <= kSmooth; ++kind)
        for (int percent = 0; percent <= 100; ++percent) {
            const float number = ForShader(kind, percent), whole = std::floor(number + 0.001f);
            CHECK(whole == float(kind));
            CHECK(std::abs((number - whole) * 2 - float(percent) / 100) < 0.01f);
        }

    const std::vector<uint8_t> init{0x96, 7, 0, 7, 0, 0, 0, 0, 8, 0x4A, 0x3D, 0x17, 0};
    const auto movie = Movie("%scanLines", init);
    const auto longer = AddFilterRow(movie);
    CHECK(longer && Has(*longer, "CRT FILTER") && !Has(*longer, "%scanLines") && Has(*longer, "TRINITRON"));
    CHECK(longer && longer->size() == ((*longer)[4] | size_t((*longer)[5]) << 8));
    CHECK(longer && std::equal(init.begin(), init.end(), longer->end() - 2 - std::ptrdiff_t(init.size())));
    CHECK(!AddFilterRow(Movie("%scanLine", init)));
    CHECK(!AddFilterRow(Movie("%scanLines", {0x17, 0x17, 0})));
    CHECK(!AddFilterRow(std::span(movie).first(40)) && !AddFilterRow({}));

    CHECK(std::string_view(reinterpret_cast<const char*>(kFinalPictureShader), 4) == "DXBC");
    CHECK((kFinalPictureShader[24] | size_t(kFinalPictureShader[25]) << 8) == (sizeof kFinalPictureShader & 0xFFFF));

    CHECK(kFinalPictureSpirv[0] == 0x03 && kFinalPictureSpirv[1] == 0x02 && kFinalPictureSpirv[2] == 0x23 && kFinalPictureSpirv[3] == 0x07);
    CHECK(sizeof kFinalPictureSpirv % 4 == 0);

    if (count > 1) {
        std::ifstream in(words[1], std::ios::binary);
        const std::vector<uint8_t> zip{std::istreambuf_iterator<char>(in), {}};
        const auto options = sf3tsoereborn::lobby::FromZip(zip, "flash/options.gfx");
        CHECK(options && AddFilterRow(*options));
    }
    if (!g_failed) std::printf("ok\n");
    return g_failed != 0;
}
