#version 440
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec4 ends;
layout(location = 1) in vec4 style;  // kind, half width, dash on, dash off
layout(location = 2) in vec4 first;
layout(location = 3) in vec4 second;
layout(location = 0) out vec2 at;
layout(location = 1) flat out vec4 vends;
layout(location = 2) flat out vec4 vstyle;
layout(location = 3) out vec4 fill;
void main()
{
    bool right = (gl_VertexIndex & 1) == 1, low = gl_VertexIndex >= 2;
    vends = ends;
    vstyle = style;
    fill = low ? second : first;
    if (style.x > 0.5 && style.x < 1.5) {
        vec2 d = ends.zw - ends.xy;
        float len = length(d);
        d = len > 1e-4 ? d / len : vec2(1.0, 0.0);
        float reach = style.y + 1.0;
        at = (right ? ends.zw + d * reach : ends.xy - d * reach) + vec2(-d.y, d.x) * (low ? reach : -reach);
    } else at = vec2(right ? ends.z + 1.0 : ends.x - 1.0, low ? ends.w + 1.0 : ends.y - 1.0);
    gl_Position = u.proj * vec4(at, 0.0, 1.0);
}
