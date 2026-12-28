// "Smooth": the arcade picture with round and straight outlines where it has stairs. For FILTER: SMOOTH, when no CRT filter is on.
//
// A dot's corner is cut off when the outline there runs across it. Which way it runs is told by the colours around: those along the
// outline are alike, those across aren't. This rule is the one that's known as xBR; the code is our own.
// What's finer than the arcade's dots stays as it is, and so do the life bars, names and numbers.

float Apart(vec3 a, vec3 b)
{
    vec3 off = abs(a - b);
    return dot(off, vec3(0.48, 0.32, 0.20)) + 0.5 * abs(dot(a - b, vec3(0.299, 0.587, 0.114)));
}

vec3 Smooth(vec2 at, float high)
{
    vec2 place = at * kDots, middle = floor(place) + 0.5;
    vec2 in_dot = place - middle;                            // -0.5 to 0.5
    vec2 to = vec2(in_dot.x < 0.0 ? -1.0 : 1.0, in_dot.y < 0.0 ? -1.0 : 1.0);
    vec2 in_corner = abs(in_dot);                            // 0 to 0.5, to the corner that's nearest
    vec3 plain = Picture(at);
    if (Bars(at) > 0.02) return plain;
#define AT(x, y) Picture((middle + vec2(x, y) * to) / kDots)
    vec3 e = AT(0.0, 0.0);
    // Something finer in here?
    float finer = max(max(Apart(AT(0.15, 0.15), e), Apart(AT(-0.15, 0.15), e)), max(Apart(AT(0.15, -0.15), e), Apart(AT(-0.15, -0.15), e)));
    if (finer > 0.09) return plain;

    if (max(Bars((middle + vec2(1.0, 0.0) * to) / kDots), Bars((middle + vec2(0.0, 1.0) * to) / kDots)) > 0.02) return plain;
    vec3 f = AT(1.0, 0.0), h = AT(0.0, 1.0), i = AT(1.0, 1.0);
    // Or next to it, where this corner would take its colour from?
    if (max(Apart(AT(0.85, 0.15), AT(1.15, -0.15)), Apart(AT(0.15, 0.85), AT(-0.15, 1.15))) > 0.10) return plain;
    vec3 b = AT(0.0, -1.0), c = AT(1.0, -1.0), d = AT(-1.0, 0.0), g = AT(-1.0, 1.0);
    vec3 f4 = AT(2.0, 0.0), i4 = AT(2.0, 1.0), h5 = AT(0.0, 2.0), i5 = AT(1.0, 2.0);
#undef AT
    float along = Apart(e, c) + Apart(e, g) + Apart(i, f4) + Apart(i, h5) + 4.0 * Apart(h, f);
    float across = Apart(h, d) + Apart(h, i5) + Apart(f, i4) + Apart(f, b) + 4.0 * Apart(e, i);
    if (along >= across || Apart(e, f) < 0.02 || Apart(e, h) < 0.02) return e;

    // The outline as a line through this corner: 45 degrees, or flatter or steeper when the next dots go on that way
    vec3 other = Apart(e, f) <= Apart(e, h) ? f : h;
    float flat_ = Apart(f, g), steep = Apart(h, c);
    float width = 0.75 * kDots.y / high;                     // half a dot of the screen and a little, in dots of the arcade
    float over = in_corner.x + in_corner.y - 0.5;            // how far it is over the line
    float cover = clamp(over / (1.4142 * width) * 0.5 + 0.5, 0.0, 1.0);
    if (flat_ * 2.0 <= steep && Apart(e, g) > 0.02 && Apart(e, d) < Apart(e, g)) {
        vec2 whole = in_dot * to;                            // on this side of the middle too: the line's longer
        cover = max(cover, clamp((whole.x * 0.5 + whole.y - 0.25) / (1.118 * width) * 0.5 + 0.5, 0.0, 1.0));
    }
    if (steep * 2.0 <= flat_ && Apart(e, c) > 0.02 && Apart(e, b) < Apart(e, c)) {
        vec2 whole = in_dot * to;
        cover = max(cover, clamp((whole.y * 0.5 + whole.x - 0.25) / (1.118 * width) * 0.5 + 0.5, 0.0, 1.0));
    }
    return mix(e, other, cover);
}
