#version 440
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in float x0;
layout(location = 1) in float y0;
layout(location = 2) in float c0;     // 0xRRGGBB, which a float holds exactly
layout(location = 0) out vec2 at;
layout(location = 1) flat out vec4 fill;
void main()
{
    if (missing(x0) || missing(y0)) { at = vec2(0.0); fill = vec4(0.0); gl_Position = vec4(2.0, 2.0, 0.0, 1.0); return; }
    vec2 p = vec2(u.x.z + (x0 - u.x.x) * u.x.y, u.y.z + (y0 - u.y.x) * u.y.y);
    fill = u.color;
    if (u.dash.z > 0.0 && !missing(c0)) {
        float c = floor(c0 + u.bottom.x + 0.5), r = floor(c / 65536.0), g = floor((c - r * 65536.0) / 256.0);
        fill.rgb = vec3(r, g, c - r * 65536.0 - g * 256.0) / 255.0;
    }
    if (u.line.w > 0.0 && (p.x < u.selection.x || p.x > u.selection.z || p.y < u.selection.y || p.y > u.selection.w))
        fill = vec4(u.other.rgb, u.other.a * u.color.a);
    at = vec2((gl_VertexIndex & 1) == 0 ? -1.0 : 1.0, gl_VertexIndex < 2 ? -1.0 : 1.0) * (u.line.x + 1.0);
    gl_Position = u.proj * vec4(p + at, 0.0, 1.0);
}
