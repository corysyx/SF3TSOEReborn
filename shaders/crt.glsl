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
    vec2 bend;         // which sides are round: both, or as on a Trinitron only from left to right
    float lines;       // for each of the arcade's: 2 on a monitor that draws each twice
    int look;          // 0 usual, 1 round dots of light, 2 a handheld's panel, 3 black and white
};

float Mod(float value, float by) { return value - by * floor(value / by); }

Tube Make(float thin, float wide, float sharp, int mask, float grain, float coarse, float glow, float curve, float smear, float corner)
{
    Tube tube;
    tube.thin = thin; tube.wide = wide; tube.sharp = sharp; tube.mask = mask; tube.grain = grain;
    tube.coarse = coarse; tube.glow = glow; tube.curve = curve; tube.smear = smear; tube.corner = corner;
    tube.bend = vec2(1.0, 1.0); tube.lines = 1.0; tube.look = 0;
    return tube;
}
Tube With(Tube tube, vec2 bend, float lines, int look)
{
    tube.bend = bend; tube.lines = lines; tube.look = look;
    return tube;
}

Tube Type(int type)
{
    if (type == 1) return Make(0.235, 0.42, 0.60, 2, 0.55, 1.0, 0.10, 0.0, 0.0, 0.0);    // arcade monitor
    if (type == 2) return Make(0.21, 0.38, 0.80, 1, 0.55, 1.0, 0.05, 0.0, 0.0, 0.0);    // Trinitron, a studio monitor
    if (type == 3) return Make(0.235, 0.42, 0.60, 3, 0.60, 1.0, 0.08, 0.0, 0.0, 0.0);    // dot mask
    if (type == 4) return Make(0.27, 0.45, 0.32, 2, 0.45, 1.34, 0.045, 0.55, 0.75, 0.25); // TV at home
    if (type == 5) return Make(0.22, 0.40, 0.65, 2, 0.55, 1.0, 0.035, 1.0, 0.0, 0.45);   // arcade cabinet with its round glass
    if (type == 7) return Make(0.34, 0.50, 0.75, 2, 0.28, 1.0, 0.04, 0.0, 0.0, 0.0);    // light: a little of everything
    if (type == 8) return Make(0.17, 0.27, 0.95, 3, 0.45, 1.0, 0.02, 0.0, 0.0, 0.0);    // CGA: hard dots and black gaps
    if (type == 9) return With(Make(0.24, 0.42, 0.9, 1, 0.40, 0.75, 0.03, 0.0, 0.0, 0.0), vec2(1.0, 1.0), 2.0, 0);  // VGA: each line twice
    if (type == 10) return With(Make(0.21, 0.34, 0.5, 0, 0.0, 1.0, 0.05, 0.0, 0.0, 0.0), vec2(1.0, 1.0), 1.0, 1);   // dots of light
    if (type == 11) return With(Make(0.23, 0.42, 0.6, 1, 0.50, 1.34, 0.05, 1.3, 0.0, 0.2), vec2(0.0, 1.0), 1.0, 0); // Trinitron TV
    if (type == 12) return Make(0.31, 0.50, 0.20, 2, 0.50, 2.0, 0.09, 1.7, 1.0, 0.65);  // an old TV on an aerial
    if (type == 13) return With(Make(0.5, 0.5, 1.0, 0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0), vec2(1.0, 1.0), 1.0, 2);      // handheld
    if (type == 14) return With(Make(0.25, 0.44, 0.45, 0, 0.0, 1.0, 0.09, 1.3, 0.0, 0.5), vec2(1.0, 1.0), 1.0, 3);  // black and white
    return Make(0.22, 0.40, 1.0, 0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0);                      // scan lines only
}

vec3 Light(vec3 signal) { return pow(max(signal, All(0.0)), All(2.35)); }
vec3 Signal(vec3 light) { return pow(clamp(light, 0.0, 1.0), All(1.0 / 2.35)); }

GLOBAL bool g_bars_near = false;             // some of the bars are around here
GLOBAL float g_least = 0.0;                  // nothing of the newer tubes is finer than this, in dots of the arcade: about a dot of the screen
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
        if (most > 0.02) break;  // found: no need to look on
        if (i == 4) continue;
        vec2 away = vec2(float(i % 3 - 1) * wide, float(i / 3 - 1) * 1.4);
        most = max(most, max(Bars(at + away / kDots), Bars(at + away * 0.5 / kDots)));
    }
    return most > 0.02;
}

// One dot of the arcade picture. Next to the bars it's taken in four places, without what's under them. So it is when the bars' layer
// isn't known, as they're finer than a dot. Elsewhere a dot is one colour, and one place says it.
vec3 Dot(vec2 which)
{
    vec2 at = (clamp(which, vec2(0.0, 0.0), kDots - 1.0) + 0.5) / kDots;
    if (g_layers && !g_bars_near) return Light(Picture(at));
    vec3 sum = All(0.0);
    float all = 0.0;
    for (int i = 0; i < 4; ++i) {
        vec2 place = at + (i == 0 ? vec2(0.24, 0.096) : i == 1 ? vec2(-0.24, -0.096) : i == 2 ? vec2(0.096, -0.24) : vec2(-0.096, 0.24)) / kDots;
        float free = g_bars_near ? 1.0 - Bars(place) : 1.0;
        sum += free * Picture(place);
        all += free;
    }
    return Light(all > 0.2 ? sum / all : g_beside);
}

