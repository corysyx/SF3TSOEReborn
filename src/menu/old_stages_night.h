// Elena's second place in 2nd Impact, the waterfall by night, as numbers only. Its pictures aren't on the disc, but nearly all of the near one is the same drawing as New
// Generation's waterfall, only in other colours, and those are all in the disc's 2nd Impact program. Which colours each square of 16 by 16 has was looked up in the arcade game's
// own map of the stage (32 bits a square: the picture's number, turned or not, and the row of colours); nothing else is from there.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace sf3tsoereborn::menu {

inline constexpr int kNightTop = 4, kNightLeft = 8;  // the first square of the lists below: 4 down, 8 across

// The row of New Generation's colours that each square of the near picture is drawn with: a to z for 0 to 25. '.': nothing there
inline constexpr std::array<std::string_view, 28> kNightFrom{
    "...........................................iii..",
    "......................................ffffffffff",
    "..i.i................................gffffffffff",
    "ffffffffff.........................g..gfffffffff",
    "ffffffffffg.......................ggggggffffffff",
    "fffffffffgg......................ggggggggggggggg",
    "ffffffffggggg...................gggggggggggggggg",
    "ggggggggggggggggg...............hhhgghhhhggggghh",
    "ggggggggggggggggggg............hhhhhhhhhhhhhhhhh",
    "hhgggghhhhggggggggggi.........hhhhhhhhhhhhhhhhhh",
    "hhhhhhhhhhhhgggggfggi.......iihhhhhhhhhhhhhhhhhh",
    "hhhhhhhhhhhhhhhhhfg.........iihhhhhhhhhhhhhhhhhh",
    "hhhhhhhhhhhhhhhhhff.............ihhhhhhhhhhhpppp",
    "hhhhhhhhhhhhhhhhhhhhh............hhhpphhhhhhppp.",
    "hhhhhhhhhhhhhhhhhhhhhh........hhhhhhpphhhhhhhppp",
    "hhhhhhhhhhhhhhh.h..hh.......hhhhhhhhhhhhhhhhhppo",
    "hihhhhhhhjjjjjj..............ihhhhppppphhhoooppo",
    "hhhhhii.jjjjjjj................ooohpppphppppppoo",
    "hmmmmm..jjjjjjj...............oohb.iioohhhbopooo",
    "ibmmmmmmnjjjjjj...............hi......oooopooooo",
    "iimmmmmmnjjjjjj........................ooopooooo",
    "iiimmmmmnjjjjjjjjjjjjjeeeeeeeee.........oopooooo",
    "iiiiikmmkkkkkkkkjkkjjjeeeeeeeeeeeee..joooooooooo",
    "iiiiiiiiikkkkkkkkkkjjjeeeeeeeeeeeee.kkoooooooooo",
    "bbbbbbbbbbbbbbrrrrrrrrrrrrrrrrrrrrrrrrrttttsssss",
    "bbbbbbbbbbbbbbrrrrbrrrrrrrrrrrrrrrrbrrrrrrrrbrss",
    "rrrbbbbbbbbbbbrrrrrrrrrrrrrrrrbrrrrrrrbrrrrrbbrr",
    "bbbbiiiiiiikkkkkkkkk................kkiikiiiiokk",
};
// And 2nd Impact's row, a to z and A to F for 0 to 31: the same place in it is the right colour. A digit: 2nd Impact has another drawing there, so it's one of the tables below.
// '.': nothing is there in 2nd Impact (a beam lies there by day)
inline constexpr std::array<std::string_view, 28> kNightTo{
    "...........................................ggg..",
    "......................................gggggggggg",
    "..g.g................................ggggggggggg",
    "gggggggggg.........................h..gggggggggg",
    "ggggggggggh.......................hhhhhhgggggggg",
    "ggggggggggh......................hhhhhhhhhhhhhhh",
    "gggggggghhhhh...................hhhhhhhhhhhhhhhh",
    "hhhhhhhhhhhhhhhhh...............iiiihiiiiiihhhii",
    "hhhhhhhhhhhhhhhhhhh............iiiiiiiiiiiiiiiii",
    "iihhhhiiiihhhhhhhhhhj.........iiiiiiiiiiiiiiiiii",
    "iiiiiiiiiiiihhhhhghhj.......jjiiiiiiiiiiiiiiiiii",
    "iiiiiiiiiiiiiiiiigh.........jjiiiiiiiiiiiiiiiiii",
    "iiiiiiiiiiiiiiiiigg.............jiiiiiiiiiiieeee",
    "iiiiiiiiiiiiiiiiiiiii............iiieeiiiiiieee.",
    "iiiiiiiiiiiiiiiiiiiiii........iiiiiieeiiiiiieeee",
    "iiiiiiiiiiiiiii.i..ii.......iiiiiiiiiiiiiiiieeed",
    "ijiiiiiii111111..............jiiiieeeeeiiidddeed",
    "iiiiijj.m111111................dddeeeeeieeeeeedd",
    "illlll..1111111...............dddj.jjdddddjeeddd",
    "jllllllln111111...............dj......ddddeedddd",
    "jjlllllln111111........................dddeddddd",
    "jjjllllln2222222222222..................ddeddddd",
    "jjj222kk22222222222222...............kdddddddddd",
    "22j222222222222222222m..............kkdddddddddd",
    "ccccccccbbbbbbaaaaaaaaaaaaaaaaaaaaaaaaabbbbfffff",
    "ccccccccbbbbbbaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaff",
    "ccccccccbbbbbbaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
    "33334jjjjjj5222222kk................kkkkkkkkkkkk",
};

