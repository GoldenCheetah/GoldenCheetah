#version 440
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) out vec2 at;
void main()
{
    at = vec2((gl_VertexIndex & 1) == 0 ? u.clip.x : u.clip.z, gl_VertexIndex < 2 ? u.clip.y : u.clip.w);
    gl_Position = u.proj * vec4(at, 0.0, 1.0);
}
