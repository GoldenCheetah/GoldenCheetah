#version 440
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in float x0;
layout(location = 1) in float x1;
layout(location = 2) in float y0;
layout(location = 3) in float y1;
layout(location = 4) in float low0;
layout(location = 5) in float low1;
void main()
{
    bool right = (gl_VertexIndex & 1) == 1, top = gl_VertexIndex < 2, band = u.line.w > 0.0;
    if (missing(y0) || missing(y1) || (band && (missing(low0) || missing(low1)))) { gl_Position = vec4(2.0, 2.0, 0.0, 1.0); return; }
    float x = u.x.z + ((right ? x1 : x0) - u.x.x) * u.x.y;
    float y = top ? u.y.z + ((right ? y1 : y0) - u.y.x) * u.y.y
                  : band ? u.y.z + ((right ? low1 : low0) + u.selection.x - u.y.x) * u.y.y : u.line.y;
    gl_Position = u.proj * vec4(x, y, 0.0, 1.0);
}
