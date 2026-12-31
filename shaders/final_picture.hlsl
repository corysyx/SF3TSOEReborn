// The last step of a fight's picture: our draw and CRT filters, in the place of the game's own scan line shader
// (PS_SF3Scanline, 3CA0229867680A80). For Direct3D 12, with the same inputs as the toolkit's translation of that shader.
// scripts/build_shaders.py makes src/video/final_picture_shader.h of it.
#define vec2 float2
#define vec3 float3
#define vec4 float4
#define mix lerp
#define fract frac
#define CONSTANT static const
#define GLOBAL static

cbuffer System : register(b0) { uint4 system_[16]; };       // the toolkit's: 0 flags, 11 how colours are kept, 15 a factor
cbuffer Settings : register(b1) { float4 settings[3]; };    // 0 is the game's mBlendConsts; w is ours: CRT filter + strength / 2,
                                                            // 16 more when the bars' pictures are bound, 32 times the draw filter
                                                            // and 512 times how round the glass is
// 0: y the sampler, z the picture. 2: x the layer of the bars, w how near the fight is; 1: y how near the bars are.
// The game has its scan lines, noise and shade in those three; video/crt_filter.cpp puts ours there.
cbuffer Where : register(b4) { uint4 where_[4]; };
Texture2DArray<float4> pictures[] : register(t0, space1);
SamplerState samplers[] : register(s0);

// The console's own gamma in four straight pieces, for pictures that are marked so
vec3 FromGamma(vec3 v)
{
    v = saturate(v);
    vec3 scale = v >= 0.3764706 ? (v >= 0.75294119 ? 0.0078125 : 0.00390625) : (v >= 0.25098041 ? 0.001953125 : 0.0009765625);
    vec3 offset = v >= 0.3764706 ? (v >= 0.75294119 ? -1024.0 : -256.0) : (v >= 0.25098041 ? -64.0 : 0.0);
    vec3 whole = v * 261120.0 * scale + offset;
    return (whole + trunc(whole * scale)) * 0.0009775171;
}
vec3 ToGamma(vec3 v)
{
    v = saturate(v);
    vec3 scale = v >= 0.1251222 ? (v >= 0.5004888 ? 127.875 : 255.75) : (v >= 0.0625611 ? 511.5 : 1023.0);
    vec3 offset = v >= 0.1251222 ? (v >= 0.5004888 ? 0.5019608 : 0.2509804) : (v >= 0.0625611 ? 0.1254902 : 0.0);
    return trunc(v * scale) * 0.0039215689 + offset;
}

vec3 Picture(vec2 at)
{
    vec3 colour = pictures[where_[0].z].SampleLevel(samplers[where_[0].y], vec3(at, 0.0), 0.0).rgb;
    return (system_[11].x & 3) == 3 ? FromGamma(colour) : colour;
}

static bool g_layers = false;

float Near(uint number, vec2 at)
{
    uint wide, high, layers;
    pictures[number].GetDimensions(wide, high, layers);
    return pictures[number].Load(int4(min(uint2(at * vec2(wide, high)), uint2(wide - 1, high - 1)), 0, 0)).x;
}

// How much of the bars covers this place, by the same rule as the game's shader that joins the two (PS_SF3ScaleCombineLowResHighRes)
float Bars(vec2 at)
{
    if (!g_layers) return 0.0;
    at = saturate(at);
    float much = pictures[where_[2].x].SampleLevel(samplers[where_[0].y], vec3(at, 0.0), 0.0).w;
    if (much < 0.01) return 0.0;
    return Near(where_[1].y, at) > Near(where_[2].w, at) ? 0.0 : much;
}

CONSTANT vec2 kDots = vec2(384.0, 224.0);  // of the arcade picture
vec3 All(float value) { return vec3(value, value, value); }

#include "draw.glsl"
#include "crt.glsl"

struct Input {
    linear float4 base : TEXCOORD0;  // xy: the place on the picture, 0 to 1
    linear float4 lines : TEXCOORD1;
    linear float4 noise : TEXCOORD2;
    linear float4 red : TEXCOORD3;
    linear float4 blue : TEXCOORD4;
    float4 screen : SV_Position;
};

[earlydepthstencil]
float4 main(Input input) : SV_Target0
{
    float high = 1.0 / max(abs(ddy(input.base.y)), 0.00001);
    int rounded = int(floor(settings[0].w / 512.0));
    float rest = settings[0].w - float(rounded) * 512.0;
    int draw = int(floor(rest / 32.0));
    float own = rest - float(draw) * 32.0;
    g_layers = own >= 16.0;
    if (g_layers) own -= 16.0;
    int type = int(floor(own + 0.001));
    vec3 colour = Crt(input.base.xy, input.screen.xy, high, type, saturate((own - type) * 2.0), 1.0, draw, rounded);
    float factor = asfloat(system_[15].x);
    colour *= factor;
    if (system_[0].x & (1u << 10)) colour = ToGamma(colour);
    return float4(colour, factor);
}
