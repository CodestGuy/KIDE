#version 440
// Integration template for Qt 6.8's QSGMaterialShader.
// Attribute locations must match KStarFieldItem's QSGGeometry AttributeSet.
layout(location = 0) in vec2 aPosition;
layout(location = 1) in vec2 aTexCoord;
layout(location = 2) in float aAlpha;
layout(location = 3) in vec3 aTint;
layout(location = 4) in float aWhiteCore;
layout(location = 0) out vec2 vTexCoord;
layout(location = 1) out float vAlpha;
layout(location = 2) out vec3 vTint;
layout(location = 3) out float vWhiteCore;
layout(std140, binding = 0) uniform ubuf {
    mat4 qt_Matrix;
    float qt_Opacity;
} u;
out gl_PerVertex { vec4 gl_Position; };
void main() {
    gl_Position = u.qt_Matrix * vec4(aPosition, 0.0, 1.0);
    vTexCoord = aTexCoord;
    vAlpha = aAlpha * u.qt_Opacity;
    vTint = aTint;
    vWhiteCore = aWhiteCore;
}
