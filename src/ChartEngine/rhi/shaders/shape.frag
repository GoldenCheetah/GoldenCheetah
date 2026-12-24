#version 440
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec2 at;
layout(location = 1) flat in vec4 vends;
layout(location = 2) flat in vec4 vstyle;
layout(location = 3) in vec4 fill;
layout(location = 4) flat in float dotted;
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
            float on = min(p, vstyle.z - p);
            if (dotted > 0.0 && p > vstyle.z) {
                float q = mod(p - vstyle.z, dotted * 3.0);
                on = max(on, min(q - dotted * 2.0, dotted * 3.0 - q));
            }
            a *= clamp(on + 0.5, 0.0, 1.0);
        }
    } else if (vstyle.x > 3.5) {                // card, by how far outside its edge this is
        vec2 half_ = (vends.zw - vends.xy) * 0.5;
        float r = min(vstyle.y + vstyle.z, min(half_.x, half_.y));
        vec2 q = abs(at - (vends.xy + vends.zw) * 0.5) - half_ + r;
        float beyond = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
        if (vstyle.z > 0.0) a = smoothstep(0.0, 1.0, (vstyle.z - beyond) / (2.0 * vstyle.z));
        else a = clamp(0.5 - beyond, 0.0, 1.0);
        if (vstyle.w > 0.0) a *= clamp(beyond + vstyle.w + 0.5, 0.0, 1.0);
    } else if (vstyle.x > 2.5) {                // slice
        vec2 p = at - (vends.xy + vends.zw) * 0.5;
        float r = length(p), outer = (vends.z - vends.x) * 0.5, side = 1e6;
        if (vstyle.w < 6.2831) {                // how far inside its straight sides
            float turn = atan(p.y, p.x) - vstyle.z - vstyle.w * 0.5;
            float inside = vstyle.w * 0.5 - abs(turn - 6.2831853 * floor(turn / 6.2831853 + 0.5));
            side = r * sin(clamp(inside, -1.5707963, 1.5707963));
        }
        a = clamp(outer - r + 0.5, 0.0, 1.0) * clamp(side + 0.5, 0.0, 1.0);
        if (vstyle.y > 0.0) a *= clamp(r - vstyle.y + 0.5, 0.0, 1.0);
    } else {                                    // ellipse
        vec2 r = max((vends.zw - vends.xy) * 0.5, vec2(0.01)), p = at - (vends.xy + vends.zw) * 0.5;
        float k = length(p / r);
        a = clamp(0.5 - (k - 1.0) * min(r.x, r.y), 0.0, 1.0);
    }
    a *= fill.a;
    color = vec4(fill.rgb * a, a);
}
