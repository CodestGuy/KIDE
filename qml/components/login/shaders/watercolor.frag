#version 440

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float uProgress;
    float uOpacity;
    float uDetailProgress;
    vec4 uColor;
};

layout(binding = 1) uniform sampler2D uData;
layout(binding = 2) uniform sampler2D uDetail;

void main()
{
    vec4 bodyData = texture(uData, qt_TexCoord0);
    vec4 detailData = texture(uDetail, qt_TexCoord0);

    // The body texture contains only the central connected pigment mass.
    // The detail texture contains every disconnected island; its green
    // channel gives each island a random slot in the short follow-up window.
    float bodyFront = pow(clamp(uProgress, 0.0, 1.0), 0.68);
    float detailFront = pow(clamp(uDetailProgress, 0.0, 1.0), 0.82);
    float feather = 0.030;
    float bodyMask = bodyData.r * smoothstep(bodyData.g - feather,
                                             bodyData.g + feather, bodyFront);
    float detailMask = detailData.r * smoothstep(detailData.g - 0.020,
                                                 detailData.g + 0.020, detailFront);
    float coverage = max(bodyMask, detailMask);
    float density = max(bodyData.b * bodyMask, detailData.b * detailMask);

    // A second, finer sample gives the wash a subtle granulating surface
    // without any runtime image generation.
    float grain = max(texture(uData, qt_TexCoord0 * 3.7
                              + vec2(0.11, 0.37)).b,
                      texture(uDetail, qt_TexCoord0 * 3.7
                              + vec2(0.11, 0.37)).b);
    float mottle = grain - 0.5;

    // R/G/B are opaque data channels: coverage, reveal time, pigment density.
    float baseAlpha = coverage * uOpacity * qt_Opacity;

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
