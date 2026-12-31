// The draw filters: how the arcade's 384 by 224 dots are drawn on a screen that has many more. Our own code. The rules of SCALE2X, SCALE3X,
// EAGLE and xBR are known ones: which dots next to each other are alike says where an outline runs.
// What's finer than the arcade's dots stays as it is, and so do the life bars, names and numbers.

float Apart(vec3 a, vec3 b)
{
    vec3 off = abs(a - b);
    return dot(off, vec3(0.48, 0.32, 0.20)) + 0.5 * abs(dot(a - b, vec3(0.299, 0.587, 0.114)));
}
bool Same(vec3 a, vec3 b) { return Apart(a, b) < 0.012; }
float Bright(vec3 a) { return dot(a, vec3(0.299, 0.587, 0.114)); }

// For BOLD: how dark the darkest of the four dots is that meet at each corner of the dot that DrawnOnce was at. x is the corner that's
// nearest, y the next one sideways, z the next one up or down, w the one across. Less than 0: not known.
GLOBAL vec4 g_darkest = vec4(-1.0, -1.0, -1.0, -1.0);

// 0 leaves the picture as it is, 1 smooth, 2 HD smooth, 3 scale2x, 4 scale3x, 5 eagle, 6 HQ, 7 xBR square, 8 xBR round, 9 bold, 10 blend, 11 soft
vec3 DrawnOnce(vec2 at, float high, int kind)
{
    vec3 plain = Picture(at);
    g_darkest = vec4(-1.0, -1.0, -1.0, -1.0);
    if (kind == 0 || Bars(at) > 0.02) return plain;
    vec2 place = at * kDots;
    if (kind == 10 || kind == 11) {
        // Between the middles of four dots
        vec2 first = floor(place - 0.5), along = place - 0.5 - first;
#define ON(x, y) Picture((clamp(first + vec2(x, y), vec2(0.0, 0.0), kDots - 1.0) + 0.5) / kDots)
        vec3 a = ON(0.0, 0.0), b = ON(1.0, 0.0), c = ON(0.0, 1.0), d = ON(1.0, 1.0);
#undef ON
        if (kind == 11) return mix(mix(a, b, along.x), mix(c, d, along.x), along.y);
        along = clamp((along - 0.5) * 1.7 + 0.5, 0.0, 1.0);
        // Two triangles, split along the side where the dots are alike
        if (Apart(a, d) < Apart(b, c)) return along.x > along.y ? a + (b - a) * along.x + (d - b) * along.y : a + (c - a) * along.y + (d - c) * along.x;
        return along.x + along.y < 1.0 ? a + (b - a) * along.x + (c - a) * along.y : d + (c - d) * (1.0 - along.x) + (b - d) * (1.0 - along.y);
    }
    vec2 middle = floor(place) + 0.5, in_dot = place - middle;  // -0.5 to 0.5
    float steps = kind == 7 || kind == 8 ? 4.0 : 0.0;           // drawn on a grid of its own
    if (steps > 0.0) in_dot = (floor((in_dot + 0.5) * steps) + 0.5) / steps - 0.5;
    vec2 to = vec2(in_dot.x < 0.0 ? -1.0 : 1.0, in_dot.y < 0.0 ? -1.0 : 1.0);
    vec2 in_corner = abs(in_dot);                                // 0 to 0.5, to the corner that's nearest
#define AT(x, y) Picture((middle + vec2(x, y) * to) / kDots)
    vec3 e = AT(0.0, 0.0);
    float finer = max(max(Apart(AT(0.15, 0.15), e), Apart(AT(-0.15, 0.15), e)), max(Apart(AT(0.15, -0.15), e), Apart(AT(-0.15, -0.15), e)));
    if (finer > 0.09) return plain;
    if (max(Bars((middle + vec2(1.0, 0.0) * to) / kDots), Bars((middle + vec2(0.0, 1.0) * to) / kDots)) > 0.02) return plain;
    vec3 f = AT(1.0, 0.0), h = AT(0.0, 1.0), i = AT(1.0, 1.0), b = AT(0.0, -1.0), c = AT(1.0, -1.0), d = AT(-1.0, 0.0), g = AT(-1.0, 1.0);
    if (kind == 9) {
        float be = Bright(e), bf = Bright(f), bh = Bright(h), bb = Bright(b), bd = Bright(d);
        g_darkest = min(vec4(be, be, be, be), vec4(min(min(bf, bh), Bright(i)), min(min(bd, bh), Bright(g)), min(min(bf, bb), Bright(c)),
                                                   min(min(bd, bb), Bright(AT(-1.0, -1.0)))));
    }

    if (kind == 3) return Same(f, h) && !Same(f, b) && !Same(h, d) ? f : e;
    if (kind == 5) return Same(f, h) && Same(f, i) ? f : e;
    if (kind == 4) {
        bool side = in_corner.x > 0.1667, down = in_corner.y > 0.1667;
        if (Same(b, h) || Same(d, f)) return e;
        if (side && down) return Same(f, h) ? f : e;
        if (side) return (Same(f, h) && !Same(e, c)) || (Same(f, b) && !Same(e, i)) ? f : e;
        if (down) return (Same(h, f) && !Same(e, g)) || (Same(h, d) && !Same(e, i)) ? h : e;
        return e;
    }

    // Shades that are nearly alike run into each other; outlines don't.
    vec3 shade = e;
    if (kind == 2 || kind == 6 || kind == 9) {
        float near = kind == 6 ? 0.16 : kind == 2 ? 0.22 : 0.11;
        vec3 f0 = mix(f, e, smoothstep(near * 0.6, near, Apart(e, f))), h0 = mix(h, e, smoothstep(near * 0.6, near, Apart(e, h)));
        vec3 i0 = mix(i, (f0 + h0) * 0.5, smoothstep(near * 0.6, near, Apart(e, i)));
        shade = mix(mix(e, f0, in_corner.x), mix(h0, i0, in_corner.x), in_corner.y);
    }
    vec3 f4 = AT(2.0, 0.0), i4 = AT(2.0, 1.0), h5 = AT(0.0, 2.0), i5 = AT(1.0, 2.0);
    float width = 0.75 * kDots.y / high;                     // half a dot of the screen and a little, in dots of the arcade
    if (steps > 0.0) width = 0.02;
    if (kind == 6) width = 0.22;                             // a soft outline

    float cover = 0.0;
    vec3 other = e;
    bool finer_near = max(Apart(AT(0.85, 0.15), AT(1.15, -0.15)), Apart(AT(0.15, 0.85), AT(-0.15, 1.15))) > 0.10;
#undef AT
    float along = Apart(e, c) + Apart(e, g) + Apart(i, f4) + Apart(i, h5) + 4.0 * Apart(h, f);
    float across = Apart(h, d) + Apart(h, i5) + Apart(f, i4) + Apart(f, b) + 4.0 * Apart(e, i);
    if (!finer_near && along < across && Apart(e, f) >= 0.02 && Apart(e, h) >= 0.02) {
        // The outline as a line through this corner: 45 degrees, or flatter or steeper when the next dots go on that way
        other = Apart(e, f) <= Apart(e, h) ? f : h;
        cover = clamp((in_corner.x + in_corner.y - 0.5) / (1.4142 * width) * 0.5 + 0.5, 0.0, 1.0);
        float flat_ = Apart(f, g), steep = Apart(h, c);
        vec2 whole = in_dot * to;
        if (kind != 7 && flat_ * 2.0 <= steep && Apart(e, g) > 0.02 && Apart(e, d) < Apart(e, g))
            cover = max(cover, clamp((whole.x * 0.5 + whole.y - 0.25) / (1.118 * width) * 0.5 + 0.5, 0.0, 1.0));
        if (kind != 7 && steep * 2.0 <= flat_ && Apart(e, c) > 0.02 && Apart(e, b) < Apart(e, c))
            cover = max(cover, clamp((whole.y * 0.5 + whole.x - 0.25) / (1.118 * width) * 0.5 + 0.5, 0.0, 1.0));
    }
    vec3 shown = mix(shade, other, cover);
    return shown;
}

