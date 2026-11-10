#version 440
// The Qt-side loader MUST supply premultiplied RGBA atlas pixels.
// Scene Graph blending: premultiplied alpha (ONE, ONE_MINUS_SRC_ALPHA).
layout(location = 0) in vec2 vTexCoord;
layout(location = 1) in float vAlpha;
layout(location = 2) in vec3 vTint;
layout(location = 3) in float vWhiteCore;
layout(location = 0) out vec4 fragColor;
layout(binding = 1) uniform sampler2D starAtlas;

void main() {
    vec4 star = texture(starAtlas, vTexCoord);
    float alpha = clamp(star.a, 0.0, 1.0);
    // Undo premultiplication for per-pixel chroma analysis, then rebuild the
    // premultiplied result at the end.
    vec3 straight = star.rgb / max(star.a, 0.0001);
    float luma = dot(straight, vec3(0.299, 0.587, 0.114));

    // Small stars are rendered as a pure difficulty color.  The atlas alpha
    // still supplies the soft multi-scale shape, but the baked white-hot core
    // and its pale transition ring are deliberately discarded.  Large stars
    // (flagged by the vertex attribute) retain the approved white-hot core.
    if (vWhiteCore < 0.5) {
        float intensity = 0.90 + 0.24 * clamp(luma, 0.0, 1.0);
        straight = vTint * intensity;
    }

    float outAlpha = alpha * clamp(vAlpha, 0.0, 1.0);
    fragColor = vec4(clamp(straight, 0.0, 1.0) * outAlpha, outAlpha);
}
