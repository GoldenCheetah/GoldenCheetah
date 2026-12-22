#version 440
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec4 place;  // pixels
layout(location = 1) in vec4 from;   // pixels of the atlas
layout(location = 2) in float opacity;
layout(location = 0) out vec2 pick;
layout(location = 1) flat out float fade;
void main()
{
    vec2 k = vec2(float(gl_VertexIndex & 1), gl_VertexIndex < 2 ? 0.0 : 1.0);
    pick = mix(from.xy, from.zw, k);
    fade = opacity;
    gl_Position = u.proj * vec4(mix(place.xy, place.zw, k), 0.0, 1.0);
}
