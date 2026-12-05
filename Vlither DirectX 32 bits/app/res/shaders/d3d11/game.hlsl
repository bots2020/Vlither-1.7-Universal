// Direct3D 11 translations of the Vlither 1.7 GLSL shaders.
// Input semantics 0..n follow the locations in the original vertex shaders.
cbuffer Global : register(b0) { column_major float4x4 projection; };
Texture2D image_texture : register(t0);
SamplerState image_sampler : register(s0);

struct VertexOut {
    float4 position : SV_POSITION;
    float4 color : COLOR0;
    float2 uv : TEXCOORD0;
    float shadow : TEXCOORD1;
    float eye : TEXCOORD2;
};
struct BDInput { float2 position : POSITION0; float3 circ : INSTANCE0; float3 color : INSTANCE1; };
struct BPInput { float2 position : POSITION0; float4 circ : INSTANCE0; float2 ratios : INSTANCE1; float4 color : INSTANCE2; float shadow : INSTANCE3; float eye : INSTANCE4; };
struct FoodInput { float2 position : POSITION0; float3 circ : INSTANCE0; float2 ratios : INSTANCE1; float4 color : INSTANCE2; };
struct SpriteInput { float2 position : POSITION0; float4 rect : INSTANCE0; float2 ratios : INSTANCE1; float4 uv_rect : INSTANCE2; float4 color : INSTANCE3; };
struct TextInput { float2 position : POSITION0; float3 transform : INSTANCE0; float4 uv_rect : INSTANCE1; float4 color : INSTANCE2; };
struct MapInput { float2 position : POSITION0; float3 transform : INSTANCE0; float3 color : INSTANCE1; float usage : INSTANCE2; };

float2 rotate_point(float2 p, float2 ratios) {
    return float2(p.x * ratios.y - p.y * ratios.x, p.x * ratios.x + p.y * ratios.y);
}
VertexOut bd_vs(BDInput i) {
    VertexOut o = (VertexOut)0;
    o.position = mul(projection, float4((i.position * 2 - 1) * i.circ.z + i.circ.xy, 0, 1));
    o.color = float4(i.color, 1); o.uv = i.position; return o;
}
float4 bd_ps(VertexOut i) : SV_TARGET {
    float l = length(i.uv * 2 - 1);
    return i.color * (1 - step(0, 0.5 * 0.98 - l));
}
VertexOut bp_vs(BPInput i) {
    VertexOut o = (VertexOut)0;
    float2 p = rotate_point(i.position * i.circ.w - i.circ.w * 0.5, i.ratios) + i.circ.w * 0.5;
    o.position = mul(projection, float4(p + i.circ.xy, i.circ.z, 1));
    o.color = i.color; o.uv = i.position; o.shadow = i.shadow; o.eye = i.eye; return o;
}
float4 bp_ps(VertexOut i) : SV_TARGET {
    float l = length(i.uv * 2 - 1), f = 1 - l;
    if (i.shadow > 1.5) {
        float glow = saturate(1 - l / 0.8);
        return float4(i.color.rgb, i.color.a * 0.2 * (1 - cos(3.14159265359 * glow)));
    }
    float opacity = smoothstep(0, 0.07, f);
    if (opacity == 0) discard;
    float4 shadow_col = i.color * (f + f * f * f);
    float v = pow(saturate(1 - abs(i.uv.y - 0.5) / 0.5), 0.35);
    v += (1 - l / 2 - v) * 0.375; v *= 1.22 - 0.44 * i.uv.x / 7;
    float4 eye_col = i.color; eye_col.a *= opacity;
    return lerp(lerp(float4(i.color.rgb * v, i.color.a * opacity), shadow_col, i.shadow), eye_col, i.eye);
}
VertexOut food_vs(FoodInput i) {
    VertexOut o = (VertexOut)0;
    float2 p = rotate_point(i.position * i.circ.z - i.circ.z * 0.5, i.ratios) + i.circ.z * 0.5;
    o.position = mul(projection, float4(p + i.circ.xy, 0, 1)); o.color = i.color; o.uv = i.position; return o;
}
float4 food_ps(VertexOut i) : SV_TARGET {
    float l = length(i.uv * 2 - 1), n = 1 - l;
    float f = smoothstep(0, 0.2, 1 - l * 4), v = step(0, n) - f;
    return i.color * f + v * i.color * n * 0.65;
}
VertexOut sprite_vs(SpriteInput i) {
    VertexOut o = (VertexOut)0;
    float2 p = rotate_point(i.position * i.rect.zw - i.rect.zw * 0.5, i.ratios) + i.rect.zw * 0.5;
    o.position = mul(projection, float4(p + i.rect.xy, 0, 1));
    o.color = i.color; o.uv = i.position * i.uv_rect.zw + i.uv_rect.xy; return o;
}
VertexOut text_vs(TextInput i) {
    VertexOut o = (VertexOut)0;
    o.position = mul(projection, float4(i.position * i.transform.z + i.transform.xy, 0, 1));
    o.color = i.color; o.uv = i.position * i.uv_rect.zw + i.uv_rect.xy; return o;
}
float4 texture_ps(VertexOut i) : SV_TARGET { return i.color * image_texture.Sample(image_sampler, i.uv); }
VertexOut mm_vs(MapInput i) {
    VertexOut o = (VertexOut)0;
    o.position = mul(projection, float4(i.position * i.transform.z + i.transform.xy, 0, 1));
    o.color = float4(i.color, 1); o.uv = i.position; o.shadow = i.usage; return o;
}
float4 mm_ps(VertexOut i) : SV_TARGET {
    float m = image_texture.Sample(image_sampler, i.shadow * i.uv).r;
    float l = length(i.uv * 2 - 1), c = step(0, 1 - l);
    float b = smoothstep(0, 0.01, 1 - l) - smoothstep(0, 0.01, 0.985 - l);
    float o = m * 0.45;
    float4 color = c * float4(0.05 + o, 0.05 + o, 0.05 + o, 1) + b * float4(0.3, 0.3, 0.3, 1);
    color.a *= 0.7; return color;
}
