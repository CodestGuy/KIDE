#version 440

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 itemSize;
    float progress;
    float feather;
};

void main()
{
    vec2 p = qt_TexCoord0 * itemSize;
    vec2 bottomRight = vec2(itemSize.x, itemSize.y);
    float d = min(min(distance(p, vec2(0.0)),
                         distance(p, vec2(itemSize.x, 0.0))),
                  min(distance(p, vec2(0.0, itemSize.y)),
                      distance(p, bottomRight)));
    float maxDistance = length(itemSize);
    // At progress 0 the radius is behind every corner, so the whole surface
    // is opaque.  At progress 1 it reaches half the diagonal, which is the
    // centre's distance to the nearest corner: the centre is the last point
    // to disappear and no corner point remains.  The squared curve keeps the
    // central white pool visible through the middle of the exit.
    float radius = progress * progress * (maxDistance * 0.5 + feather) - feather;
    float alpha = smoothstep(radius, radius + feather, d);
    alpha = clamp(alpha * qt_Opacity, 0.0, 1.0);
    // Qt Quick ShaderEffect output is premultiplied.  White premultiplied by
    // alpha is vec3(alpha), which keeps the edge free of a dark fringe.
    fragColor = vec4(alpha, alpha, alpha, alpha);
}
