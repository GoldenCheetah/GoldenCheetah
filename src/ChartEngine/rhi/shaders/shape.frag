#version 440
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec2 at;
layout(location = 1) flat in vec4 vends;
layout(location = 2) flat in vec4 vstyle;
layout(location = 3) in vec4 fill;
layout(location = 0) out vec4 color;
void main()
{
    float a;
    if (vstyle.x < 0.5) {                       // rectangle, by how much of the pixel it covers
        vec2 c = clamp(min(at + 0.5, vends.zw) - max(at - 0.5, vends.xy), 0.0, 1.0);
        a = c.x * c.y;
    } else if (vstyle.x < 1.5) {                // line, with square ends
        vec2 d = vends.zw - vends.xy;
        float len = max(length(d), 1e-4);
        d /= len;
        float along = dot(at - vends.xy, d), across = abs(dot(at - vends.xy, vec2(-d.y, d.x)));
        a = clamp(vstyle.y + 0.5 - across, 0.0, min(1.0, vstyle.y * 2.0)) * clamp(min(along, len - along) + 0.5, 0.0, 1.0);
        if (vstyle.w > 0.0) {
            float p = mod(along, vstyle.z + vstyle.w);
            a *= clamp(min(p, vstyle.z - p) + 0.5, 0.0, 1.0);
        }
    } else {                                    // ellipse
        vec2 r = max((vends.zw - vends.xy) * 0.5, vec2(0.01)), p = at - (vends.xy + vends.zw) * 0.5;
        float k = length(p / r);
        a = clamp(0.5 - (k - 1.0) * min(r.x, r.y), 0.0, 1.0);
    }
    a *= fill.a;
    color = vec4(fill.rgb * a, a);
}