vec3 Drawn(vec2 at, float high, int kind)
{
    // BOLD has ink: what's much darker reaches a quarter of a dot further, on all sides. So it's the darkest of five pictures. One of
    // them is made of the place itself and the four dots at its corner, and can't be darker than those. Mostly none of them is much
    // darker, and then that picture isn't made.
    vec3 shown = All(0.0), ink = All(0.0);
    float bright = 0.0;
    vec4 darkest = vec4(-1.0, -1.0, -1.0, -1.0);
    vec2 in_dot = fract(at * kDots) - 0.5;
    for (int i = 0; i < 5; ++i) {
        vec2 away = i == 0 ? vec2(0.0, 0.0) : i == 1 ? vec2(0.27, 0.0) : i == 2 ? vec2(-0.27, 0.0) : i == 3 ? vec2(0.0, 0.27) : vec2(0.0, -0.27);
        vec2 beside = at + away / kDots;
        if (i > 0) {
            vec2 reach = abs(in_dot) + away * vec2(in_dot.x < 0.0 ? -1.0 : 1.0, in_dot.y < 0.0 ? -1.0 : 1.0);
            float least = reach.x < 0.0 ? (reach.y < 0.0 ? darkest.w : darkest.y) : (reach.y < 0.0 ? darkest.z : darkest.x);
            if (bright - min(least, Bright(Picture(beside))) <= 0.12) continue;
        }
        vec3 one = DrawnOnce(beside, high, kind);
        if (i == 0) {
            shown = one;
            ink = one;
            bright = Bright(one);
            darkest = g_darkest;
            if (kind != 9 || Bars(at) > 0.02) break;
        } else {
            ink = mix(ink, min(ink, one), smoothstep(0.12, 0.26, bright - Bright(one)));
        }
    }
    return ink;
}
