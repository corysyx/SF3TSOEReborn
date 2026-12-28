// The CRT filters: an old picture tube, drawn from what the game made. Our own work; nothing's taken from other CRT shaders.
//
// How a tube makes a picture, and so what this does for each dot of the screen:
//   1. A beam draws the 224 lines of the arcade picture. Its spot is wider where it's brighter: dark lines stand apart, white ones
//      run together (Beam).
//   2. It's drawn on stripes or dots of red, green and blue glass behind a mask (Mask). That's fixed to the screen, not the picture.
//   3. Bright parts light up the glass around them (Glow).
// Light is added up as light, so everything between Light() and Signal() isn't the values the game uses but their brightness.
// Both the beam and the mask keep the picture as bright as it was.
//
// The life bars, names and numbers are on a layer of their own that's finer than the arcade's dots. The filter goes around them, and
// they come on top as they are, with faint lines. Bars() says how much of them is at a place, 0 to 1.
//
// Written so that it's GLSL (for tests) and, after the names at the top of final_picture.hlsl, HLSL (for the game).

CONSTANT vec2 kDots = vec2(384.0, 224.0);  // of the arcade picture

struct Tube {
    float thin, wide;  // the spot's size on a dark and on a bright line, in lines
    float sharp;       // how sharp a dot's sides are: 0 soft, 1 hard
    int mask;          // 0 none, 1 stripes, 2 slots, 3 dots
    float grain;       // how strong the mask is
    float coarse;      // how large its parts are, 1 for a good monitor
    float glow;        // how much light gets around in the glass
    float curve;       // how round the front is
    float smear;       // of colours to the right, from a cable that carries it all in one wire
    float corner;      // how much darker the corners are
};

float Mod(float value, float by) { return value - by * floor(value / by); }
vec3 All(float value) { return vec3(value, value, value); }

Tube Make(float thin, float wide, float sharp, int mask, float grain, float coarse, float glow, float curve, float smear, float corner)
{
    Tube tube;
    tube.thin = thin; tube.wide = wide; tube.sharp = sharp; tube.mask = mask; tube.grain = grain;
    tube.coarse = coarse; tube.glow = glow; tube.curve = curve; tube.smear = smear; tube.corner = corner;
    return tube;
}

Tube Type(int type)
{
    if (type == 1) return Make(0.235, 0.42, 0.60, 2, 0.55, 1.0, 0.10, 0.0, 0.0, 0.0);    // arcade monitor
    if (type == 2) return Make(0.21, 0.38, 0.80, 1, 0.55, 1.0, 0.05, 0.0, 0.0, 0.0);    // Trinitron, a studio monitor
    if (type == 3) return Make(0.235, 0.42, 0.60, 3, 0.60, 1.0, 0.08, 0.0, 0.0, 0.0);    // dot mask
    if (type == 4) return Make(0.27, 0.45, 0.32, 2, 0.45, 1.34, 0.045, 0.55, 0.75, 0.25); // TV at home
    if (type == 5) return Make(0.22, 0.40, 0.65, 2, 0.55, 1.0, 0.035, 1.0, 0.0, 0.45);   // arcade cabinet with its round glass
    return Make(0.22, 0.40, 1.0, 0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0);                      // scan lines only
}

vec3 Light(vec3 signal) { return pow(max(signal, All(0.0)), All(2.35)); }
vec3 Signal(vec3 light) { return pow(clamp(light, 0.0, 1.0), All(1.0 / 2.35)); }

GLOBAL bool g_bars_near = false;             // some of the bars are around here
GLOBAL vec3 g_beside = vec3(0.0, 0.0, 0.0);  // what a dot under the bars is taken for: the picture right next to them

vec3 Beside(vec2 at, vec3 instead)
{
    vec3 sum = All(0.0);
    float all = 0.0;
    for (int i = 0; i < 4; ++i) {
        vec2 place = at + (i == 0 ? vec2(0.24, 0.1) : i == 1 ? vec2(-0.24, -0.1) : i == 2 ? vec2(0.1, -0.24) : vec2(-0.1, 0.24)) / kDots;
        float free = 1.0 - Bars(place);
        sum += free * Picture(place);
        all += free;
    }
    return all > 0.2 ? sum / all : instead;
}
bool BarsNear(vec2 at, float wide)
{
    float most = Bars(at);
    for (int i = 0; i < 9; ++i) {
        if (i == 4) continue;
        vec2 away = vec2(float(i % 3 - 1) * wide, float(i / 3 - 1) * 1.4);
        most = max(most, max(Bars(at + away / kDots), Bars(at + away * 0.5 / kDots)));
    }
    return most > 0.02;
}

