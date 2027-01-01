// What each old stage is made of, as numbers only: read from the tables in the player's own disc (docs/old-stages-places.json and
// docs/old-stages-places-new-generation.json), and what to do at the sides chosen by looking at each one.
#include "menu/old_stages_list.h"

#include <algorithm>
#include <iterator>

namespace sf3tsoereborn::menu {
namespace {

// Graffiti Alley
constexpr Box kFirstNewYorkAlleyBoxes[] = {
    {1, 94, 1, 512, 0, 512, 512, 0, 0, 0}, {1, 84, 2, 0, 0, 1024, 512, 0, 0, 512}, {0, 104, 3, 512, 0, 512, 256, 0, 512, 0},
};
constexpr Thing kFirstNewYorkAlleyThings[] = {
    {0, 104, 0, 7, 675, 399, 64, false, false, false}, {1, 90, 0, 17, 753, 426, 64, false, false, false},
    {1, 86, 0, 305, 913, 425, 92, true, false, false}, {1, 85, 0, 305, 321, 425, 92, false, false, false},
    {1, 83, 0, 12, 273, 456, 64, false, false, false}, {1, 83, 0, 5, 785, 448, 64, false, false, false},
    {1, 83, 0, 51, 513, 194, 64, false, false, false}, {1, 82, 0, 6, 609, 472, 64, false, false, false},
    {1, 80, 0, 29, 193, 464, 64, false, false, false}, {1, 80, 0, 166, 513, 448, 64, false, false, false},
    {1, 78, 0, 34, 209, 464, 64, false, false, false}, {1, 77, 0, 37, 183, 462, 64, false, false, false},
    {1, 22, 0, 11, 865, 496, 64, false, false, false}, {1, 22, 0, 10, 689, 496, 64, false, false, false},
    {1, 22, 0, 9, 369, 496, 64, false, false, false}, {1, 22, 0, 8, 513, 496, 64, false, false, false},
    {1, 20, 0, 257, 896, 480, 92, false, false, false},
};
constexpr ColourRows kFirstNewYorkAlleyColours[] = {
    {0x1ab988, 64, 28, 0x29c1e99fdcf8c20cull}, {0x1d3808, 92, 8, 0x100bffeed18465baull},
};

// Winter Street
constexpr Box kFirstNewYorkChristmasBoxes[] = {
    {0, 114, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 94, 2, 0, 0, 1024, 512, 0, 0, 512},
};
constexpr Thing kFirstNewYorkChristmasThings[] = {
    {1, 104, 0, 103, 513, 388, 64, false, true, false}, {1, 103, 0, 104, 513, 400, 64, false, true, false},
    {1, 102, 1, 79, 449, 397, 64, false, false, false}, {1, 102, 1, 77, 657, 398, 64, false, false, false},
    {1, 101, 0, 110, 399, 224, 64, false, true, false}, {1, 100, 0, 18, 261, 192, 64, false, true, false},
    {1, 100, 0, 108, 513, 416, 64, false, true, false}, {1, 100, 0, 107, 513, 432, 64, false, true, false},
    {1, 99, 0, 109, 327, 260, 64, false, true, false}, {1, 95, 0, 21, 529, 504, 64, false, true, false},
    {1, 93, 0, 36, 833, 400, 64, false, true, false}, {1, 93, 0, 35, 721, 400, 64, false, true, false},
    {1, 93, 0, 34, 625, 400, 64, false, true, false}, {1, 93, 0, 33, 353, 400, 64, false, true, false},
    {1, 93, 0, 32, 273, 400, 64, false, true, false}, {1, 93, 0, 31, 145, 400, 64, false, true, false},
    {1, 85, 1, 552, 698, 436, 88, false, false, false}, {1, 82, 1, 0, 193, 456, 64, false, false, false},
    {1, 80, 1, 570, 855, 464, 88, false, false, false}, {1, 79, 1, 214, 513, 448, 64, false, false, false},
    {1, 79, 1, 125, 625, 320, 64, false, false, false}, {1, 20, 1, 216, 513, 496, 64, false, false, false},
};
constexpr ColourRows kFirstNewYorkChristmasColours[] = {
    {0x1ad588, 64, 24, 0x83f0df0a15e76fbaull}, {0x1d4588, 88, 8, 0xf167bbb8fd2aa6f6ull},
};
constexpr Copy kFirstNewYorkChristmasCopies[] = {
    {1, 60, 61, 42, 240, 102, 61, kMirrored}, {1, 60, 61, 23, 412, 83, 61, kMirrored | kOver},
};

// Onsen Town
constexpr Box kFirstRyuVillageBoxes[] = {
    {1, 94, 1, 128, 0, 368, 512, 0, 128, 0}, {1, 94, 1, 624, 0, 272, 512, 0, 624, 0}, {1, 84, 2, 0, 0, 1024, 512, 0, 0, 512},
    {0, 104, 3, 192, 160, 320, 256, 1, 0, 0}, {1, 94, 1, 496, 256, 128, 256, 0, 496, 0}, {0, 104, 3, 512, 160, 256, 256, 1, 0, 256},
};
constexpr Thing kFirstRyuVillageThings[] = {
    {1, 77, 0, 114, 752, 320, 64, false, false, false}, {1, 76, 0, 50, 816, 390, 64, false, false, false},
    {1, 74, 0, 352, 769, 464, 99, false, false, false}, {1, 74, 0, 208, 225, 448, 99, false, false, false},
    {1, 20, 0, 112, 529, 493, 64, false, false, false},
};
constexpr ColourRows kFirstRyuVillageColours[] = {
    {0x1aed88, 64, 35, 0x12ace9f6bbb53b62ull}, {0x1d4408, 99, 3, 0xedb05045b07fffcfull},
};

// Onsen Resort
constexpr Box kFirstHotSpringBoxes[] = {
    {0, 94, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 84, 2, 0, 0, 1024, 512, 0, 0, 512}, {0, 104, 3, 0, 0, 512, 512, 1, 0, 0},
    {0, 104, 3, 512, 0, 512, 512, 1, 0, 512},
};
constexpr Thing kFirstHotSpringThings[] = {
    {1, 84, 1, 198, 496, 464, 90, false, false, false}, {1, 83, 1, 55, 385, 432, 64, false, false, false},
    {1, 83, 1, 0, 119, 432, 64, false, false, false}, {1, 83, 1, 218, 424, 376, 90, false, false, false},
    {1, 83, 1, 64, 225, 432, 64, false, false, false}, {1, 82, 1, 9, 129, 448, 64, false, false, false},
    {1, 80, 1, 216, 777, 415, 90, false, false, false}, {1, 80, 1, 46, 721, 416, 64, false, false, false},
    {1, 80, 1, 37, 529, 432, 64, false, false, false}, {1, 79, 1, 176, 280, 431, 90, false, false, false},
    {1, 78, 1, 180, 296, 448, 90, false, false, false}, {1, 77, 1, 190, 248, 453, 90, false, false, false},
    {1, 77, 1, 145, 368, 448, 90, false, false, false}, {1, 76, 1, 181, 401, 455, 90, false, false, false},
    {1, 76, 1, 217, 937, 415, 90, false, false, false}, {1, 75, 1, 208, 849, 432, 90, false, false, false},
    {1, 74, 1, 199, 786, 447, 90, false, false, false}, {1, 73, 1, 128, 561, 464, 90, false, false, false},
};
constexpr ColourRows kFirstHotSpringColours[] = {
    {0x1b1088, 64, 26, 0x396ebdb203e53a0dull}, {0x1d3508, 90, 6, 0x19afd758992e34e8ull},
};

// Tramway Stop
constexpr Box kFirstHongKongStreetBoxes[] = {
    {0, 104, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 94, 2, 0, 0, 1024, 512, 0, 0, 512}, {0, 114, 3, 0, 0, 512, 512, 1, 0, 0},
    {0, 114, 3, 512, 0, 512, 512, 1, 0, 512},
};
constexpr Thing kFirstHongKongStreetThings[] = {
    {0, 102, 0, 79, 737, 400, 64, false, false, false}, {1, 95, 0, 7, 625, 376, 64, false, false, false},
    {1, 93, 0, 6, 641, 448, 64, false, false, false}, {1, 93, 0, 8, 464, 208, 64, false, false, false},
    {1, 92, 0, 406, 232, 216, 85, false, false, false}, {1, 91, 0, 369, 729, 464, 85, false, false, false},
    {1, 90, 0, 53, 673, 464, 64, false, false, false}, {1, 87, 0, 222, 577, 448, 64, false, false, false},
    {1, 86, 0, 337, 524, 386, 85, false, false, false}, {1, 85, 0, 350, 609, 448, 85, false, false, false},
    {1, 84, 0, 223, 480, 448, 64, false, false, false}, {1, 81, 0, 2, 414, 443, 64, false, false, false},
    {1, 80, 0, 407, 417, 440, 85, false, false, false}, {1, 78, 0, 208, 384, 480, 64, false, false, false},
    {1, 77, 0, 358, 489, 464, 85, false, false, false}, {1, 77, 0, 332, 337, 465, 85, false, false, false},
    {1, 76, 0, 383, 273, 417, 85, false, false, false}, {1, 74, 0, 439, 713, 456, 85, false, false, false},
    {1, 74, 0, 433, 753, 449, 85, true, false, false}, {1, 74, 0, 428, 753, 428, 85, false, false, false},
    {1, 74, 0, 413, 697, 448, 85, false, false, false}, {1, 23, 0, 0, 853, 488, 64, false, false, false},
};
constexpr ColourRows kFirstHongKongStreetColours[] = {
    {0x1b2a88, 64, 21, 0xde123ef5caf24becull}, {0x1d3c08, 85, 9, 0xe535e3ff762e0111ull},
};

// Antique Shop
constexpr Box kFirstAntiqueShopBoxes[] = {
    {0, 114, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 104, 2, 0, 0, 1024, 512, 0, 0, 512},
};
constexpr Thing kFirstAntiqueShopThings[] = {
    {1, 103, 1, 13, 513, 384, 64, false, false, false}, {1, 96, 1, 8, 673, 416, 64, false, false, false},
    {1, 90, 1, 6, 752, 464, 64, false, false, false}, {1, 88, 1, 5, 289, 480, 64, false, false, false},
    {1, 87, 1, 890, 129, 364, 80, false, false, false}, {1, 87, 1, 926, 241, 376, 80, false, false, false},
    {1, 86, 1, 766, 273, 416, 64, false, false, false}, {1, 86, 1, 832, 553, 424, 80, false, false, false},
    {1, 84, 1, 321, 528, 463, 64, false, false, false}, {1, 84, 1, 0, 513, 336, 64, false, false, false},
    {1, 83, 1, 784, 497, 448, 80, false, false, false}, {1, 81, 1, 323, 513, 480, 64, false, false, false},
    {1, 23, 1, 320, 737, 488, 64, false, false, false}, {1, 20, 1, 2, 353, 491, 64, false, false, false},
};
constexpr ColourRows kFirstAntiqueShopColours[] = {
    {0x1b3f88, 64, 16, 0x818f6a9ae889fd1ull}, {0x1d4088, 80, 3, 0xa89997732ef3eeb9ull},
};
constexpr Copy kFirstAntiqueShopCopies[] = {
    {1, 60, 0, 69, 512, 129, 0, kMirrored | kOver},
};

// London at Night
constexpr Box kFirstLondonNightBoxes[] = {
    {1, 84, 2, 0, 256, 1024, 256, 0, 0, 512}, {0, 104, 3, 0, 80, 1024, 192, 0, 0, 768}, {0, 104, 3, 256, 272, 512, 64, 0, 0, 960},
    {0, 104, 3, 256, 336, 512, 64, 0, 512, 960},
};
constexpr Thing kFirstLondonNightThings[] = {
    {1, 102, 0, 54, 833, 304, 64, false, false, false}, {1, 102, 0, 31, 673, 304, 64, false, false, false},
    {1, 102, 0, 69, 721, 304, 64, false, false, false}, {0, 90, 0, 66, 480, 352, 64, false, false, false},
    {1, 80, 0, 3, 161, 288, 64, false, false, false}, {1, 80, 0, 2, 257, 288, 64, false, false, false},
    {1, 80, 0, 67, 367, 288, 64, false, false, false}, {1, 79, 0, 26, 353, 464, 64, false, false, false},
    {1, 79, 0, 64, 256, 464, 64, false, false, false}, {1, 78, 0, 11, 240, 352, 64, false, false, false},
    {1, 78, 0, 65, 769, 464, 64, false, false, false}, {1, 78, 0, 27, 704, 384, 64, false, false, false},
    {1, 78, 0, 18, 592, 463, 64, false, false, false}, {1, 78, 0, 14, 577, 376, 64, false, false, false},
    {1, 78, 0, 17, 481, 463, 64, false, false, false},
};
constexpr ColourRows kFirstLondonNightColours[] = {
    {0x1b4f88, 64, 25, 0x3a440f7f1d83d85full}, {0x1d2f08, 89, 5, 0xdb1e32d8d2c415aull},
};

// London at Dusk
constexpr Box kFirstLondonDuskBoxes[] = {
    {0, 104, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 84, 2, 0, 0, 1024, 512, 0, 0, 512},
};
constexpr Thing kFirstLondonDuskThings[] = {
    {1, 102, 0, 7, 833, 352, 64, false, false, false}, {1, 102, 0, 28, 673, 352, 64, false, false, false},
    {1, 102, 0, 4, 625, 352, 64, false, false, false}, {1, 102, 0, 68, 721, 352, 64, false, false, false},
    {1, 100, 0, 159, 737, 352, 88, false, false, false}, {0, 90, 0, 66, 480, 352, 64, false, false, false},
    {1, 80, 0, 25, 385, 432, 64, false, false, false}, {1, 80, 0, 3, 161, 288, 64, false, false, false},
    {1, 80, 0, 2, 257, 288, 64, false, false, false}, {1, 80, 0, 67, 367, 288, 64, false, false, false},
    {1, 79, 0, 64, 256, 464, 64, false, false, false}, {1, 78, 0, 65, 769, 464, 64, false, false, false},
    {1, 78, 0, 27, 704, 384, 64, false, false, false}, {1, 78, 0, 18, 592, 463, 64, false, false, false},
    {1, 78, 0, 11, 240, 352, 64, false, false, false}, {1, 78, 0, 156, 399, 444, 88, false, false, false},
    {1, 78, 0, 14, 577, 376, 64, false, false, false}, {1, 78, 0, 17, 481, 463, 64, false, false, false},
    {1, 77, 0, 155, 497, 456, 88, false, false, false}, {1, 76, 0, 98, 721, 416, 88, false, false, false},
    {1, 76, 0, 160, 737, 464, 88, false, false, false}, {1, 75, 0, 173, 673, 465, 88, false, false, false},
};
constexpr ColourRows kFirstLondonDuskColours[] = {
    {0x1b6888, 64, 24, 0x75cdb3aa8f9afbb1ull}, {0x1d3188, 88, 7, 0x473861f71d3140c5ull},
};

// Laboratory
constexpr Box kFirstLaboratoryBoxes[] = {
    {0, 94, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 84, 2, 0, 0, 1024, 512, 0, 0, 512}, {0, 104, 3, 0, 0, 512, 512, 1, 0, 0},
    {0, 104, 3, 512, 0, 512, 512, 1, 0, 512},
};
constexpr Thing kFirstLaboratoryThings[] = {
    {1, 80, 0, 241, 225, 448, 64, false, false, false}, {1, 79, 0, 304, 365, 366, 89, false, false, false},
    {1, 76, 0, 135, 529, 344, 64, false, false, false}, {1, 76, 0, 135, 500, 344, 64, false, false, false},
    {1, 76, 0, 135, 473, 344, 64, false, false, false}, {1, 75, 0, 306, 305, 464, 89, false, false, false},
    {1, 75, 0, 334, 369, 365, 89, false, false, false}, {1, 75, 0, 314, 353, 287, 89, false, false, false},
    {1, 75, 0, 305, 289, 256, 89, false, false, false}, {1, 75, 0, 20, 54, 367, 64, false, false, false},
    {1, 75, 0, 14, 909, 411, 64, false, false, false}, {1, 75, 0, 100, 373, 408, 64, false, false, false},
    {1, 75, 0, 100, 361, 408, 64, false, false, false}, {1, 75, 0, 9, 97, 405, 64, false, false, false},
    {1, 75, 0, 8, 97, 405, 64, false, false, false}, {1, 75, 0, 71, 641, 464, 64, false, false, false},
    {1, 75, 0, 56, 776, 368, 64, false, false, false}, {1, 75, 0, 42, 684, 389, 64, false, false, false},
    {1, 75, 0, 27, 664, 376, 64, false, false, false}, {1, 75, 0, 106, 873, 400, 64, false, false, false},
    {1, 75, 0, 94, 513, 408, 64, false, false, false}, {1, 75, 0, 100, 387, 408, 64, false, false, false},
    {1, 75, 0, 112, 582, 389, 64, false, false, false}, {1, 75, 0, 11, 553, 360, 64, false, false, false},
    {1, 75, 0, 10, 505, 320, 64, false, false, false}, {1, 74, 0, 387, 254, 382, 89, false, false, false},
    {1, 74, 0, 347, 258, 382, 89, false, false, false}, {1, 74, 0, 392, 253, 377, 89, false, false, false},
    {1, 74, 0, 387, 254, 382, 89, false, false, false}, {1, 74, 0, 366, 464, 435, 89, false, false, false},
    {1, 70, 0, 242, 384, 464, 64, false, false, false}, {1, 70, 0, 83, 433, 394, 64, false, false, false},
    {1, 2, 0, 158, 881, 496, 64, false, false, false}, {1, 2, 0, 240, 169, 496, 64, false, false, false},
};
constexpr ColourRows kFirstLaboratoryColours[] = {
    {0x1b8088, 64, 25, 0x2c5348dc7f779aa2ull}, {0x1d2708, 89, 5, 0xa406a773baad9fd0ull},
};

// Oktoberfest
constexpr Box kFirstBeerFairBoxes[] = {
    {0, 94, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 84, 2, 0, 0, 1024, 512, 0, 0, 512}, {0, 104, 3, 0, 0, 512, 512, 1, 0, 0},
    {0, 104, 3, 512, 0, 512, 512, 1, 0, 512},
};
constexpr Thing kFirstBeerFairThings[] = {
    {1, 90, 0, 198, 609, 488, 64, false, false, false}, {1, 86, 0, 207, 609, 431, 64, false, false, false},
    {1, 85, 0, 203, 513, 442, 64, false, false, false}, {1, 83, 0, 221, 607, 407, 64, false, false, false},
    {1, 82, 0, 197, 513, 368, 64, false, false, false}, {1, 80, 0, 206, 224, 450, 64, false, false, false},
    {1, 80, 0, 320, 714, 439, 64, false, false, false}, {1, 78, 0, 321, 561, 415, 64, false, false, false},
    {1, 76, 0, 20, 208, 450, 100, false, false, false}, {1, 76, 0, 120, 146, 450, 100, false, false, false},
    {1, 76, 0, 147, 465, 434, 100, false, false, false}, {1, 75, 0, 65, 400, 446, 100, false, false, false},
    {1, 75, 0, 9, 529, 446, 100, false, false, false}, {1, 75, 0, 90, 296, 446, 100, false, false, false},
    {1, 75, 0, 126, 457, 446, 100, false, false, false}, {1, 74, 0, 48, 320, 456, 100, false, false, false},
    {1, 74, 0, 0, 513, 456, 100, false, false, false}, {1, 74, 0, 201, 868, 460, 64, false, false, false},
    {1, 74, 0, 322, 667, 450, 64, false, false, false}, {1, 73, 0, 202, 449, 456, 64, false, false, false},
    {1, 20, 0, 199, 209, 500, 64, false, false, false}, {1, 19, 0, 323, 687, 487, 64, false, false, false},
};
constexpr ColourRows kFirstBeerFairColours[] = {
    {0x1b9f88, 64, 36, 0x55f523512fc96acdull}, {0x1d2188, 100, 11, 0xccb492e76dfeae8full},
};
constexpr Copy kFirstBeerFairCopies[] = {
    {1, 558, 417, 5, 17, 553, 417, 0}, {1, 60, 60, 37, 340, 0, 0, kClear}, {1, 60, 430, 37, 40, 97, 430, kMirrored | kOver},
    {1, 60, 376, 24, 24, 140, 374, kOver}, {1, 84, 376, 13, 24, 140, 374, kMirrored | kOver}, {1, 60, 352, 24, 24, 140, 374, kMirrored | kOver},
    {1, 84, 352, 13, 24, 140, 374, kOver}, {1, 60, 328, 24, 24, 140, 374, kOver}, {1, 84, 328, 13, 24, 140, 374, kMirrored | kOver},
    {1, 60, 304, 24, 24, 140, 374, kMirrored | kOver}, {1, 84, 304, 13, 24, 140, 374, kOver}, {1, 60, 262, 37, 54, 224, 262, kOver},
    {1, 116, 369, 12, 28, 140, 370, 0},
};

// Oktoberfest, Closed
constexpr Box kFirstBeerFairClosedBoxes[] = {
    {0, 94, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 84, 2, 0, 0, 1024, 512, 0, 0, 512}, {0, 104, 3, 0, 0, 512, 512, 1, 0, 0},
    {0, 104, 3, 512, 0, 512, 512, 1, 0, 512},
};
constexpr Thing kFirstBeerFairClosedThings[] = {
    {1, 90, 0, 198, 609, 488, 64, false, false, false}, {1, 86, 0, 207, 609, 431, 64, false, false, false},
    {1, 83, 0, 221, 607, 407, 64, false, false, false}, {1, 83, 0, 229, 513, 288, 64, false, false, false},
    {1, 80, 0, 206, 224, 450, 64, false, false, false}, {1, 80, 0, 320, 714, 439, 64, false, false, false},
    {1, 80, 0, 200, 337, 431, 64, false, false, false}, {1, 78, 0, 321, 561, 415, 64, false, false, false},
    {1, 74, 0, 201, 868, 460, 64, false, false, false}, {1, 74, 0, 322, 667, 450, 64, false, false, false},
    {1, 73, 0, 40, 689, 456, 100, false, false, false}, {1, 19, 0, 323, 687, 487, 64, false, false, false},
};
constexpr ColourRows kFirstBeerFairClosedColours[] = {
    {0x1b9f88, 64, 36, 0x55f523512fc96acdull}, {0x1d2188, 100, 11, 0xccb492e76dfeae8full},
};
// The disc's picture has a plain lilac patch right of the stairs' foot, and what covers it leaves one line of it: 560, 421 to 431.
constexpr Copy kFirstBeerFairClosedCopies[] = {
    {1, 558, 417, 5, 17, 553, 417, 0}, {1, 60, 60, 37, 340, 0, 0, kClear}, {1, 60, 430, 37, 40, 97, 430, kMirrored | kOver},
    {1, 60, 376, 24, 24, 140, 374, kOver}, {1, 84, 376, 13, 24, 140, 374, kMirrored | kOver}, {1, 60, 352, 24, 24, 140, 374, kMirrored | kOver},
    {1, 84, 352, 13, 24, 140, 374, kOver}, {1, 60, 328, 24, 24, 140, 374, kOver}, {1, 84, 328, 13, 24, 140, 374, kMirrored | kOver},
    {1, 60, 304, 24, 24, 140, 374, kMirrored | kOver}, {1, 84, 304, 13, 24, 140, 374, kOver}, {1, 60, 262, 37, 54, 224, 262, kOver},
    {1, 116, 369, 12, 28, 140, 370, 0}, {1, 560, 421, 1, 11, 559, 421, kOver},
};

// Ninja Village by Day
constexpr Box kFirstNinjaVillageDayBoxes[] = {
    {0, 94, 1, 352, 288, 96, 112, 1, 672, 0}, {1, 84, 2, 352, 192, 96, 160, 1, 672, 112}, {1, 84, 2, 240, 352, 208, 64, 0, 0, 720},
    {1, 84, 2, 96, 416, 352, 96, 0, 288, 656}, {1, 84, 2, 448, 16, 288, 496, 1, 0, 528}, {1, 84, 2, 736, 16, 96, 384, 1, 288, 528},
    {1, 84, 2, 736, 448, 96, 64, 1, 288, 960}, {1, 84, 2, 832, 16, 96, 496, 1, 384, 528}, {0, 104, 3, 176, 112, 672, 288, 1, 0, 0},
    {0, 94, 1, 128, 80, 192, 320, 0, 192, 336}, {0, 94, 1, 320, 240, 32, 160, 0, 800, 336}, {1, 84, 2, 96, 16, 256, 336, 0, 0, 0},
    {1, 84, 2, 352, 16, 96, 176, 0, 832, 336}, {1, 84, 2, 736, 400, 96, 48, 1, 512, 288}, {1, 84, 2, 96, 352, 144, 64, 0, 0, 656},
};
constexpr Thing kFirstNinjaVillageDayThings[] = {
    {0, 88, 1, 0, 305, 400, 64, false, false, false}, {1, 82, 1, 80, 641, 336, 64, false, false, false},
    {1, 73, 1, 1, 289, 416, 64, false, false, false}, {1, 71, 0, 6, 513, 461, 81, false, false, false},
    {1, 70, 0, 172, 497, 190, 81, false, false, false}, {1, 70, 0, 41, 481, 461, 81, false, false, false},
    {1, 70, 0, 13, 321, 460, 81, false, false, false}, {1, 18, 1, 48, 738, 496, 64, false, false, false},
};
constexpr ColourRows kFirstNinjaVillageDayColours[] = {
    {0x1be588, 64, 17, 0xdaa8f3f726dbe038ull}, {0x1d4988, 81, 17, 0x9ec34fcf1bde60f0ull},
};
constexpr Copy kFirstNinjaVillageDayCopies[] = {
    {1, 66, 352, 30, 50, 96, 397, kOver},
};

// Ninja Village at Dusk
constexpr Box kFirstNinjaVillageDuskBoxes[] = {
    {0, 94, 1, 352, 288, 96, 112, 1, 672, 0}, {1, 84, 2, 352, 192, 96, 160, 1, 672, 112}, {1, 84, 2, 240, 352, 208, 64, 0, 0, 720},
    {1, 84, 2, 96, 416, 352, 96, 0, 288, 656}, {1, 84, 2, 448, 16, 288, 496, 1, 0, 528}, {1, 84, 2, 736, 16, 96, 384, 1, 288, 528},
    {1, 84, 2, 736, 448, 96, 64, 1, 288, 960}, {1, 84, 2, 832, 16, 96, 496, 1, 384, 528}, {0, 104, 3, 176, 112, 672, 288, 1, 0, 0},
    {0, 94, 1, 128, 80, 192, 320, 0, 192, 336}, {0, 94, 1, 320, 240, 32, 160, 0, 800, 336}, {1, 84, 2, 96, 16, 256, 336, 0, 0, 0},
    {1, 84, 2, 352, 16, 96, 176, 0, 832, 336}, {1, 84, 2, 736, 400, 96, 48, 1, 512, 288}, {1, 84, 2, 96, 352, 144, 64, 0, 0, 656},
};
constexpr Thing kFirstNinjaVillageDuskThings[] = {
    {0, 102, 1, 62, 241, 228, 64, false, false, false}, {0, 102, 1, 60, 201, 220, 64, false, false, false},
    {0, 100, 1, 63, 289, 272, 64, false, false, false}, {0, 88, 1, 0, 305, 400, 64, false, false, false},
    {1, 82, 1, 80, 641, 336, 64, false, false, false}, {1, 73, 1, 1, 289, 416, 64, false, false, false},
    {1, 71, 0, 118, 513, 461, 81, false, false, false}, {1, 70, 0, 134, 321, 460, 81, false, false, false},
    {1, 18, 1, 48, 738, 496, 64, false, false, false},
};
constexpr ColourRows kFirstNinjaVillageDuskColours[] = {
    {0x1bc388, 64, 17, 0x7a67ac8551e6bb83ull}, {0x1d5208, 81, 17, 0xde56eb41a13e8ddaull},
};
constexpr Copy kFirstNinjaVillageDuskCopies[] = {
    {1, 66, 352, 30, 50, 96, 397, kOver},
};

// Ninja Village at Night
constexpr Box kFirstNinjaVillageNightBoxes[] = {
    {0, 94, 1, 352, 288, 96, 112, 1, 672, 0}, {1, 84, 2, 352, 192, 96, 160, 1, 672, 112}, {1, 84, 2, 240, 352, 208, 64, 0, 0, 720},
    {1, 84, 2, 96, 416, 352, 96, 0, 288, 656}, {1, 84, 2, 448, 16, 288, 496, 1, 0, 528}, {1, 84, 2, 736, 16, 96, 384, 1, 288, 528},
    {1, 84, 2, 736, 448, 96, 64, 1, 288, 960}, {1, 84, 2, 832, 16, 96, 496, 1, 384, 528}, {0, 104, 3, 176, 112, 672, 288, 1, 0, 0},
    {0, 94, 1, 128, 80, 192, 320, 0, 192, 336}, {0, 94, 1, 320, 240, 32, 160, 0, 800, 336}, {1, 84, 2, 96, 16, 256, 336, 0, 0, 0},
    {1, 84, 2, 352, 16, 96, 176, 0, 832, 336}, {1, 84, 2, 736, 400, 96, 48, 1, 512, 288}, {1, 84, 2, 96, 352, 144, 64, 0, 0, 656},
};
constexpr Thing kFirstNinjaVillageNightThings[] = {
    {0, 102, 1, 60, 201, 220, 64, false, false, false}, {0, 102, 1, 62, 241, 228, 64, false, false, false},
    {0, 100, 1, 63, 289, 272, 64, false, false, false}, {0, 88, 1, 0, 305, 400, 64, false, false, false},
    {1, 82, 1, 80, 641, 336, 64, false, false, false}, {1, 73, 1, 1, 289, 416, 64, false, false, false},
    {1, 18, 1, 48, 738, 496, 64, false, false, false},
};
constexpr ColourRows kFirstNinjaVillageNightColours[] = {
    {0x1bd488, 64, 17, 0x96c9788f6e96ca5bull}, {0x1d5a88, 81, 17, 0x10c26791d2f32572ull},
};
constexpr Copy kFirstNinjaVillageNightCopies[] = {
    {1, 66, 352, 30, 50, 96, 397, kOver},
};

// Battle Arena by Day
constexpr Box kFirstHangingBridgeBoxes[] = {
    {0, 94, 1, 0, 0, 1024, 352, 0, 0, 0}, {0, 94, 1, 0, 352, 1024, 64, 0, 0, 352}, {0, 94, 1, 0, 416, 1024, 96, 0, 0, 416},
};
constexpr Thing kFirstHangingBridgeThings[] = {
    {0, 100, 0, 5, 509, 432, 64, false, false, false}, {0, 81, 0, 256, 257, 400, 87, false, false, false},
    {0, 79, 0, 1, 657, 512, 64, false, false, false}, {1, 78, 0, 17, 273, 768, 64, false, false, false},
    {1, 78, 0, 16, 273, 512, 64, false, false, false}, {1, 78, 0, 15, 305, 512, 64, false, false, false},
    {1, 78, 0, 4, 753, 768, 64, false, false, false}, {1, 78, 0, 3, 753, 512, 64, false, false, false},
    {1, 78, 0, 2, 721, 512, 64, false, false, false}, {1, 77, 0, 124, 305, 448, 64, false, false, false},
    {1, 77, 0, 112, 721, 448, 64, false, false, false}, {1, 76, 0, 0, 513, 472, 64, false, false, false},
    {1, 67, 0, 184, 657, 464, 87, false, false, false}, {1, 20, 0, 137, 273, 416, 64, false, false, false},
    {1, 20, 0, 136, 753, 416, 64, false, false, false}, {1, 20, 0, 42, 241, 480, 64, false, false, false},
    {1, 20, 0, 18, 785, 480, 64, false, false, false}, {1, 10, 0, 232, 678, 417, 87, false, false, false},
};
constexpr ColourRows kFirstHangingBridgeColours[] = {
    {0x1bf688, 64, 23, 0x10f4ea8325ff295full}, {0x1d2988, 87, 4, 0xdf57a08ef2e583abull},
};
constexpr Copy kFirstHangingBridgeCopies[] = {
    {1, 105, 376, 24, 26, 157, 376, 0}, {1, 81, 376, 24, 26, 157, 376, 0}, {1, 66, 376, 15, 26, 157, 376, 0},
    {1, 66, 400, 63, 112, 129, 400, kMirrored}, {1, 126, 371, 3, 42, 147, 342, kOver}, {1, 123, 375, 3, 42, 144, 346, kOver},
    {1, 120, 379, 3, 42, 141, 350, kOver}, {1, 117, 383, 3, 42, 138, 354, kOver}, {1, 114, 387, 3, 42, 135, 358, kOver},
    {1, 111, 391, 3, 42, 132, 362, kOver}, {1, 108, 395, 3, 42, 129, 366, kOver}, {1, 105, 400, 3, 42, 147, 342, kOver},
    {1, 102, 404, 3, 42, 144, 346, kOver}, {1, 99, 408, 3, 42, 141, 350, kOver}, {1, 96, 412, 3, 40, 138, 354, kOver},
    {1, 93, 416, 3, 36, 135, 358, kOver}, {1, 90, 420, 3, 32, 132, 362, kOver}, {1, 87, 424, 3, 28, 129, 366, kOver},
    {1, 84, 429, 3, 23, 147, 342, kOver}, {1, 81, 433, 3, 19, 144, 346, kOver}, {1, 78, 437, 3, 15, 141, 350, kOver},
    {1, 75, 441, 3, 11, 138, 354, kOver}, {1, 72, 445, 3, 7, 135, 358, kOver}, {1, 69, 449, 3, 3, 132, 362, kOver},
    {1, 897, 376, 24, 26, 845, 376, 0}, {1, 921, 376, 24, 26, 845, 376, 0}, {1, 945, 376, 15, 26, 854, 376, 0},
    {1, 897, 400, 63, 112, 834, 400, kMirrored}, {1, 897, 371, 3, 42, 876, 342, kOver}, {1, 900, 375, 3, 42, 879, 346, kOver},
    {1, 903, 379, 3, 42, 882, 350, kOver}, {1, 906, 383, 3, 42, 885, 354, kOver}, {1, 909, 387, 3, 42, 888, 358, kOver},
    {1, 912, 391, 3, 42, 891, 362, kOver}, {1, 915, 395, 3, 42, 894, 366, kOver}, {1, 918, 400, 3, 42, 876, 342, kOver},
    {1, 921, 404, 3, 42, 879, 346, kOver}, {1, 924, 408, 3, 42, 882, 350, kOver}, {1, 927, 412, 3, 40, 885, 354, kOver},
    {1, 930, 416, 3, 36, 888, 358, kOver}, {1, 933, 420, 3, 32, 891, 362, kOver}, {1, 936, 424, 3, 28, 894, 366, kOver},
    {1, 939, 429, 3, 23, 876, 342, kOver}, {1, 942, 433, 3, 19, 879, 346, kOver}, {1, 945, 437, 3, 15, 882, 350, kOver},
    {1, 948, 441, 3, 11, 885, 354, kOver}, {1, 951, 445, 3, 7, 888, 358, kOver}, {1, 954, 449, 3, 3, 891, 362, kOver},
};

// Waterfall
constexpr Box kFirstWaterfallBoxes[] = {
    {0, 94, 1, 128, 0, 256, 512, 0, 768, 0}, {0, 94, 1, 384, 0, 304, 352, 1, 0, 0}, {0, 94, 1, 688, 0, 208, 512, 1, 304, 0},
    {1, 84, 2, 128, 64, 256, 384, 0, 768, 512}, {1, 84, 2, 384, 64, 512, 384, 1, 0, 512}, {0, 94, 1, 384, 352, 304, 160, 0, 0, 0},
    {1, 84, 2, 128, 448, 256, 64, 0, 768, 960}, {1, 84, 2, 384, 448, 512, 64, 1, 0, 960},
};
constexpr Thing kFirstWaterfallThings[] = {
    {0, 93, 1, 1, 536, 320, 64, false, false, false}, {0, 86, 1, 96, 385, 416, 64, false, false, false},
    {1, 82, 1, 98, 560, 450, 64, false, false, false}, {1, 81, 1, 121, 688, 448, 64, false, false, false},
    {1, 81, 1, 97, 481, 432, 64, false, false, false}, {1, 81, 1, 162, 328, 424, 96, false, false, false},
    {1, 81, 1, 464, 705, 463, 96, false, false, false}, {1, 81, 1, 161, 390, 329, 96, false, false, false},
    {1, 80, 1, 352, 719, 468, 96, false, false, false}, {1, 80, 1, 160, 266, 423, 96, false, false, false},
    {1, 72, 1, 163, 273, 432, 96, false, false, false}, {1, 71, 1, 292, 353, 456, 96, false, false, false},
};
constexpr ColourRows kFirstWaterfallColours[] = {
    {0x1c0d88, 64, 32, 0xa4d256e464bd7a79ull}, {0x1d2b88, 96, 7, 0x2fc7abe8e841ff5dull},
};
constexpr Copy kFirstWaterfallCopies[] = {
    {1, 98, 295, 60, 110, 184, 317, kOver | kOval}, {1, 70, 345, 60, 90, 184, 340, kMirrored | kOver | kOval},
    {1, 66, 407, 112, 62, 840, 410, kOver | kOval}, {1, 73, 282, 110, 60, 245, 222, kOver | kOval}, {1, 73, 270, 70, 44, 295, 240, kOver | kOval},
    {1, 866, 335, 60, 90, 184, 340, kOver | kOval},
};

// Hermit's Grotto
constexpr Box kFirstHermitCaveBoxes[] = {
    {0, 94, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 84, 2, 0, 0, 1024, 512, 0, 0, 512}, {0, 104, 3, 0, 0, 512, 512, 1, 0, 0},
    {0, 104, 3, 512, 0, 512, 512, 1, 0, 512},
};
constexpr Thing kFirstHermitCaveThings[] = {
    {0, 95, 0, 58, 353, 336, 64, false, false, false}, {0, 95, 0, 49, 321, 336, 64, false, false, false},
    {0, 95, 0, 40, 225, 320, 64, false, false, false}, {1, 90, 0, 79, 721, 416, 64, false, false, false},
    {1, 86, 0, 357, 673, 398, 88, false, false, false}, {1, 83, 0, 68, 841, 352, 64, false, false, false},
    {1, 81, 0, 14, 801, 400, 64, false, false, false}, {1, 80, 0, 427, 568, 224, 88, false, false, false},
    {1, 80, 0, 28, 793, 336, 64, false, false, false}, {1, 79, 0, 424, 536, 199, 88, false, false, false},
    {1, 79, 0, 424, 503, 175, 88, false, false, false}, {1, 79, 0, 424, 397, 192, 88, false, false, false},
    {1, 79, 0, 81, 257, 459, 64, false, false, false}, {1, 79, 0, 0, 817, 400, 64, false, false, false},
    {1, 79, 0, 313, 417, 400, 88, false, false, false}, {1, 77, 0, 314, 465, 408, 88, false, false, false},
    {1, 76, 0, 343, 473, 424, 88, false, false, false}, {1, 75, 0, 320, 494, 431, 88, false, false, false},
    {1, 75, 0, 296, 412, 432, 88, false, false, false}, {1, 74, 0, 377, 701, 456, 88, false, false, false},
    {1, 74, 0, 67, 657, 384, 64, false, false, false},
};
constexpr ColourRows kFirstHermitCaveColours[] = {
    {0x1c2d88, 64, 24, 0x7e4ddee9fe3e8f28ull}, {0x1d4208, 88, 4, 0xd93efe0048cb551eull},
};
constexpr Copy kFirstHermitCaveCopies[] = {
    {1, 896, 60, 3, 392, 893, 60, kMirrored | kOver}, {1, 899, 60, 3, 392, 893, 60, kOver}, {1, 902, 60, 3, 392, 893, 60, kMirrored | kOver},
    {1, 905, 60, 3, 392, 893, 60, kOver}, {1, 908, 60, 3, 392, 893, 60, kMirrored | kOver}, {1, 911, 60, 3, 392, 893, 60, kOver},
    {1, 914, 60, 3, 392, 893, 60, kMirrored | kOver}, {1, 917, 60, 3, 392, 893, 60, kOver}, {1, 920, 60, 3, 392, 893, 60, kMirrored | kOver},
    {1, 923, 60, 3, 392, 893, 60, kOver}, {1, 926, 60, 3, 392, 893, 60, kMirrored | kOver}, {1, 929, 60, 3, 392, 893, 60, kOver},
    {1, 932, 60, 3, 392, 893, 60, kMirrored | kOver}, {1, 935, 60, 3, 392, 893, 60, kOver}, {1, 938, 60, 3, 392, 893, 60, kMirrored | kOver},
    {1, 941, 60, 3, 392, 893, 60, kOver}, {1, 944, 60, 3, 392, 893, 60, kMirrored | kOver}, {1, 947, 60, 3, 392, 893, 60, kOver},
    {1, 950, 60, 3, 392, 893, 60, kMirrored | kOver}, {1, 953, 60, 3, 392, 893, 60, kOver}, {1, 956, 60, 3, 392, 893, 60, kMirrored | kOver},
    {1, 959, 60, 1, 392, 893, 60, kOver}, {1, 884, 316, 60, 64, 728, 252, kMirrored | kOver}, {1, 882, 375, 64, 80, 728, 236, kOver | kOval},
    {1, 887, 236, 132, 92, 62, 236, kOver | kOval}, {1, 908, 318, 90, 78, 83, 318, kOver}, {1, 913, 394, 80, 53, 88, 394, kOver},
};

// Secret Society HQ
constexpr Box kFirstBurningRuinsBoxes[] = {
    {1, 84, 2, 0, 448, 1024, 64, 0, 0, 960}, {0, 94, 1, 0, 0, 1024, 256, 0, 0, 0}, {0, 94, 1, 0, 256, 1024, 112, 0, 0, 384},
};
constexpr Thing kFirstBurningRuinsThings[] = {
    {1, 94, 0, 69, 97, 320, 64, false, false, false}, {1, 92, 0, 147, 481, 256, 64, false, false, false},
    {1, 85, 0, 56, 673, 352, 64, false, false, false}, {1, 84, 1, 73, 673, 400, 64, false, false, false},
    {1, 84, 1, 64, 545, 432, 64, false, false, false}, {1, 84, 1, 18, 481, 448, 64, false, false, false},
    {1, 84, 1, 9, 417, 448, 64, false, false, false}, {1, 84, 1, 0, 289, 416, 64, false, false, false},
    {1, 83, 0, 109, 769, 448, 64, false, false, false}, {1, 83, 0, 106, 257, 448, 64, false, false, false},
    {1, 83, 0, 108, 513, 448, 64, false, false, false}, {1, 83, 0, 107, 513, 448, 64, false, false, false},
    {1, 82, 0, 150, 191, 240, 64, false, false, false}, {1, 82, 0, 146, 705, 256, 64, false, false, false},
    {1, 82, 0, 78, 785, 432, 64, false, false, false}, {1, 82, 0, 145, 529, 433, 64, false, false, false},
    {1, 82, 0, 36, 417, 416, 64, false, false, false}, {1, 81, 0, 149, 369, 224, 64, false, false, false},
    {1, 81, 0, 148, 225, 432, 64, false, false, false}, {1, 80, 0, 144, 593, 432, 64, false, false, false},
    {1, 80, 0, 14, 305, 432, 64, false, false, false}, {1, 80, 0, 151, 183, 432, 64, false, false, false},
    {1, 79, 0, 65, 433, 416, 64, false, false, false}, {1, 78, 0, 60, 569, 360, 64, false, false, false},
    {1, 78, 0, 50, 257, 352, 64, false, false, false}, {1, 78, 0, 46, 209, 304, 64, false, false, false},
};
constexpr ColourRows kFirstBurningRuinsColours[] = {
    {0x1a8188, 64, 25, 0x2d4af5fef963d990ull},
};

// New York Rooftop
constexpr Box kSecondNewYorkRoofBoxes[] = {
    {0, 94, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 84, 2, 0, 0, 1024, 512, 0, 0, 512},
};
constexpr Thing kSecondNewYorkRoofThings[] = {
    {1, 86, 0, 0, 385, 400, 64, false, false, false}, {1, 86, 0, 1, 705, 432, 64, false, false, false},
    {1, 83, 0, 2, 481, 464, 64, false, false, false},
};
constexpr ColourRows kSecondNewYorkRoofColours[] = {
    {0x1f6a6c, 64, 31, 0x82b5d91cda6424c5ull},
};

// San Francisco Pier
constexpr Box kSecondSanFranciscoBoxes[] = {
    {0, 94, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 84, 2, 0, 0, 1024, 512, 0, 0, 512},
};
constexpr Thing kSecondSanFranciscoThings[] = {
    {1, 79, 0, 0, 688, 336, 64, false, false, false}, {1, 76, 0, 3, 512, 512, 64, false, false, false},
    {1, 76, 0, 4, 561, 512, 64, false, false, false}, {1, 76, 0, 1, 512, 512, 64, false, false, false},
    {1, 76, 0, 2, 512, 512, 64, false, false, false},
};
constexpr ColourRows kSecondSanFranciscoColours[] = {
    {0x207d6c, 64, 21, 0x6d848c0531e164b4ull},
};

// Snowy Onsen
constexpr Box kSecondSnowyHotSpringBoxes[] = {
    {0, 94, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 84, 2, 0, 0, 1024, 512, 0, 0, 512},
};
constexpr Thing kSecondSnowyHotSpringThings[] = {
    {1, 84, 0, 198, 496, 464, 91, false, false, false}, {1, 83, 0, 55, 385, 432, 64, false, false, false},
    {1, 83, 0, 64, 225, 432, 64, false, false, false}, {1, 83, 0, 218, 424, 376, 91, false, false, false},
    {1, 82, 0, 9, 145, 448, 64, false, false, false}, {1, 80, 0, 46, 721, 416, 64, false, false, false},
    {1, 80, 0, 37, 529, 432, 64, false, false, false}, {1, 80, 0, 216, 777, 415, 91, false, false, false},
    {1, 79, 0, 176, 280, 431, 91, false, false, false}, {1, 78, 0, 180, 296, 448, 91, false, false, false},
    {1, 77, 0, 145, 368, 448, 91, false, false, false}, {1, 77, 0, 190, 248, 453, 91, false, false, false},
    {1, 76, 0, 181, 401, 455, 91, false, false, false}, {1, 75, 0, 208, 849, 432, 91, false, false, false},
    {1, 74, 0, 199, 786, 447, 91, false, false, false},
};
constexpr ColourRows kSecondSnowyHotSpringColours[] = {
    {0x1f896c, 64, 27, 0xe6568bc79066a3d4ull}, {0x20c76c, 91, 6, 0x19afd758992e34e8ull},
};
constexpr Copy kSecondSnowyHotSpringCopies[] = {
    {1, 894, 350, 24, 33, 838, 350, kOver}, {1, 918, 350, 24, 33, 838, 350, kMirrored | kOver}, {1, 942, 350, 24, 33, 838, 350, kOver},
    {1, 894, 383, 24, 33, 838, 350, kMirrored | kOver}, {1, 918, 383, 24, 33, 838, 350, kOver}, {1, 942, 383, 24, 33, 838, 350, kMirrored | kOver},
    {1, 894, 416, 24, 1, 838, 350, kMirrored | kOver}, {1, 918, 416, 24, 1, 838, 350, kOver}, {1, 942, 416, 24, 1, 838, 350, kMirrored | kOver},
    {1, 856, 233, 80, 34, 828, 204, kOver | kOval}, {1, 843, 256, 90, 40, 777, 186, kOver | kOval},
};

// Tramway Stop
constexpr Box kSecondHongKongStreetBoxes[] = {
    {0, 104, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 94, 2, 0, 0, 1024, 512, 0, 0, 512},
};
constexpr Thing kSecondHongKongStreetThings[] = {
    {0, 102, 0, 79, 737, 400, 64, false, false, false}, {1, 95, 0, 7, 625, 376, 64, false, false, false},
    {1, 93, 0, 8, 464, 208, 64, false, false, false}, {1, 93, 0, 6, 641, 448, 64, false, false, false},
    {1, 92, 0, 406, 232, 216, 85, false, false, false}, {1, 91, 0, 369, 729, 464, 85, false, false, false},
    {1, 90, 0, 53, 673, 464, 64, false, false, false}, {1, 87, 0, 222, 577, 448, 64, false, false, false},
    {1, 86, 0, 337, 524, 386, 85, false, false, false}, {1, 85, 0, 350, 609, 448, 85, false, false, false},
    {1, 84, 0, 223, 480, 448, 64, false, false, false}, {1, 81, 0, 2, 414, 443, 64, false, false, false},
    {1, 80, 0, 407, 417, 440, 85, false, false, false}, {1, 78, 0, 208, 384, 480, 64, false, false, false},
    {1, 77, 0, 358, 489, 464, 85, false, false, false}, {1, 77, 0, 332, 337, 465, 85, false, false, false},
    {1, 76, 0, 383, 273, 417, 85, false, false, false}, {1, 74, 0, 439, 713, 456, 85, false, false, false},
    {1, 74, 0, 433, 753, 449, 85, true, false, false}, {1, 74, 0, 428, 753, 428, 85, false, false, false},
    {1, 74, 0, 413, 697, 448, 85, false, false, false}, {1, 23, 0, 0, 853, 488, 64, false, false, false},
};
constexpr ColourRows kSecondHongKongStreetColours[] = {
    {0x1fa46c, 64, 21, 0x1a469082f0e8203ull}, {0x20ca6c, 85, 9, 0xdc84edab9c13dc18ull},
};

// Antique Shop
constexpr Box kSecondAntiqueShopBoxes[] = {
    {0, 114, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 104, 2, 0, 0, 1024, 512, 0, 0, 512},
};
constexpr Thing kSecondAntiqueShopThings[] = {
    {1, 103, 0, 13, 513, 384, 64, false, false, false}, {1, 96, 0, 8, 673, 416, 64, false, false, false},
    {1, 90, 0, 6, 752, 464, 64, false, false, false}, {1, 88, 0, 5, 289, 480, 64, false, false, false},
    {1, 87, 0, 766, 273, 416, 64, false, false, false}, {1, 86, 0, 890, 129, 364, 80, false, false, false},
    {1, 86, 0, 926, 241, 376, 80, false, false, false}, {1, 86, 0, 832, 553, 424, 80, false, false, false},
    {1, 84, 0, 321, 528, 463, 64, false, false, false}, {1, 84, 0, 0, 513, 336, 64, false, false, false},
    {1, 83, 0, 784, 497, 448, 80, false, false, false}, {1, 81, 0, 323, 513, 480, 64, false, false, false},
    {1, 23, 0, 320, 737, 488, 64, false, false, false}, {1, 20, 0, 2, 353, 491, 64, false, false, false},
};
constexpr ColourRows kSecondAntiqueShopColours[] = {
    {0x1fb96c, 64, 16, 0xc3cac1797946738cull}, {0x20cdec, 80, 3, 0xe40daa48af9e1a1aull},
};
constexpr Copy kSecondAntiqueShopCopies[] = {
    {1, 60, 0, 69, 512, 129, 0, kMirrored | kOver},
};

// London Main Street
constexpr Box kSecondLondonBoxes[] = {
    {0, 94, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 84, 2, 0, 0, 1024, 512, 0, 0, 512},
};
constexpr Thing kSecondLondonThings[] = {
    {1, 80, 0, 136, 247, 448, 90, false, false, false}, {1, 79, 0, 64, 256, 464, 64, false, false, false},
    {1, 78, 0, 2, 240, 352, 64, false, false, false}, {1, 77, 0, 137, 577, 456, 90, false, false, false},
    {1, 76, 0, 192, 737, 464, 90, false, false, false}, {1, 76, 0, 80, 721, 416, 90, false, false, false},
    {1, 75, 0, 130, 497, 464, 90, false, false, false}, {1, 75, 0, 195, 673, 465, 90, false, false, false},
};
constexpr ColourRows kSecondLondonColours[] = {
    {0x1fc96c, 64, 26, 0x703d10af976f49d6ull}, {0x20cf6c, 90, 7, 0xbc747235bc14b07eull},
};

// Trans-Siberian Railway
constexpr Box kSecondLaboratoryTrainBoxes[] = {
    {0, 94, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 84, 2, 0, 0, 1024, 512, 0, 0, 512}, {0, 104, 3, 0, 0, 1024, 512, 1, 0, 0},
};
constexpr Thing kSecondLaboratoryTrainThings[] = {
    {1, 76, 0, 135, 529, 344, 64, false, false, false}, {1, 76, 0, 135, 473, 344, 64, false, false, false},
    {1, 76, 0, 8, 500, 344, 64, false, false, false}, {1, 75, 0, 306, 305, 464, 89, false, false, false},
    {1, 75, 0, 334, 369, 365, 89, false, false, false}, {1, 75, 0, 314, 353, 287, 89, false, false, false},
    {1, 75, 0, 20, 54, 367, 64, false, false, false}, {1, 75, 0, 14, 909, 411, 64, false, false, false},
    {1, 75, 0, 100, 373, 408, 64, false, false, false}, {1, 75, 0, 100, 361, 408, 64, false, false, false},
    {1, 75, 0, 71, 641, 464, 64, false, false, false}, {1, 75, 0, 56, 776, 368, 64, false, false, false},
    {1, 75, 0, 42, 684, 389, 64, false, false, false}, {1, 75, 0, 27, 664, 376, 64, false, false, false},
    {1, 75, 0, 106, 873, 400, 64, false, false, false}, {1, 75, 0, 100, 387, 408, 64, false, false, false},
    {1, 75, 0, 112, 582, 389, 64, false, false, false}, {1, 75, 0, 11, 553, 360, 64, false, false, false},
    {1, 75, 0, 10, 505, 320, 64, false, false, false}, {1, 74, 0, 387, 254, 382, 89, false, false, false},
    {1, 74, 0, 347, 258, 382, 89, false, false, false}, {1, 74, 0, 392, 253, 377, 89, false, false, false},
    {1, 74, 0, 387, 254, 382, 89, false, false, false}, {1, 74, 0, 366, 464, 435, 89, false, false, false},
    {1, 70, 0, 242, 385, 464, 64, false, false, false}, {1, 70, 0, 83, 433, 394, 64, false, false, false},
    {1, 2, 0, 158, 881, 496, 64, false, false, false}, {1, 2, 0, 240, 169, 496, 64, false, false, false},
};
constexpr ColourRows kSecondLaboratoryTrainColours[] = {
    {0x1fe36c, 64, 25, 0xb5d55703853ae4faull}, {0x20d26c, 89, 5, 0x5ac279729026533full},
};

// Oktoberfest
constexpr Box kSecondBeerFairBoxes[] = {
    {0, 94, 1, 128, 0, 768, 448, 0, 128, 0}, {1, 84, 2, 128, 64, 768, 64, 0, 128, 576}, {1, 84, 2, 128, 128, 320, 256, 0, 128, 640},
    {1, 84, 2, 448, 128, 128, 128, 0, 448, 640}, {1, 84, 2, 576, 128, 128, 128, 0, 576, 640}, {1, 84, 2, 448, 256, 128, 128, 0, 448, 768},
    {1, 84, 2, 576, 256, 128, 128, 0, 576, 768}, {1, 84, 2, 704, 128, 192, 256, 0, 704, 640}, {1, 84, 2, 128, 384, 768, 128, 0, 128, 896},
};
constexpr Thing kSecondBeerFairThings[] = {
    {1, 83, 0, 272, 689, 439, 64, false, false, false}, {1, 83, 0, 221, 607, 407, 64, false, false, false},
    {1, 82, 0, 211, 625, 367, 64, false, false, false}, {1, 82, 0, 197, 513, 368, 64, false, false, false},
    {1, 76, 0, 120, 176, 451, 100, false, false, false}, {1, 76, 0, 147, 465, 434, 100, false, false, false},
    {1, 75, 0, 90, 296, 446, 100, false, false, false}, {1, 75, 0, 126, 457, 446, 100, false, false, false},
    {1, 75, 0, 65, 400, 446, 100, false, false, false}, {1, 75, 0, 9, 529, 446, 100, false, false, false},
    {1, 74, 0, 0, 513, 456, 100, false, false, false}, {1, 74, 0, 48, 320, 456, 100, false, false, false},
    {1, 74, 0, 201, 874, 460, 64, false, false, false}, {1, 74, 0, 322, 667, 450, 64, false, false, false},
    {1, 20, 0, 199, 225, 500, 64, false, false, false}, {1, 19, 0, 323, 687, 487, 64, false, false, false},
};
constexpr ColourRows kSecondBeerFairColours[] = {
    {0x1ffc6c, 64, 35, 0xdcc9462c5229b510ull}, {0x20d4ec, 100, 11, 0xa56f92fd6a5522aull},
};
constexpr Copy kSecondBeerFairCopies[] = {
    {1, 60, 60, 68, 340, 0, 0, kClear}, {1, 60, 430, 68, 40, 128, 430, kMirrored | kOver}, {1, 60, 376, 18, 24, 179, 374, kOver},
    {1, 78, 376, 18, 24, 179, 374, kMirrored | kOver}, {1, 96, 376, 18, 24, 179, 374, kOver}, {1, 114, 376, 14, 24, 179, 374, kMirrored | kOver},
    {1, 60, 352, 18, 24, 179, 374, kMirrored | kOver}, {1, 78, 352, 18, 24, 179, 374, kOver}, {1, 96, 352, 18, 24, 179, 374, kMirrored | kOver},
    {1, 114, 352, 14, 24, 179, 374, kOver}, {1, 60, 328, 18, 24, 179, 374, kOver}, {1, 78, 328, 18, 24, 179, 374, kMirrored | kOver},
    {1, 96, 328, 18, 24, 179, 374, kOver}, {1, 114, 328, 14, 24, 179, 374, kMirrored | kOver}, {1, 60, 304, 18, 24, 179, 374, kMirrored | kOver},
    {1, 78, 304, 18, 24, 179, 374, kOver}, {1, 96, 304, 18, 24, 179, 374, kMirrored | kOver}, {1, 114, 304, 14, 24, 179, 374, kOver},
    {1, 78, 262, 50, 54, 224, 262, kOver},
};

// Ninja Village, Evening
constexpr Box kSecondNinjaVillageBoxes[] = {
    {0, 104, 3, 192, 0, 640, 512, 1, 384, 0}, {0, 94, 1, 496, 0, 368, 512, 1, 0, 0}, {0, 94, 1, 224, 176, 272, 256, 0, 0, 0},
    {1, 84, 2, 256, 0, 768, 512, 0, 256, 512}, {1, 84, 2, 64, 0, 192, 512, 0, 64, 512},
};
constexpr Copy kSecondNinjaVillageCopies[] = {
    {1, 66, 352, 30, 80, 96, 397, kOver},
};

// Battle Arena at Night
constexpr Box kSecondBridgeAtNightBoxes[] = {
    {0, 94, 1, 256, 0, 512, 416, 0, 256, 0}, {0, 94, 1, 256, 496, 512, 16, 0, 256, 496}, {0, 94, 1, 256, 416, 512, 16, 0, 256, 512},
    {0, 94, 1, 256, 432, 512, 64, 0, 256, 576},
};
constexpr Thing kSecondBridgeAtNightThings[] = {
    {0, 80, 0, 5, 465, 299, 64, false, false, false}, {0, 80, 0, 5, 617, 289, 64, false, false, false},
    {0, 80, 0, 8, 433, 291, 64, false, false, false}, {0, 80, 0, 8, 577, 300, 64, false, false, false},
    {0, 80, 0, 11, 393, 270, 64, false, false, false}, {0, 80, 0, 11, 593, 264, 64, false, false, false},
    {0, 79, 0, 1, 657, 512, 64, false, false, false}, {1, 78, 0, 17, 273, 768, 64, false, false, false},
    {1, 78, 0, 16, 273, 512, 64, false, false, false}, {1, 78, 0, 15, 305, 512, 64, false, false, false},
    {1, 78, 0, 4, 753, 768, 64, false, false, false}, {1, 78, 0, 3, 753, 512, 64, false, false, false},
    {1, 78, 0, 2, 721, 512, 64, false, false, false}, {1, 77, 0, 124, 305, 448, 64, false, false, false},
    {1, 77, 0, 112, 721, 448, 64, false, false, false}, {1, 76, 0, 0, 513, 472, 64, false, false, false},
    {1, 67, 0, 184, 657, 464, 87, false, false, false}, {1, 20, 0, 137, 273, 416, 64, false, false, false},
    {1, 20, 0, 136, 753, 416, 64, false, false, false}, {1, 20, 0, 42, 241, 480, 64, false, false, false},
    {1, 20, 0, 18, 785, 480, 64, false, false, false}, {1, 10, 0, 232, 678, 417, 87, false, false, false},
};
constexpr ColourRows kSecondBridgeAtNightColours[] = {
    {0x202e6c, 64, 23, 0x712434061706557full}, {0x20da6c, 87, 4, 0x42781471feec1aadull},
};
constexpr Copy kSecondBridgeAtNightCopies[] = {
    {1, 105, 376, 24, 26, 157, 376, 0}, {1, 81, 376, 24, 26, 157, 376, 0}, {1, 66, 376, 15, 26, 157, 376, 0},
    {1, 66, 400, 63, 112, 129, 400, kMirrored}, {1, 126, 371, 3, 42, 147, 342, kOver}, {1, 123, 375, 3, 42, 144, 346, kOver},
    {1, 120, 379, 3, 42, 141, 350, kOver}, {1, 117, 383, 3, 42, 138, 354, kOver}, {1, 114, 387, 3, 42, 135, 358, kOver},
    {1, 111, 391, 3, 42, 132, 362, kOver}, {1, 108, 395, 3, 42, 129, 366, kOver}, {1, 105, 400, 3, 42, 147, 342, kOver},
    {1, 102, 404, 3, 42, 144, 346, kOver}, {1, 99, 408, 3, 42, 141, 350, kOver}, {1, 96, 412, 3, 40, 138, 354, kOver},
    {1, 93, 416, 3, 36, 135, 358, kOver}, {1, 90, 420, 3, 32, 132, 362, kOver}, {1, 87, 424, 3, 28, 129, 366, kOver},
    {1, 84, 429, 3, 23, 147, 342, kOver}, {1, 81, 433, 3, 19, 144, 346, kOver}, {1, 78, 437, 3, 15, 141, 350, kOver},
    {1, 75, 441, 3, 11, 138, 354, kOver}, {1, 72, 445, 3, 7, 135, 358, kOver}, {1, 69, 449, 3, 3, 132, 362, kOver},
    {1, 897, 376, 24, 26, 845, 376, 0}, {1, 921, 376, 24, 26, 845, 376, 0}, {1, 945, 376, 15, 26, 854, 376, 0},
    {1, 897, 400, 63, 112, 834, 400, kMirrored}, {1, 897, 371, 3, 42, 876, 342, kOver}, {1, 900, 375, 3, 42, 879, 346, kOver},
    {1, 903, 379, 3, 42, 882, 350, kOver}, {1, 906, 383, 3, 42, 885, 354, kOver}, {1, 909, 387, 3, 42, 888, 358, kOver},
    {1, 912, 391, 3, 42, 891, 362, kOver}, {1, 915, 395, 3, 42, 894, 366, kOver}, {1, 918, 400, 3, 42, 876, 342, kOver},
    {1, 921, 404, 3, 42, 879, 346, kOver}, {1, 924, 408, 3, 42, 882, 350, kOver}, {1, 927, 412, 3, 40, 885, 354, kOver},
    {1, 930, 416, 3, 36, 888, 358, kOver}, {1, 933, 420, 3, 32, 891, 362, kOver}, {1, 936, 424, 3, 28, 894, 366, kOver},
    {1, 939, 429, 3, 23, 876, 342, kOver}, {1, 942, 433, 3, 19, 879, 346, kOver}, {1, 945, 437, 3, 15, 882, 350, kOver},
    {1, 948, 441, 3, 11, 885, 354, kOver}, {1, 951, 445, 3, 7, 888, 358, kOver}, {1, 954, 449, 3, 3, 891, 362, kOver},
};

// Grotto at Sunset
constexpr Box kSecondHermitCaveBoxes[] = {
    {0, 94, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 84, 2, 0, 0, 1024, 512, 0, 0, 512}, {0, 104, 3, 0, 0, 1024, 512, 1, 0, 0},
};
constexpr Thing kSecondHermitCaveThings[] = {
    {0, 95, 0, 58, 353, 336, 64, false, false, false}, {0, 95, 0, 49, 321, 336, 64, false, false, false},
    {0, 95, 0, 40, 225, 320, 64, false, false, false}, {1, 90, 0, 79, 721, 416, 64, false, false, false},
    {1, 86, 0, 357, 673, 398, 88, false, false, false}, {1, 83, 0, 68, 841, 352, 64, false, false, false},
    {1, 81, 0, 14, 801, 400, 64, false, false, false}, {1, 80, 0, 28, 793, 336, 64, false, false, false},
    {1, 80, 0, 427, 568, 224, 88, false, false, false}, {1, 79, 0, 0, 817, 400, 64, false, false, false},
    {1, 79, 0, 424, 536, 199, 88, false, false, false}, {1, 79, 0, 424, 503, 175, 88, false, false, false},
    {1, 79, 0, 424, 397, 192, 88, false, false, false}, {1, 74, 0, 377, 701, 456, 88, false, false, false},
    {1, 74, 0, 67, 657, 384, 64, false, false, false},
};
constexpr ColourRows kSecondHermitCaveColours[] = {
    {0x20656c, 64, 24, 0x6b0b57be07209c91ull}, {0x20dfec, 88, 4, 0x7acb3ec194857c0full},
};
constexpr Copy kSecondHermitCaveCopies[] = {
    {1, 896, 60, 3, 392, 893, 60, kMirrored | kOver}, {1, 899, 60, 3, 392, 893, 60, kOver}, {1, 902, 60, 3, 392, 893, 60, kMirrored | kOver},
    {1, 905, 60, 3, 392, 893, 60, kOver}, {1, 908, 60, 3, 392, 893, 60, kMirrored | kOver}, {1, 911, 60, 3, 392, 893, 60, kOver},
    {1, 914, 60, 3, 392, 893, 60, kMirrored | kOver}, {1, 917, 60, 3, 392, 893, 60, kOver}, {1, 920, 60, 3, 392, 893, 60, kMirrored | kOver},
    {1, 923, 60, 3, 392, 893, 60, kOver}, {1, 926, 60, 3, 392, 893, 60, kMirrored | kOver}, {1, 929, 60, 3, 392, 893, 60, kOver},
    {1, 932, 60, 3, 392, 893, 60, kMirrored | kOver}, {1, 935, 60, 3, 392, 893, 60, kOver}, {1, 938, 60, 3, 392, 893, 60, kMirrored | kOver},
    {1, 941, 60, 3, 392, 893, 60, kOver}, {1, 944, 60, 3, 392, 893, 60, kMirrored | kOver}, {1, 947, 60, 3, 392, 893, 60, kOver},
    {1, 950, 60, 3, 392, 893, 60, kMirrored | kOver}, {1, 953, 60, 3, 392, 893, 60, kOver}, {1, 956, 60, 3, 392, 893, 60, kMirrored | kOver},
    {1, 959, 60, 1, 392, 893, 60, kOver}, {1, 884, 316, 60, 64, 728, 252, kMirrored | kOver}, {1, 882, 375, 64, 80, 728, 236, kOver | kOval},
    {1, 887, 236, 132, 92, 62, 236, kOver | kOval}, {1, 908, 318, 90, 78, 83, 318, kOver}, {1, 913, 394, 80, 53, 88, 394, kOver},
};

// São Paulo Street
constexpr Box kSecondSaoPauloBoxes[] = {
    {0, 94, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 84, 2, 0, 0, 1024, 512, 0, 0, 512},
};
constexpr Thing kSecondSaoPauloThings[] = {
    {1, 72, 0, 18, 737, 304, 64, false, false, false}, {1, 72, 0, 6, 225, 448, 64, false, false, false},
    {1, 72, 0, 22, 736, 464, 64, false, false, false}, {1, 72, 0, 2, 656, 464, 64, false, false, false},
    {1, 72, 0, 5, 672, 416, 64, false, false, false}, {1, 72, 0, 0, 274, 336, 96, false, false, true},
    {1, 72, 0, 4, 432, 336, 64, false, false, false}, {1, 72, 0, 3, 576, 384, 64, false, false, false},
};
constexpr ColourRows kSecondSaoPauloColours[] = {
    {0x20926c, 64, 33, 0xea03303499f14931ull},
};
constexpr Copy kSecondSaoPauloCopies[] = {
    {1, 60, 400, 38, 80, 98, 400, kMirrored | kOver}, {1, 0, 496, 1024, 16, 0, 480, kUpsideDown}, {1, 897, 403, 31, 51, 865, 403, kOver},
    {1, 897, 352, 31, 51, 865, 403, kOver}, {1, 897, 301, 31, 51, 865, 403, kOver}, {1, 928, 403, 31, 51, 865, 403, kOver},
    {1, 928, 352, 31, 51, 865, 403, kOver}, {1, 928, 301, 31, 51, 865, 403, kOver}, {1, 897, 268, 4, 33, 865, 420, kOver},
    {1, 901, 270, 4, 31, 869, 420, kOver}, {1, 905, 272, 4, 29, 873, 420, kOver}, {1, 909, 274, 4, 27, 877, 420, kOver},
    {1, 913, 276, 4, 25, 881, 420, kOver}, {1, 917, 278, 4, 23, 885, 420, kOver}, {1, 921, 280, 4, 21, 889, 420, kOver},
    {1, 925, 282, 4, 19, 893, 420, kOver}, {1, 929, 284, 4, 17, 866, 420, kOver}, {1, 933, 286, 4, 15, 870, 420, kOver},
    {1, 937, 288, 4, 13, 874, 420, kOver}, {1, 941, 290, 4, 11, 878, 420, kOver}, {1, 945, 292, 4, 9, 882, 420, kOver},
    {1, 949, 294, 4, 7, 886, 420, kOver}, {1, 953, 296, 4, 5, 890, 420, kOver},
};

// Ruins at Sunset
constexpr Box kSecondDesertRuinsBoxes[] = {
    {0, 94, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 84, 2, 0, 0, 1024, 512, 0, 0, 512},
};
constexpr Thing kSecondDesertRuinsThings[] = {
    {1, 86, 0, 0, 601, 464, 64, false, false, false},
};
constexpr ColourRows kSecondDesertRuinsColours[] = {
    {0x20be6c, 64, 8, 0x52bae086074ccb45ull},
};
constexpr Copy kSecondDesertRuinsCopies[] = {
    {1, 928, 300, 32, 132, 864, 300, kOver}, {1, 72, 358, 68, 106, 862, 325, kOver}, {1, 72, 252, 68, 106, 862, 325, kOver},
    {1, 99, 399, 16, 20, 84, 399, kOver}, {1, 99, 293, 16, 20, 84, 293, kOver},
};

// Hidden Shrine
constexpr Box kSecondEgyptShrineBoxes[] = {
    {0, 94, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 84, 2, 0, 0, 1024, 512, 0, 0, 512},
};
constexpr Thing kSecondEgyptShrineThings[] = {
    {1, 88, 0, 6, 897, 64, 64, false, false, false}, {1, 88, 0, 6, 897, 64, 64, false, false, false}, {1, 88, 0, 6, 897, 64, 64, false, false, false},
    {1, 88, 0, 6, 897, 64, 64, false, false, false}, {1, 86, 0, 6, 849, -32, 64, false, false, false},
    {1, 86, 0, 3, 929, 128, 64, false, false, false}, {1, 86, 0, 6, 849, -32, 64, false, false, false},
    {1, 86, 0, 3, 929, 128, 64, false, false, false}, {1, 86, 0, 6, 849, -32, 64, false, false, false},
    {1, 86, 0, 3, 929, 128, 64, false, false, false}, {1, 86, 0, 6, 849, -32, 64, false, false, false},
    {1, 86, 0, 3, 929, 128, 64, false, false, false}, {1, 86, 0, 98, 497, 392, 64, false, false, false},
    {1, 86, 0, 97, 609, 360, 64, false, false, false}, {1, 86, 0, 96, 529, 432, 64, false, false, false},
    {1, 85, 0, 0, 897, -64, 64, false, false, false}, {1, 85, 0, 0, 897, -64, 64, false, false, false},
    {1, 85, 0, 0, 897, -64, 64, false, false, false}, {1, 85, 0, 0, 897, -64, 64, false, false, false},
    {1, 82, 0, 64, 721, 416, 64, false, false, false}, {1, 82, 0, 48, 209, 376, 64, false, false, false},
    {1, 82, 0, 39, 577, 440, 64, false, false, false}, {1, 82, 0, 16, 321, 448, 64, false, false, false},
};
constexpr ColourRows kSecondEgyptShrineColours[] = {
    {0x1f386c, 64, 48, 0xec646f459bc542cbull},
};

// Mt. Fuji Retreat
constexpr Box kSecondFujiRetreatBoxes[] = {
    {0, 94, 1, 0, 0, 1024, 512, 0, 0, 0}, {1, 84, 2, 0, 0, 1024, 512, 0, 0, 512}, {0, 94, 1, 144, 320, 304, 144, 1, 0, 0},
    {0, 94, 1, 400, 272, 48, 128, 1, 768, 0}, {1, 84, 2, 688, 320, 80, 64, 1, 768, 256},
};
constexpr Copy kSecondFujiRetreatCopies[] = {
    {1, 896, 240, 56, 185, 806, 240, kOver}, {1, 877, 297, 30, 50, 835, 161, kOver | kOval}, {1, 878, 342, 40, 60, 802, 346, kOver | kOval},
    {1, 864, 238, 44, 48, 828, 162, kOver | kOval},
};

constexpr OldStage kStages[] = {
    {0, "ng-new-york-alley", 1, "Alex", "Graffiti Alley", {"AMERICA", "GRAFFITI ALLEY", "ALEX NEW GENERATION"}, 0xa000, 0x10000,
     {"B01.PK", 0, kFirstNewYorkAlleyBoxes, kFirstNewYorkAlleyThings, kFirstNewYorkAlleyColours, {}, 0, 0, 81, 944, true}},
    {1, "ng-new-york-christmas", 1, "Sean", "Winter Street", {"AMERICA", "WINTER STREET", "SEAN NEW GENERATION"}, 0xa000, 0xf000,
     {"B02.PK", 0, kFirstNewYorkChristmasBoxes, kFirstNewYorkChristmasThings, kFirstNewYorkChristmasColours, kFirstNewYorkChristmasCopies, 0, 0, 83, 944, true}},
    {2, "ng-ryu-village", 1, "Ryu", "Onsen Town", {"JAPAN", "ONSEN TOWN", "RYU NEW GENERATION"}, 0x4000, 0xa000,
     {"B03.PK", 0, kFirstRyuVillageBoxes, kFirstRyuVillageThings, kFirstRyuVillageColours, {}, 0, 0, 128, 896, false}},
    {3, "ng-hot-spring", 1, "Ken", "Onsen Resort", {"JAPAN", "ONSEN RESORT", "KEN NEW GENERATION"}, 0xc000, 0x10000,
     {"B03.PK", 1, kFirstHotSpringBoxes, kFirstHotSpringThings, kFirstHotSpringColours, {}, 0, 0, 128, 896, false}},
    {4, "ng-hong-kong-street", 1, "Yun", "Tramway Stop", {"HONG KONG", "TRAMWAY STOP", "YUN NEW GENERATION"}, 0xe000, 0xe000,
     {"B04.PK", 0, kFirstHongKongStreetBoxes, kFirstHongKongStreetThings, kFirstHongKongStreetColours, {}, 0, 0, 128, 896, false}},
    {5, "ng-antique-shop", 1, "Yang", "Antique Shop", {"HONG KONG", "ANTIQUE SHOP", "YANG NEW GENERATION"}, 0xe000, 0x11000,
     {"B0B.PK", 1, kFirstAntiqueShopBoxes, kFirstAntiqueShopThings, kFirstAntiqueShopColours, kFirstAntiqueShopCopies, 0, 0, 128, 896, true}},
    {6, "ng-london-night", 1, "Dudley", "London at Night", {"ENGLAND", "LONDON AT NIGHT", "DUDLEY NEW GENERATION"}, 0xc000, 0x10000,
     {"B05.PK", 0, kFirstLondonNightBoxes, kFirstLondonNightThings, kFirstLondonNightColours, {}, 0, 0, 82, 944, true}},
    {7, "ng-london-dusk", 1, "Dudley", "London at Dusk", {"ENGLAND", "LONDON AT DUSK", "DUDLEY NEW GENERATION"}, 0xc000, 0x10000,
     {"B05.PK", 1, kFirstLondonDuskBoxes, kFirstLondonDuskThings, kFirstLondonDuskColours, {}, 0, 0, 82, 944, true}},
    {8, "ng-laboratory", 1, "Necro", "Laboratory", {"RUSSIA", "LABORATORY", "NECRO NEW GENERATION"}, 0x10000, 0x10000,
     {"B06.PK", 0, kFirstLaboratoryBoxes, kFirstLaboratoryThings, kFirstLaboratoryColours, {}, 0, 0, 0, 1024, false}},
    {9, "ng-beer-fair", 1, "No fighter", "Oktoberfest", {"GERMANY", "OKTOBERFEST", "NEW GENERATION"}, 0xc000, 0xe000,
     {"B07.PK", 0, kFirstBeerFairBoxes, kFirstBeerFairThings, kFirstBeerFairColours, kFirstBeerFairCopies, 0, 0, 97, 922, true}},
    {10, "ng-beer-fair-closed", 1, "No fighter", "Oktoberfest, Closed", {"GERMANY", "OKTOBERFEST CLOSED", "NEW GENERATION"}, 0xc000, 0xe000,
     {"B07.PK", 0, kFirstBeerFairClosedBoxes, kFirstBeerFairClosedThings, kFirstBeerFairClosedColours, kFirstBeerFairClosedCopies, 0, 0, 97, 922, true}},
    {11, "ng-ninja-village-day", 1, "Ibuki", "Ninja Village by Day", {"JAPAN", "NINJA VILLAGE BY DAY", "IBUKI NEW GENERATION"}, 0xc000, 0x10000,
     {"B08.PK", 0, kFirstNinjaVillageDayBoxes, kFirstNinjaVillageDayThings, kFirstNinjaVillageDayColours, kFirstNinjaVillageDayCopies, 0, 0, 96, 928, false}},
    {12, "ng-ninja-village-dusk", 1, "Ibuki", "Ninja Village at Dusk", {"JAPAN", "NINJA VILLAGE AT DUSK", "IBUKI NEW GENERATION"}, 0xc000, 0x10000,
     {"B08.PK", 1, kFirstNinjaVillageDuskBoxes, kFirstNinjaVillageDuskThings, kFirstNinjaVillageDuskColours, kFirstNinjaVillageDuskCopies, 0, 0, 96, 928, false}},
    {13, "ng-ninja-village-night", 1, "Ibuki", "Ninja Village at Night", {"JAPAN", "NINJA VILLAGE AT NIGHT", "IBUKI NEW GENERATION"}, 0xc000, 0x10000,
     {"B08.PK", 2, kFirstNinjaVillageNightBoxes, kFirstNinjaVillageNightThings, kFirstNinjaVillageNightColours, kFirstNinjaVillageNightCopies, 0, 0, 96, 928, false}},
    {14, "ng-hanging-bridge", 1, "Elena", "Battle Arena by Day", {"KENYA", "BATTLE ARENA BY DAY", "ELENA NEW GENERATION"}, 0x1000, 0x8000,
     {"B09.PK", 0, kFirstHangingBridgeBoxes, kFirstHangingBridgeThings, kFirstHangingBridgeColours, kFirstHangingBridgeCopies, 0, 0, 0, 1024, false}},
    {15, "ng-waterfall", 1, "Elena", "Waterfall", {"KENYA", "WATERFALL", "ELENA NEW GENERATION"}, 0x8000, 0x8000,
     {"B09.PK", 1, kFirstWaterfallBoxes, kFirstWaterfallThings, kFirstWaterfallColours, kFirstWaterfallCopies, 0, 0, 128, 896, false}},
    {16, "ng-hermit-cave", 1, "Oro", "Hermit's Grotto", {"AMAZON", "HERMIT'S GROTTO", "ORO NEW GENERATION"}, 0xc000, 0xe000,
     {"B0A.PK", 0, kFirstHermitCaveBoxes, kFirstHermitCaveThings, kFirstHermitCaveColours, kFirstHermitCaveCopies, 0, 0, 128, 896, false}},
    {17, "ng-burning-ruins", 1, "Gill", "Secret Society HQ", {"MEDITERRANEAN SEA", "SECRET SOCIETY HQ", "GILL NEW GENERATION"}, 0xe000, 0x10000,
     {"B00.PK", 0, kFirstBurningRuinsBoxes, kFirstBurningRuinsThings, kFirstBurningRuinsColours, {}, 0, 0, 128, 896, true}},
    {18, "2i-new-york-roof", 2, "Alex", "New York Rooftop", {"AMERICA", "NEW YORK ROOFTOP", "ALEX 2ND IMPACT"}, 0xa000, 0xc000,
     {"B01.PK", 0, kSecondNewYorkRoofBoxes, kSecondNewYorkRoofThings, kSecondNewYorkRoofColours, {}, 0, 0, 128, 896, false}},
    {19, "san-francisco", 2, "Ken", "San Francisco Pier", {"AMERICA", "SAN FRANCISCO PIER", "KEN 2ND IMPACT"}, 0xc000, 0xc000,
     {"B0C.PK", 0, kSecondSanFranciscoBoxes, kSecondSanFranciscoThings, kSecondSanFranciscoColours, {}, 2022, 15, 32, 992, false}},
    {20, "2i-snowy-hot-spring", 2, "Ryu", "Snowy Onsen", {"JAPAN", "SNOWY ONSEN", "RYU 2ND IMPACT"}, 0xc000, 0xf000,
     {"B02.PK", 0, kSecondSnowyHotSpringBoxes, kSecondSnowyHotSpringThings, kSecondSnowyHotSpringColours, kSecondSnowyHotSpringCopies, 0, 0, 128, 896, false}},
    {21, "2i-hong-kong-street", 2, "Yun", "Tramway Stop", {"HONG KONG", "TRAMWAY STOP", "YUN 2ND IMPACT"}, 0xe000, 0x11000,
     {"B03.PK", 0, kSecondHongKongStreetBoxes, kSecondHongKongStreetThings, kSecondHongKongStreetColours, {}, 0, 0, 128, 896, false}},
    {22, "2i-antique-shop", 2, "Yang", "Antique Shop", {"HONG KONG", "ANTIQUE SHOP", "YANG 2ND IMPACT"}, 0xe000, 0x11000,
     {"B0B.PK", 0, kSecondAntiqueShopBoxes, kSecondAntiqueShopThings, kSecondAntiqueShopColours, kSecondAntiqueShopCopies, 0, 0, 128, 896, true}},
    {23, "2i-london", 2, "Dudley", "London Main Street", {"ENGLAND", "LONDON MAIN STREET", "DUDLEY 2ND IMPACT"}, 0xc000, 0xe000,
     {"B04.PK", 0, kSecondLondonBoxes, kSecondLondonThings, kSecondLondonColours, {}, 0, 0, 80, 944, false}},
    {24, "2i-laboratory-train", 2, "Necro", "Trans-Siberian Railway", {"RUSSIA", "TRANS-SIBERIAN RAILWAY", "NECRO 2ND IMPACT"}, 0x10000, 0x10000,
     {"B05.PK", 0, kSecondLaboratoryTrainBoxes, kSecondLaboratoryTrainThings, kSecondLaboratoryTrainColours, {}, 0, 0, 0, 1024, false}},
    {25, "2i-beer-fair", 2, "Hugo", "Oktoberfest", {"GERMANY", "OKTOBERFEST", "HUGO 2ND IMPACT"}, 0xc000, 0xe000,
     {"B06.PK", 0, kSecondBeerFairBoxes, kSecondBeerFairThings, kSecondBeerFairColours, kSecondBeerFairCopies, 0, 0, 128, 896, false}},
    {26, "2i-ninja-village", 2, "Ibuki", "Ninja Village, Evening", {"JAPAN", "NINJA VILLAGE EVENING", "IBUKI 2ND IMPACT"}, 0xa000, 0x10000,
     {"B07.PK", 0, kSecondNinjaVillageBoxes, {}, {}, kSecondNinjaVillageCopies, 0, 0, 96, 928, false}},
    {27, "2i-bridge-at-night", 2, "Elena", "Battle Arena at Night", {"KENYA", "BATTLE ARENA AT NIGHT", "ELENA 2ND IMPACT"}, 0x1000, 0x8000,
     {"B08.PK", 0, kSecondBridgeAtNightBoxes, kSecondBridgeAtNightThings, kSecondBridgeAtNightColours, kSecondBridgeAtNightCopies, 0, 0, 0, 1024, false}},
    {28, "2i-hermit-cave", 2, "Oro", "Grotto at Sunset", {"AMAZON", "GROTTO AT SUNSET", "ORO 2ND IMPACT"}, 0xc000, 0xe000,
     {"B0A.PK", 0, kSecondHermitCaveBoxes, kSecondHermitCaveThings, kSecondHermitCaveColours, kSecondHermitCaveCopies, 0, 0, 128, 896, false}},
    {29, "2i-sao-paulo", 2, "Sean", "São Paulo Street", {"BRAZIL", "SAO PAULO STREET", "SEAN 2ND IMPACT"}, 0xf000, 0x10000,
     {"B0D.PK", 0, kSecondSaoPauloBoxes, kSecondSaoPauloThings, kSecondSaoPauloColours, kSecondSaoPauloCopies, 0, 0, 128, 896, false}},
    {30, "2i-desert-ruins", 2, "Urien", "Ruins at Sunset", {"EGYPT", "RUINS AT SUNSET", "URIEN 2ND IMPACT"}, 0x6000, 0xc000,
     {"B0E.PK", 0, kSecondDesertRuinsBoxes, kSecondDesertRuinsThings, kSecondDesertRuinsColours, kSecondDesertRuinsCopies, 0, 0, 128, 896, false}},
    {31, "2i-egypt-shrine", 2, "Gill", "Hidden Shrine", {"EGYPT", "HIDDEN SHRINE", "GILL 2ND IMPACT"}, 0x4000, 0xa000,
     {"B00.PK", 0, kSecondEgyptShrineBoxes, kSecondEgyptShrineThings, kSecondEgyptShrineColours, {}, 0, 0, 128, 896, false}},
    {32, "2i-fuji-retreat", 2, "Akuma", "Mt. Fuji Retreat", {"JAPAN", "MT FUJI RETREAT", "AKUMA 2ND IMPACT"}, 0xc000, 0xe000,
     {"B0F.PK", 0, kSecondFujiRetreatBoxes, {}, {}, kSecondFujiRetreatCopies, 0, 0, 128, 896, false}},
};

// From New Generation's own program: a table (0x8C18A804, 3 numbers of 16 bits for each stage) by how many rounds are over, 2 at most. Who won
// doesn't matter. A look that no fighter's stage starts with isn't here: picked by itself, it stays. 2nd Impact changes the place only for Elena, and that
// file isn't on the disc; what comes and goes at its fair and in its shrine is in old_stages_moving_2i.cpp.
constexpr RoundPlaces kRoundPlaces[] = {
    {"ng-ryu-village", {"ng-ryu-village", "ng-hot-spring", "ng-hot-spring"}},
    {"ng-hot-spring", {"ng-hot-spring", "ng-ryu-village", "ng-ryu-village"}},
    {"ng-hong-kong-street", {"ng-hong-kong-street", "ng-antique-shop", "ng-antique-shop"}},
    {"ng-antique-shop", {"ng-antique-shop", "ng-hong-kong-street", "ng-hong-kong-street"}},
    {"ng-london-night", {"ng-london-night", "ng-london-dusk", "ng-london-dusk"}},
    {"ng-beer-fair", {"ng-beer-fair", "ng-beer-fair-closed", "ng-beer-fair-closed"}},
    {"ng-beer-fair-closed", {"ng-beer-fair-closed", "ng-beer-fair-closed", "ng-beer-fair-closed"}},  // without the table that's there in round 2
    {"ng-ninja-village-day", {"ng-ninja-village-day", "ng-ninja-village-dusk", "ng-ninja-village-night"}},
    {"ng-hanging-bridge", {"ng-hanging-bridge", "ng-waterfall", "ng-waterfall"}},
    {"2i-bridge-at-night", {"2i-bridge-at-night", "2i-waterfall-at-night", "2i-waterfall-at-night"}},  // NightWaterfall() in old_stages.cpp: ours, as its file isn't on the disc
};

consteval bool NumbersAreRight()
{
    uint64_t seen = 0;
    for (const OldStage& stage : kStages) {
        if (stage.number < 0 || stage.number > 62 || seen >> stage.number & 1) return false;
        seen |= uint64_t(1) << stage.number;
    }
    return true;
}
static_assert(NumbersAreRight(), "each stage has a number of its own, 0 to 62");

}  // namespace

std::span<const OldStage> OldStages() { return kStages; }
std::span<const RoundPlaces> AllRoundPlaces() { return kRoundPlaces; }

// Each of the disc's two programs has a list of the stages' songs by the fighter's number (0x8C1566CC in New Generation's, 0x8C1C6F58 in 2nd
// Impact's), and its sound test names every song ("NEW YORK (SEAN)"). Which file of a pack is which song was found by comparing their sound with
// the disc's; the packs play them a little slower and lower. New Generation's fair has nobody at home: the program's list has Gill's song there.
std::string SongOfStage(int game, std::string_view fighter)
{
    struct Own { std::string_view fighter, first, second; };
    constexpr Own kOwn[] = {
        {"Alex", "NYC_A", "NYC_A"},   {"Ken", "SHI_A", "NYC_B"},    {"Ryu", "SHI_A", "SHI_A"},   {"Sean", "BRA_A", "BRA_A"},   {"Oro", "BRA_B", "BRA_B"},
        {"Yun", "HON_A", "HON_A"},    {"Yang", "HON_A", "HON_B"},   {"Dudley", "LON_A", "LON_A"}, {"Necro", "ROS_A", "ROS_A"}, {"Ibuki", "KYO_A", "KYO_A"},
        {"Elena", "AFR_A", "AFR_A"},  {"Gill", "GRE_A", "GRE_A"},   {"No fighter", "GRE_A", {}},  {"Hugo", {}, "GEM_A"},       {"Urien", {}, "MEX_A"},
        {"Akuma", {}, "YAM_A"},
    };
    const auto own = std::ranges::find(kOwn, fighter, &Own::fighter);
    if (own == std::end(kOwn) || (game != 1 && game != 2)) return {};
    const auto song = game == 1 ? own->first : own->second;
    return song.empty() ? std::string() : (game == 1 ? "DLC_MP_01_" : "DLC_MP_02_") + std::string(song);
}

}  // namespace sf3tsoereborn::menu
