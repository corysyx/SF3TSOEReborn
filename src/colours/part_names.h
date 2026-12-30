// What the colours of the fighters without a gi are for, by looking at every one of them in the fighters' own pictures. Standard library only.
// Colours that only show in a cut-scene aren't in here; every single shade can still be reached one by one.
#pragma once

#include <array>
#include <span>

namespace sf3tsoereborn::colours {

struct NamedPart {
    const char* name;
    struct Range { int first, last; };
    std::array<Range, 4> ranges;  // 0 to 0: none
};

inline constexpr NamedPart kAlexParts[] = {{"SKIN", {{{1, 15}}}}, {"HAIR", {{{53, 58}}}}, {"HEADBAND", {{{48, 52}}}}, {"FACE PAINT", {{{59, 63}}}},
                                           {"TROUSERS AND GLOVES", {{{16, 27}}}}, {"BUCKLES", {{{28, 31}}}}, {"BOOTS", {{{38, 47}}}}, {"TORN SHIRT", {{{32, 37}}}}};
inline constexpr NamedPart kYunParts[] = {{"VEST", {{{2, 8}, {20, 25}}}}, {"TROUSERS", {{{30, 31}, {33, 39}}}}, {"SKIN", {{{9, 11}, {40, 47}}}}, {"CAP", {{{16, 19}, {32, 32}}}},
                                          {"ARM GUARDS", {{{26, 29}}}}, {"SHOES", {{{1, 1}, {12, 15}}}}};
inline constexpr NamedPart kDudleyParts[] = {{"SKIN", {{{1, 8}, {10, 15}}}}, {"HAIR", {{{9, 9}}}}, {"SHIRT", {{{32, 41}}}}, {"BRACES", {{{16, 18}}}}, {"GLOVES", {{{19, 25}}}},
                                             {"GLOVE CUFFS", {{{26, 31}}}}, {"TROUSERS", {{{48, 56}, {62, 63}}}}, {"TROUSER STRIPE", {{{57, 61}}}}, {"SHOES", {{{42, 47}}}}};
inline constexpr NamedPart kNecroParts[] = {{"SKIN", {{{1, 11}, {32, 39}}}}, {"HEAD MARKINGS", {{{12, 15}, {29, 31}}}}, {"SUIT", {{{40, 48}}}}, {"KNEES AND SHOES", {{{16, 28}}}}, {"LIGHTNING", {{{49, 63}}}}};
inline constexpr NamedPart kHugoParts[] = {{"SKIN AND BOOTS", {{{1, 15}}}}, {"HAIR", {{{35, 38}}}}, {"SHIRT AND KNEES", {{{16, 23}}}}, {"TROUSERS", {{{24, 31}}}},
                                           {"CHAIN AND WRISTS", {{{39, 47}}}}, {"POISON'S BLUE", {{{32, 34}, {48, 63}}}}};
inline constexpr NamedPart kIbukiParts[] = {{"SUIT", {{{32, 39}}}}, {"TROUSERS", {{{24, 26}, {48, 55}}}}, {"SKIN", {{{7, 15}, {27, 31}, {40, 47}}}}, {"HAIR", {{{1, 1}, {6, 6}}}},
                                            {"ARM AND LEG WRAPS", {{{16, 23}}}}, {"STRAPS", {{{56, 63}}}}};
inline constexpr NamedPart kElenaParts[] = {{"SKIN", {{{4, 15}, {23, 29}}}}, {"HAIR", {{{1, 3}, {17, 22}, {30, 31}}}}, {"OUTFIT", {{{32, 38}, {48, 54}, {63, 63}}}}, {"GOLD RINGS", {{{55, 58}}}},
                                            {"BLUE BANDS", {{{39, 42}, {47, 47}}}}, {"RED BANDS", {{{16, 16}, {43, 46}}}}, {"PURPLE BANDS", {{{59, 62}}}}};
inline constexpr NamedPart kOroParts[] = {{"SKIN", {{{16, 34}}}}, {"ROBE, TOP", {{{1, 8}}}}, {"ROBE, BOTTOM", {{{9, 15}}}}, {"ROPE BELT", {{{35, 41}}}}, {"EYES", {{{42, 45}}}}};
inline constexpr NamedPart kYangParts[] = {{"TUNIC", {{{2, 8}, {20, 25}}}}, {"TROUSERS", {{{30, 31}, {33, 39}}}}, {"SKIN", {{{9, 11}, {40, 47}}}}, {"HAIR", {{{17, 19}}}},
                                           {"BUTTONS", {{{16, 16}}}}, {"ARM GUARDS", {{{26, 29}}}}, {"SHOES", {{{1, 1}, {12, 15}}}}};
inline constexpr NamedPart kUrienParts[] = {{"SKIN", {{{1, 31}}}}, {"SKIN, LEFT SIDE", {{{16, 31}}}}, {"SKIN, RIGHT SIDE", {{{1, 15}}}}, {"HAIR", {{{32, 39}}}}, {"LOINCLOTH", {{{40, 63}}}}};
inline constexpr NamedPart kChunLiParts[] = {{"DRESS", {{{32, 40}}}}, {"DRESS TRIM", {{{41, 48}}}}, {"SKIN AND HAIR", {{{1, 9}}}}, {"TIGHTS", {{{16, 31}}}}, {"BOOTS AND RIBBONS", {{{10, 15}}}}};
inline constexpr NamedPart kMakotoParts[] = {{"GI", {{{16, 26}}}}, {"BELT", {{{27, 30}}}}, {"SKIN", {{{1, 11}}}}, {"HAIR", {{{12, 15}, {31, 32}}}}, {"SCARF", {{{33, 36}}}},
                                             {"SHIRT", {{{37, 40}}}}, {"EYES AND MOUTH", {{{41, 48}}}}};
inline constexpr NamedPart kQParts[] = {{"COAT", {{{1, 16}}}}, {"HAT", {{{42, 47}}}}, {"HAT BAND AND TIE", {{{29, 31}}}}, {"MASK AND GLOVES", {{{17, 25}}}}, {"TROUSERS", {{{32, 41}}}},
                                        {"EYES", {{{26, 28}}}}, {"NECK AND ANKLES", {{{48, 51}}}}};
inline constexpr NamedPart kTwelveParts[] = {{"BODY", {{{1, 15}}}}, {"LIGHT SIDE", {{{1, 9}}}}, {"DARK SIDE", {{{10, 15}}}}, {"COPY FLASH", {{{16, 63}}}}};
inline constexpr NamedPart kRemyParts[] = {{"JACKET", {{{16, 25}}}}, {"TROUSERS", {{{26, 31}}}}, {"SKIN", {{{1, 9}}}}, {"HAIR", {{{10, 15}}}}, {"SHOES AND BELT", {{{35, 41}}}},
                                           {"BUCKLES", {{{42, 47}}}}, {"EYES AND MOUTH", {{{32, 34}, {48, 50}}}}};

// Nothing for Gill, who has names of his own, and for the four in a gi.
constexpr std::span<const NamedPart> NamedParts(int fighter)
{
    switch (fighter) {
    case 1: return kAlexParts;
    case 3: return kYunParts;
    case 4: return kDudleyParts;
    case 5: return kNecroParts;
    case 6: return kHugoParts;
    case 7: return kIbukiParts;
    case 8: return kElenaParts;
    case 9: return kOroParts;
    case 10: return kYangParts;
    case 13: return kUrienParts;
    case 15: return kChunLiParts;
    case 16: return kMakotoParts;
    case 17: return kQParts;
    case 18: return kTwelveParts;
    case 19: return kRemyParts;
    default: return {};
    }
}

}  // namespace sf3tsoereborn::colours
