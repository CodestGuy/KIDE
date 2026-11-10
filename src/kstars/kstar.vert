#version 440
// Integration TEMPLATE for Qt 6.8's QSGMaterialShader; not a compiled .qsb.
// DSH must match these attribute locations with QSGGeometry's AttributeSet.
layout(location = 0) in vec2 aPosition;
layout(location = 1) in vec2 aTexCoord;
layout(location = 2) in float aAlpha;
layout(location = 0) out vec2 vTexCoord;
layout(location = 1) out float vAlpha;
layout(std140, binding = 0) uniform ubuf {
    mat4 qt_Matrix;
    float qt_Opacity;
} u;
out gl_PerVertex { vec4 gl_Position; };
void main() {
    gl_Position = u.qt_Matrix * vec4(aPosition, 0.0, 1.0);
    vTexCoord = aTexCoord;
    vAlpha = aAlpha * u.qt_Opacity;
}