// One dot of the arcade picture, taken in four places
vec3 Dot(vec2 which)
{
    vec2 at = (clamp(which, vec2(0.0, 0.0), kDots - 1.0) + 0.5) / kDots, part = 0.24 / kDots;
    if (g_bars_near) return Light(Beside(at, g_beside));
    return Light((Picture(at + vec2(part.x, part.y * 0.4)) + Picture(at + vec2(-part.x, -part.y * 0.4)) +
                  Picture(at + vec2(part.x * 0.4, -part.y)) + Picture(at + vec2(-part.x * 0.4, part.y))) * 0.25);
}

// A line of the picture at `x` dots from the left
vec3 Line(float x, float row, Tube tube)
{
    float first = floor(x - 0.5), along = x - 0.5 - first;
    // Sides from as soft as the space between two dots to nearly hard
    float hard = mix(1.0, 3.2, tube.sharp);
    float mixed = clamp((along - 0.5) * hard + 0.5, 0.0, 1.0);
    mixed = mixed * mixed * (3.0 - 2.0 * mixed);
    vec3 left = Dot(vec2(first, row)), right = Dot(vec2(first + 1.0, row));
    vec3 light = mix(left, right, mixed);
    if (tube.sharp < 0.3) {
        vec3 around = Dot(vec2(first - 1.0, row)) * (1.0 - along) + Dot(vec2(first + 2.0, row)) * along;
        light = mix(light, around, 0.16);
    }
    return light;
}

// Brightness keeps its sharpness on such a cable, colour doesn't.
vec3 Smear(vec3 light, float x, float row, float much)
{
    const vec3 kWeights = vec3(0.299, 0.587, 0.114);
    vec3 colour = All(0.0);
    float all = 0.0;
    for (int i = -3; i <= 4; ++i) {
        float weight = exp(-0.5 * pow((float(i) - 0.7) / 1.7, 2.0));
        vec3 one = Signal(Dot(vec2(floor(x) + float(i) - 1.0, row)));
        colour += weight * (one - dot(one, kWeights));
        all += weight;
    }
    vec3 signal = Signal(light);
    float brightness = dot(signal, kWeights);
    return Light(mix(signal, brightness + colour / all, much));
}

vec3 Beam(vec2 at, Tube tube)
{
    vec2 dots = at * kDots;
    float first = floor(dots.y - 0.5);
    vec3 sum = All(0.0);
    for (int i = 0; i < 2; ++i) {
        float row = first + float(i);
        vec3 light = Line(dots.x, row, tube);
        if (tube.smear > 0.0) light = Smear(light, dots.x, row, tube.smear);
        vec3 spot = mix(All(tube.thin), All(tube.wide), pow(clamp(light, 0.0, 1.0), All(0.45)));
        float away = dots.y - 0.5 - row;
        sum += light * exp(-0.5 * away * away / (spot * spot)) / (spot * 2.5066);
    }
    return sum;
}

vec3 Glow(vec2 at)
{
    vec3 sum = All(0.0);
    float all = 0.0;
    for (int i = 0; i < 12; ++i) {  // on a spiral, near ones more
        float far = 1.0 + float(i) * 0.75, turn = float(i) * 2.399963;
        float weight = exp(-0.16 * far);
        sum += weight * Light(Picture(clamp(at + vec2(cos(turn), sin(turn)) * far / kDots, 0.0, 1.0)));
        all += weight;
    }
    return sum / all;
}

// One stripe of three: 1 on it, 0 beside it, and in between over `soft` stripes to each side, so that it doesn't flicker
float Stripe(float place, float number, float soft)
{
    return 1.0 - smoothstep(0.5 - soft, 0.5 + soft, abs(Mod(place - number + 1.0, 3.0) - 1.5));
}

