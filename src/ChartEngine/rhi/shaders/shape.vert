#version 440
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec4 ends;
layout(location = 1) in vec4 style;  // kind, half width, dash on, dash off. Of a slice: kind, hole, start, sweep. Of a card: kind, radius, blur, ring
layout(location = 2) in vec4 first;
layout(location = 3) in vec4 second; // of a line, the dot
layout(location = 0) out vec2 at;
layout(location = 1) flat out vec4 vends;
layout(location = 2) flat out vec4 vstyle;
layout(location = 3) out vec4 fill;
layout(location = 4) flat out float dotted;
void main()
{
    bool right = (gl_VertexIndex & 1) == 1, low = gl_VertexIndex >= 2;
    vends = ends;
    vstyle = style;
    bool line = style.x > 0.5 && style.x < 1.5;
    fill = low && !line ? second : first;
    dotted = line ? second.x : 0.0;
    if (line) {
        vec2 d = ends.zw - ends.xy;
        float len = length(d);
        d = len > 1e-4 ? d / len : vec2(1.0, 0.0);
        float reach = style.y + 1.0;
        at = (right ? ends.zw + d * reach : ends.xy - d * reach) + vec2(-d.y, d.x) * (low ? reach : -reach);
    } else {
        float out_ = style.x > 3.5 ? style.z + 1.0 : 1.0; // a shadow goes beyond what it is of
        at = vec2(right ? ends.z + out_ : ends.x - out_, low ? ends.w + out_ : ends.y - out_);
    }
    gl_Position = u.proj * vec4(at, 0.0, 1.0);
}