// For what isn't the same drawing: for each place in New Generation's row one in 2nd Impact's rows (row * 64 + place) that's as bright among the colours of that part there
// as the other one is by day. 1 the elephant, 2 the ground, 3 to 5 the lower left corner, 6 the trees far away, 7 the cliffs. 0: the sky
struct NightTable {
    char what;
    uint8_t from;
    std::array<uint16_t, 64> to;
};
inline constexpr NightTable kNightTables[] = {
    {'1', 9, {
     0, 769, 770, 771, 772, 773, 774, 775, 776, 778, 780, 780, 780, 778, 821, 821, 784, 785, 786, 787, 788, 789, 790, 821, 792, 778, 780, 780, 796,
     797, 821, 799, 800, 801, 802, 803, 804, 805, 806, 807, 778, 780, 780, 780, 817, 819, 820, 778, 816, 817, 818, 818, 819, 831, 820, 821, 822,
     778, 780, 780, 819, 819, 830, 820}},
    {'2', 9, {
     0, 792, 793, 694, 661, 661, 796, 797, 798, 667, 778, 778, 780, 667, 798, 679, 784, 785, 786, 787, 793, 661, 797, 647, 680, 683, 778, 650, 795,
     796, 797, 799, 800, 792, 692, 692, 695, 795, 796, 797, 814, 683, 683, 778, 817, 819, 820, 778, 816, 817, 818, 818, 819, 831, 820, 679, 789,
     683, 778, 778, 819, 819, 830, 820}},
    {'2', 8, {
     0, 705, 689, 692, 793, 661, 796, 797, 679, 667, 778, 650, 780, 778, 683, 680, 737, 791, 792, 692, 794, 796, 797, 798, 680, 667, 683, 780, 780,
     778, 216, 216, 193, 194, 880, 881, 884, 696, 797, 742, 680, 667, 778, 778, 819, 819, 819, 819, 705, 791, 791, 659, 794, 795, 796, 797, 680,
     683, 778, 778, 819, 819, 819, 819}},
    {'2', 10, {
     0, 609, 641, 661, 796, 613, 798, 615, 778, 586, 601, 601, 627, 579, 659, 581, 609, 791, 792, 692, 794, 796, 797, 798, 680, 667, 683, 778, 793,
     661, 797, 614, 578, 792, 692, 692, 695, 795, 796, 797, 680, 683, 683, 778, 778, 683, 667, 680, 705, 791, 791, 659, 794, 795, 796, 797, 680,
     683, 778, 778, 633, 633, 633, 633}},
    {'3', 1, {
     0, 688, 689, 531, 197, 533, 279, 776, 757, 814, 683, 780, 683, 787, 798, 573, 688, 688, 688, 688, 688, 688, 688, 688, 688, 688, 688, 688, 819,
     755, 216, 545, 656, 826, 196, 531, 694, 198, 534, 279, 811, 688, 814, 798, 229, 231, 238, 207, 193, 688, 689, 826, 770, 836, 688, 534, 688,
     688, 688, 296, 206, 819, 818, 817}},
    {'4', 8, {
     0, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798,
     798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798, 798,
     798, 798, 798, 798, 798, 798, 798}},
    {'5', 10, {
     0, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780,
     780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780, 780,
     780, 780, 780, 780, 780, 780, 780}},
    {'6', 0, {
     0, 0, 995, 997, 980, 989, 0, 0, 978, 980, 990, 1003, 984, 0, 0, 0, 0, 0, 1021, 987, 980, 990, 982, 971, 984, 984, 1005, 990, 982, 971, 1005,
     0, 0, 0, 1022, 977, 980, 981, 982, 971, 991, 1005, 1005, 981, 990, 982, 971, 1005, 992, 992, 995, 980, 981, 0, 981, 971, 982, 984, 1005, 0,
     990, 982, 971, 1005}},
    {'6', 11, {
     0, 0, 0, 0, 980, 989, 0, 0, 997, 989, 990, 971, 984, 0, 0, 995, 0, 0, 1021, 987, 980, 990, 982, 971, 984, 984, 1005, 980, 1018, 971, 1005, 0,
     1018, 982, 984, 1005, 0, 0, 1018, 971, 984, 1005, 0, 996, 990, 982, 991, 1005, 0, 0, 0, 0, 0, 980, 982, 971, 991, 984, 1005, 0, 990, 982, 971,
     1005}},
    {'6', 16, {
     0, 1018, 982, 984, 1005, 0, 0, 1018, 971, 984, 990, 982, 991, 984, 0, 0, 0, 0, 992, 980, 989, 990, 982, 971, 984, 984, 1005, 980, 1018, 971,
     1005, 0, 0, 0, 1022, 977, 980, 981, 982, 971, 991, 1005, 1005, 996, 990, 982, 991, 1005, 1005, 1005, 984, 971, 982, 990, 997, 0, 0, 0, 0, 0,
     0, 0, 0, 0}},
    {'7', 0, {
     0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
     0, 0, 0, 0, 0, 0, 0, 998, 0, 972, 975, 0, 0, 0, 0, 0, 0}},
    {'7', 2, {
     0, 962, 962, 992, 994, 996, 996, 997, 997, 998, 999, 999, 972, 972, 975, 0, 997, 997, 997, 997, 997, 997, 997, 997, 997, 997, 997, 997, 997,
     997, 997, 997, 997, 997, 997, 997, 997, 997, 997, 997, 997, 997, 997, 997, 997, 997, 997, 997, 964, 993, 995, 995, 996, 969, 970, 999, 972,
     972, 975, 997, 997, 997, 997, 997}},
    {'7', 16, {
     0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 972, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
     0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
};

}  // namespace sf3tsoereborn::menu
