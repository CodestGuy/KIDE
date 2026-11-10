#version 440
// The Qt-side loader MUST supply premultiplied RGBA atlas pixels.
// Scene Graph blending: premultiplied alpha (ONE, ONE_MINUS_SRC_ALPHA).
layout(location = 0) in vec2 vTexCoord;
layout(location = 1) in float vAlpha;
layout(location = 0) out vec4 fragColor;
layout(binding = 1) uniform sampler2D starAtlas;
void main() {
    vec4 star = texture(starAtlas, vTexCoord);
    fragColor = star * clamp(vAlpha, 0.0, 1.0);
}
