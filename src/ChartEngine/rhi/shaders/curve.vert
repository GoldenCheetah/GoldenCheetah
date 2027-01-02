#version 440
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in float x0;
layout(location = 1) in float x1;
layout(location = 2) in float y0;
layout(location = 3) in float y1;
layout(location = 4) in float before; // how far along the line x0 is, when it has dashes
layout(location = 0) out vec2 at;
layout(location = 1) flat out vec4 ends;
layout(location = 2) flat out float start;
void main()
{
    vec2 a = vec2(u.x.z + (x0 - u.x.x) * u.x.y, u.y.z + (y0 - u.y.x) * u.y.y);
    vec2 b = vec2(u.x.z + (x1 - u.x.x) * u.x.y, u.y.z + (y1 - u.y.x) * u.y.y);
    ends = vec4(a, b);
    start = u.dash.y > 0.0 ? before : 0.0;
    if (missing(y0) || missing(y1)) { at = vec2(0.0); gl_Position = vec4(2.0, 2.0, 0.0, 1.0); return; }
    vec2 d = b - a;
    float len = length(d);
    d = len > 1e-4 ? d / len : vec2(1.0, 0.0);
    float reach = u.line.x + 1.0;
    float along = (gl_VertexIndex & 1) == 0 ? -1.0 : 1.0, across = gl_VertexIndex < 2 ? -1.0 : 1.0;
    at = (along < 0.0 ? a : b) + d * along * reach + vec2(-d.y, d.x) * across * reach;
    gl_Position = u.proj * vec4(at, 0.0, 1.0);
}
