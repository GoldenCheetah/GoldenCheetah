#version 440
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec2 at;
layout(location = 1) flat in vec4 fill;
layout(location = 0) out vec4 color;
void main()
{
    float r = u.line.x, d;
    vec2 p = abs(at);
    if (u.dash.w < 0.5) d = length(at) - r;                                              // circle
    else if (u.dash.w < 1.5) d = max(p.x, p.y) - r;                                      // square
    else if (u.dash.w < 2.5) d = max(at.y - r, (p.x * 2.0 - at.y - r) * 0.4472136);      // triangle
    else if (u.dash.w < 3.5) d = (p.x + p.y - r) * 0.7071068;                            // diamond
    else d = max(max(p.x, p.y) - r, min(p.x, p.y) - max(0.5, r * 0.2));                  // cross
    float a = clamp(0.5 - d, 0.0, 1.0) * fill.a * u.line.z;
    color = vec4(fill.rgb * a, a);
}
