#version 440
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec2 at;
layout(location = 1) flat in vec4 ends;
layout(location = 0) out vec4 cover;
void main()
{
    vec2 d = ends.zw - ends.xy;
    float t = clamp(dot(at - ends.xy, d) / max(dot(d, d), 1e-8), 0.0, 1.0);
    // line.w is set for the edge of an area, which has no width
    float a = clamp(u.line.x + 0.5 - distance(at, ends.xy + d * t), 0.0, min(1.0, u.line.x * 2.0 + u.line.w));
    if (u.dash.y > 0.0) {
        float p = mod(at.x - u.dash.z, u.dash.x + u.dash.y);
        a *= clamp(min(p, u.dash.x - p) + 0.5, 0.0, 1.0);
    }
    cover = u.channel * a;
}