// A line of the picture at `x` dots from the left
vec3 Line(float x, float row, Tube tube)
{
    float first = floor(x - 0.5), along = x - 0.5 - first;
    // Sides from as soft as the space between two dots to nearly hard
    float hard = mix(1.0, 3.2, tube.sharp);
    float mixed = clamp((along - 0.5) * hard + 0.5, 0.0, 1.0);
    mixed = mixed * mixed * (3.0 - 2.0 * mixed);
    // The two dots it's between, and for a soft picture a little of the two beside them
    bool soft = tube.sharp < 0.3;
    vec3 light = All(0.0);
    for (int i = 0; i < 4; ++i) {
        if (i > 1 && !soft) break;
        float weight = i == 0 ? 1.0 - mixed : i == 1 ? mixed : i == 2 ? 0.16 * (1.0 - along) : 0.16 * along;
        if (i < 2 && soft) weight *= 0.84;
        light += weight * Dot(vec2(first + (i == 0 ? 0.0 : i == 1 ? 1.0 : i == 2 ? -1.0 : 2.0), row));
    }
    return light;
}

// Brightness keeps its sharpness on such a cable, colour doesn't. The colour comes from eight dots and is soft, so each is taken in one
// place only.
vec3 Smear(vec3 light, float x, float row, float much)
{
    const vec3 kWeights = vec3(0.299, 0.587, 0.114);
    vec3 colour = All(0.0);
    float all = 0.0;
    for (int i = -3; i <= 4; ++i) {
        float weight = exp(-0.5 * pow((float(i) - 0.7) / 1.7, 2.0));
        vec2 at = (clamp(vec2(floor(x) + float(i) - 1.0, row), vec2(0.0, 0.0), kDots - 1.0) + 0.5) / kDots;
        vec3 one = Picture(at);
        if (g_bars_near) one = mix(g_beside, one, 1.0 - Bars(at));
        colour += weight * (one - dot(one, kWeights));
        all += weight;
    }
    vec3 signal = Signal(light);
    float brightness = dot(signal, kWeights);
    return Light(mix(signal, brightness + colour / all, much));
}

// The panel of a handheld: each dot is a small window of red, green and blue with a gap around
vec3 Panel(vec2 at, vec3 light)
{
    vec2 in_dot = fract(at * kDots);
    // On a small screen the gaps are wider and not as dark, and the three colours fade. Else the pattern would beat with the screen's dots.
    vec2 soft = min(max(vec2(0.10, 0.12), vec2(1.4, 1.4) * g_least), vec2(0.5, 0.5));
    vec2 gaps = smoothstep(vec2(0.0, 0.0), soft, in_dot) * smoothstep(vec2(0.0, 0.0), soft, 1.0 - in_dot);
    float open = (1.0 - soft.x) * (1.0 - soft.y), least = (0.9806 - 1.12 * open) / (1.0 - open);  // as bright as with the finest gaps
    vec3 parts = vec3(1.0 - smoothstep(0.28, 0.42, in_dot.x), smoothstep(0.26, 0.38, in_dot.x) * (1.0 - smoothstep(0.62, 0.74, in_dot.x)), smoothstep(0.58, 0.72, in_dot.x));
    parts = mix(All(0.357), parts, clamp(0.5 / g_least - 1.5, 0.0, 1.0));
    return light * mix(least, 1.12, gaps.x * gaps.y) * mix(All(0.80), All(1.36), parts);
}

