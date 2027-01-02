#version 440
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(binding = 1) uniform sampler2D coverage;
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 color;
void main()
{
    float a = dot(texelFetch(coverage, ivec2(gl_FragCoord.xy), 0), u.channel);
    vec4 c = mix(u.color, u.bottom, clamp((at.y - u.clip.y) / max(1.0, u.clip.w - u.clip.y), 0.0, 1.0));
    if (u.line.w > 0.0 && (at.x < u.selection.x || at.x > u.selection.z)) c = vec4(u.other.rgb, u.other.a * c.a);
    a *= c.a * u.line.z;
    color = vec4(c.rgb * a, a);
}
