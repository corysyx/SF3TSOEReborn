#version 450
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_samplerless_texture_functions : require
layout(early_fragment_tests) in;
// final_picture.hlsl for Vulkan, with the same bindings as the toolkit's translation of the game's scan line shader there.
// scripts/build_shaders.py makes src/video/final_picture_spirv.h of it.
#define CONSTANT const
#define GLOBAL

layout(set = 1, binding = 0, std140) uniform System {
    layout(offset = 0) uint flags;
    layout(offset = 176) uvec4 kept[2];  // how the pictures' colours are kept
    layout(offset = 288) vec4 factor;
} system_;
layout(set = 1, binding = 2, std140) uniform Settings { vec4 settings[3]; };  // 0 is the game's mBlendConsts; w is ours, as in the .hlsl
layout(set = 3, binding = 8) uniform sampler smoothly;
layout(set = 3, binding = 0) uniform texture2DArray picture;
layout(set = 3, binding = 4) uniform texture2DArray bars_layer;   // the game's scan lines, noise and shade otherwise
layout(set = 3, binding = 2) uniform texture2DArray bars_near;
layout(set = 3, binding = 6) uniform texture2DArray fight_near;

layout(location = 0) in vec4 base;  // xy: the place on the picture, 0 to 1
layout(location = 0) out vec4 shown_colour;

vec3 FromGamma(vec3 v)
{
    v = clamp(v, 0.0, 1.0);
    vec3 scale = mix(mix(vec3(0.0009765625), vec3(0.001953125), greaterThanEqual(v, vec3(0.25098041))),
                     mix(vec3(0.00390625), vec3(0.0078125), greaterThanEqual(v, vec3(0.75294119))), greaterThanEqual(v, vec3(0.3764706)));
    vec3 offset = mix(mix(vec3(0.0), vec3(-64.0), greaterThanEqual(v, vec3(0.25098041))),
                      mix(vec3(-256.0), vec3(-1024.0), greaterThanEqual(v, vec3(0.75294119))), greaterThanEqual(v, vec3(0.3764706)));
    vec3 whole = v * 261120.0 * scale + offset;
    return (whole + trunc(whole * scale)) * 0.0009775171;
}
vec3 ToGamma(vec3 v)
{
    v = clamp(v, 0.0, 1.0);
    vec3 scale = mix(mix(vec3(1023.0), vec3(511.5), greaterThanEqual(v, vec3(0.0625611))),
                     mix(vec3(255.75), vec3(127.875), greaterThanEqual(v, vec3(0.5004888))), greaterThanEqual(v, vec3(0.1251222)));
    vec3 offset = mix(mix(vec3(0.0), vec3(0.1254902), greaterThanEqual(v, vec3(0.0625611))),
                      mix(vec3(0.2509804), vec3(0.5019608), greaterThanEqual(v, vec3(0.5004888))), greaterThanEqual(v, vec3(0.1251222)));
    return trunc(v * scale) * 0.0039215689 + offset;
}

vec3 Picture(vec2 at)
{
    vec3 colour = textureLod(sampler2DArray(picture, smoothly), vec3(at, 0.0), 0.0).rgb;
    return (system_.kept[0].x & 3u) == 3u ? FromGamma(colour) : colour;
}

bool g_layers = false;
#define NEAR(which, at) texelFetch(which, ivec3(min(ivec2((at) * vec2(textureSize(which, 0).xy)), textureSize(which, 0).xy - 1), 0), 0).x

// How much of the bars covers this place, by the same rule as the game's shader that joins the two (PS_SF3ScaleCombineLowResHighRes)
float Bars(vec2 at)
{
    if (!g_layers) return 0.0;
    at = clamp(at, 0.0, 1.0);
    float much = textureLod(sampler2DArray(bars_layer, smoothly), vec3(at, 0.0), 0.0).w;
    if (much < 0.01) return 0.0;
    return NEAR(bars_near, at) > NEAR(fight_near, at) ? 0.0 : much;
}

CONSTANT vec2 kDots = vec2(384.0, 224.0);  // of the arcade picture
vec3 All(float value) { return vec3(value, value, value); }

#include "draw.glsl"
#include "crt.glsl"

void main()
{
    float high = 1.0 / max(abs(dFdy(base.y)), 0.00001);
    int rounded = int(floor(settings[0].w / 512.0));
    float rest = settings[0].w - float(rounded) * 512.0;
    int draw = int(floor(rest / 32.0));
    float own = rest - float(draw) * 32.0;
    g_layers = own >= 16.0;
    if (g_layers) own -= 16.0;
    int type = int(floor(own + 0.001));
    vec3 colour = Crt(base.xy, gl_FragCoord.xy, high, type, clamp((own - float(type)) * 2.0, 0.0, 1.0), 1.0, draw, rounded);
    colour *= system_.factor.x;
    if ((system_.flags & 524288u) != 0u) colour = ToGamma(colour);
    shown_colour = vec4(colour, system_.factor.x);
}
