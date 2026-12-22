#version 440
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) out vec4 cover;
void main() { cover = u.channel; }
