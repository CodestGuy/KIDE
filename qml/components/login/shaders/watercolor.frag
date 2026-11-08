#version 440

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float uProgress;
    float uOpacity;
    vec4 uColor;
};

layout(binding = 1) uniform sampler2D uData;

void main()
{
    vec4 data = texture(uData, qt_TexCoord0);
    float coverage = data.r;
    float arrival = data.g;
    float density = data.b;
    // A second, finer sample of the same data map gives the wash a subtle
    // granulating/mottled surface without any runtime image generation.
    float grain = texture(uData, qt_TexCoord0 * 3.7
                          + vec2(0.11, 0.37)).b;
    float mottle = grain - 0.5;

    // R/G/B are opaque data channels: coverage, reveal time, pigment density.
    // The progress curve is front-loaded so the body snaps out as an impact;
    // a narrow feather keeps the edge crisp rather than misty.
    float p = pow(clamp(uProgress, 0.0, 1.0), 0.68);
    float feather = 0.030;
    float reveal = smoothstep(arrival - feather, arrival + feather, p);
    float baseAlpha = coverage * reveal * uOpacity * qt_Opacity;

    // A more saturated wash in dense areas; darker pigment along the dried
    // edge where the offline density map has its deposit band.
    float deposit = smoothstep(0.62, 0.96, density);
    float tone = 0.96 + 0.20 * density + 0.14 * mottle;
    vec3 color = uColor.rgb * tone;
    color = mix(color, uColor.rgb * 0.74, deposit * 0.18);
    color = mix(color, vec3(1.0), max(0.0, mottle) * 0.055 * density);

    float alpha = baseAlpha * (0.58 + 0.34 * density);
    alpha = min(1.0, alpha * (1.0 + deposit * 0.08));

    // Convert to premultiplied alpha for Qt Quick's source-over blend.
    fragColor = vec4(color * alpha, alpha);
}