vec3 Mask(vec2 screen, float high, Tube tube)
{
    if (tube.mask == 0) return All(1.0);
    // Three colours across six dots of a 4K screen, and never less than three dots
    float wide = max(3.0, floor(high / 2160.0 * 6.0 * tube.coarse + 0.5));
    float unit = wide / 3.0, soft = min(0.5, 0.5 / unit);
    vec2 at = screen / unit;
    float dark = 1.0 - tube.grain;
    vec3 on;
    if (tube.mask == 3) {
        // Round dots, each second row moved by half of the three colours
        float tall = 0.9;
        float number = floor(at.y / tall);
        at.x += Mod(number, 2.0) * 1.5;
        float down = abs(fract(at.y / tall) - 0.5) * 2.0;
        on = vec3(Stripe(at.x, 0.0, soft), Stripe(at.x, 1.0, soft), Stripe(at.x, 2.0, soft)) * mix(1.0, 0.72, down * down);
    } else {
        on = vec3(Stripe(at.x, 0.0, soft), Stripe(at.x, 1.0, soft), Stripe(at.x, 2.0, soft));
        if (tube.mask == 2) {
            // Bars across the slots, moved by half a slot from one three colours to the next
            float tall = 4.0, column = Mod(floor(at.x / 3.0), 2.0);
            float down = abs(fract(at.y / tall + column * 0.5) - 0.5) * tall;  // from the middle of a slot
            on *= mix(1.0, 0.45, smoothstep(tall * 0.5 - 0.5 - soft, tall * 0.5 - 0.5 + soft, down));
        }
    }
    return mix(All(dark), All(1.0), on);
}

// How bright each kind of mask leaves the picture on average, to make up for it
float MaskLight(Tube tube)
{
    if (tube.mask == 0) return 1.0;
    float on = tube.mask == 1 ? 0.3333 : tube.mask == 2 ? 0.3333 * 0.8625 : 0.3333 * 0.907;
    return mix(1.0 - tube.grain, 1.0, on);
}

// `at` is a place on the picture, 0 to 1; `screen` one on the monitor, in its dots; `high` how many of those the picture has from
// top to bottom. `strength` 0 to 1 goes from the plain picture to the whole filter.
vec3 Crt(vec2 at, vec2 screen, float high, int type, float strength, float bright)
{
    Tube tube = Type(type);
    vec2 place = at;
    float glass = 1.0;
    if (tube.curve > 0.0) {
        vec2 from = at * 2.0 - 1.0;
        from *= vec2(1.0, 1.0) + tube.curve * vec2(0.030, 0.042) * from.yx * from.yx;
        place = from * 0.5 + 0.5;
        // Round corners, and the edge of the glass
        vec2 size = vec2(4.0, 3.0) / 3.0, corner = abs(from) * size - (size - 0.07 * tube.curve - 0.02);
        float out_of = length(max(corner, 0.0)) - (0.07 * tube.curve + 0.02);
        glass = 1.0 - smoothstep(-0.006, 0.004, out_of);
        glass *= 1.0 - tube.corner * pow(dot(from, from) * 0.5, 1.6);
    }
    g_bars_near = BarsNear(place, tube.smear > 0.0 ? 4.5 : 1.8);
    if (g_bars_near) g_beside = Beside((floor(place * kDots) + 0.5) / kDots, Picture(place));
    vec3 light = Beam(place, tube);
    if (tube.glow > 0.0) light = mix(light, Glow(place), tube.glow);
    // White wouldn't get through a strong mask as white. The brighter, the less of it shows, as on a real tube.
    vec3 mask = Mask(screen, high, tube) / MaskLight(tube);
    vec3 full = light * mask;
    light = mix(full, light, 0.55 * smoothstep(All(0.35), All(1.0), light));
    light *= bright * glass;
    // What's too bright for the screen runs over into the other colours instead of being cut off
    float over = max(max(light.r, light.g), light.b);
    light = min(light + max(over - 1.0, 0.0) * 0.12, 1.0);
    vec3 shown = Signal(light);
    if (g_bars_near) {
        float faint = 1.06 - 0.21 * (0.5 + 0.5 * cos(place.y * kDots.y * 6.2831853));
        shown = mix(shown, min(Picture(place) * faint, 1.0) * glass, clamp(Bars(place) * 1.5, 0.0, 1.0));
    }
    return mix(Picture(at), shown, strength);
}
