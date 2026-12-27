/* The PS2 colour filter of Proper Shaders 12-26 (ColorFilterPS2 in RockstarFilters.psfx), with an optional correction
 * for spots that are brighter than the filter can show, such as street lamps at night.
 *
 * The filter multiplies each colour by a tint. At night the tint is about 0.8 for red and 2.3 for blue, so in the soft
 * glow around a lamp blue and green reach their maximum long before red, and the glow turns into a flat cyan disc.
 * There are two kinds of correction. With the hotspot kind, a pixel keeps its tint until its strongest colour reaches
 * a start level. Above that, we compress it smoothly and fade it to white. With the whole-picture kind, the tint gets
 * weaker as a pixel gets brighter, over the whole range, so white stays white.
 *
 * AppRecipes.ProperShadersFilters.asi sends the correction in the alpha of g_vColor1, which the original shader
 * does not use: 2 times the number of the correction below, plus its strength from 0 to 1. Any value below 2 gives the
 * original filter. The numbers are those of enum Highlights in filters.c, and the registers are those of the original
 * shader. */
#define HOTSPOTS 1
#define HOTSPOTS_WHITE 2
#define HOTSPOTS_SMALL 3
#define WHOLE 4
#define WHOLE_WHITE 5

sampler2D SourceSampler : register(s0);
float4 g_vSourceScale : register(c0);
float4 g_vColor1 : register(c1);
float4 g_vColor2 : register(c2);
float g_fIntensity : register(c3);
float4 g_vLayerShift : register(c4);

float strongest(float3 c) { return max(c.r, max(c.g, c.b)); }

float4 main(float2 uv : TEXCOORD0) : COLOR0 {
    float2 shifted = saturate(uv + lerp(g_vLayerShift.xy, g_vLayerShift.zw, uv));
    float3 layer = tex2D(SourceSampler, shifted * g_vSourceScale.xy).rgb;
    float3 source = tex2D(SourceSampler, saturate(uv) * g_vSourceScale.xy).rgb;
    float3 original = lerp(source, saturate(2 * source * g_vColor1.rgb), g_fIntensity) +
                      saturate(2 * layer * g_vColor2.rgb) * g_vColor2.a * g_fIntensity;

    float number = floor(g_vColor1.a / 2);
    float strength = number < 1 ? 0 : saturate(g_vColor1.a - 2 * number);

    /* The same filter without its limits. */
    float3 second = 2 * g_vColor2.rgb * g_vColor2.a * g_fIntensity;
    float3 first = lerp(1, 2 * g_vColor1.rgb, g_fIntensity);
    float3 tint = first + second;
    float3 tinted = source * first + layer * second;

    float start = number == HOTSPOTS_SMALL ? 0.5 : 0.8;
    float top = strongest(tinted);
    float white = max(strongest(tint), 1.001);
    float over = saturate((top - start) / (white - start));
    float level = start + (1 - start) * (1 - pow(1 - over, (white - start) / (1 - start)));
    float3 hotspots = lerp(tinted * level / max(top, 0.0001), level, number == HOTSPOTS_WHITE ? sqrt(over) : over);
    hotspots = top > start ? hotspots : original;

    float3 whole = 1 - pow(1 - saturate(source), tint);
    if (number == WHOLE_WHITE) whole = lerp(whole, saturate(source), smoothstep(0.25, 0.85, strongest(source)));

    /* The original filter goes above 1 in the middle of a lamp, and we keep that brightness. */
    float3 corrected = number >= WHOLE ? whole : hotspots;
    corrected += max(min(original.r, min(original.g, original.b)) - 1, 0);

    return float4(lerp(original, corrected, strength), 1);
}