// `drawn`: there's a draw filter, and `fine` is its picture here
vec3 Beam(vec2 at, bool drawn, vec3 fine, Tube tube)
{
    if (tube.look == 2) return Panel(at, drawn ? fine : Dot(floor(at * kDots)));
    // With a draw filter the beam has that picture, which is finer than the arcade's lines. So the outlines are round under the lines too.
    vec2 dots = at * kDots;
    bool twice = tube.lines > 1.0;
    float first = twice ? floor(dots.y) : floor(dots.y - 0.5);
    vec3 sum = All(0.0);
    for (int i = 0; i < 2; ++i) {
        float row = first + float(i);
        vec3 light = drawn ? fine : Line(dots.x, row, tube);
        if (twice) {
            float place = dots.y * tube.lines, away = place - floor(place) - 0.5;
            vec3 spot = max(mix(All(tube.thin), All(tube.wide), pow(clamp(light, 0.0, 1.0), All(0.45))), All(g_least));
            for (int j = -1; j <= 1; ++j) sum += exp(-0.5 * (away - float(j)) * (away - float(j)) / (spot * spot));
            return light * sum / (spot * 2.5066);
        }
        if (tube.smear > 0.0) light = Smear(light, dots.x, row, tube.smear);
        vec3 spot = max(mix(All(tube.thin), All(tube.wide), pow(clamp(light, 0.0, 1.0), All(0.45))), All(g_least));
        float away = dots.y - 0.5 - row;
        sum += light * exp(-0.5 * away * away / (spot * spot)) / (spot * 2.5066);
    }
    if (tube.look == 1) {
        float side = fract(dots.x) - 0.5;
        vec3 wide = max(mix(All(0.19), All(0.33), pow(clamp(sum, 0.0, 1.0), All(0.45))), All(g_least));
        vec3 round_ = (exp(-0.5 * side * side / (wide * wide)) + exp(-0.5 * (1.0 - abs(side)) * (1.0 - abs(side)) / (wide * wide))) / (wide * 2.5066);
        sum *= round_;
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
        // Round dots, each second row moved by half of the three colours. Where a row is less than two dots of the screen it's one of
        // them, evenly bright, on the newer tubes: rows of 0.9 or 1.2 beat with the screen's dots and the picture's lines.
        bool even = unit < 1.5 && g_least > 0.0;
        float tall = even ? 1.0 / unit : 0.9;
        float number = floor(at.y / tall);
        at.x += Mod(number, 2.0) * 1.5;
        float down = abs(fract(at.y / tall) - 0.5) * 2.0;
        on = vec3(Stripe(at.x, 0.0, soft), Stripe(at.x, 1.0, soft), Stripe(at.x, 2.0, soft)) * (even ? 0.907 : mix(1.0, 0.72, down * down));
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
// top to bottom. `strength` 0 to 1 goes from the picture without a tube to the whole filter. `draw` is a draw filter, which comes first.
// `type` 0 is no tube: the picture alone. `rounded` is how round the glass is: 0 as the tube has it, 1 flat, 2 a little, 3 as an arcade
// cabinet, 4 much. That's for no tube as well.
vec3 Crt(vec2 at, vec2 screen, float high, int type, float strength, float bright, int draw, int rounded)
{
    Tube tube = Type(type);
    float curve = type == 0 ? 0.0 : tube.curve, dark = type == 0 ? 0.0 : tube.corner;
    if (rounded == 1) dark = 0.0;
    if (rounded > 1 && type == 0) dark = 0.2;
    if (rounded > 0) curve = rounded == 1 ? 0.0 : rounded == 2 ? 0.5 : rounded == 3 ? 1.0 : 1.9;
    vec2 place = at;
    float glass = 1.0;
    if (curve > 0.0) {
        vec2 from = at * 2.0 - 1.0;
        from *= vec2(1.0, 1.0) + curve * vec2(0.030, 0.042) * tube.bend * from.yx * from.yx;
        place = from * 0.5 + 0.5;
        // Round corners, and the edge of the glass
        vec2 size = vec2(4.0, 3.0) / 3.0, corner = abs(from) * size - (size - 0.07 * curve - 0.02);
        float out_of = length(max(corner, 0.0)) - (0.07 * curve + 0.02);
        glass = 1.0 - smoothstep(-0.006, 0.004, out_of);
        glass *= 1.0 - dark * pow(dot(from, from) * 0.5, 1.6);
    }
    g_least = type > 6 ? 0.9 * kDots.y / high : 0.0;  // the six older tubes stay as they were
    g_bars_near = type > 0 && BarsNear(place, tube.smear > 0.0 ? 4.5 : 1.8);
    bool drawn = draw > 0 && !g_bars_near;
    // The picture without a tube, on the same glass. It's made in this one place only: it is the largest part of the shader.
    vec3 plain = All(0.0);
    if (type == 0 || drawn || strength < 0.99) plain = Drawn(place, high, draw);
    if (type == 0) return plain * glass;
    if (g_bars_near) g_beside = Beside((floor(place * kDots) + 0.5) / kDots, Picture(place));
    vec3 light = Beam(place, drawn, Light(plain), tube);
    if (tube.glow > 0.0) light = mix(light, Glow(place), tube.glow);
    // White wouldn't get through a strong mask as white. The brighter, the less of it shows, as on a real tube.
    vec3 mask = Mask(screen, high, tube) / MaskLight(tube);
    vec3 full = light * mask;
    light = mix(full, light, 0.55 * smoothstep(All(0.35), All(1.0), light));
    if (tube.look == 3) light = dot(light, vec3(0.299, 0.587, 0.114)) * vec3(0.93, 1.0, 1.06);
    light *= bright * glass;
    // What's too bright for the screen runs over into the other colours instead of being cut off
    float over = max(max(light.r, light.g), light.b);
    light = min(light + max(over - 1.0, 0.0) * 0.12, 1.0);
    vec3 shown = Signal(light);
    if (g_bars_near) {
        float faint = 1.06 - 0.21 * (0.5 + 0.5 * cos(place.y * kDots.y * 6.2831853));
        shown = mix(shown, min(Picture(place) * faint, 1.0) * glass, clamp(Bars(place) * 1.5, 0.0, 1.0));
    }
    if (strength >= 0.99) return shown;
    return mix(plain * glass, shown, strength);
}
