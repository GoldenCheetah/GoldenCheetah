#version 440
layout(binding = 1) uniform sampler2D atlas;
layout(location = 0) in vec2 pick;
layout(location = 1) flat in float fade;
layout(location = 0) out vec4 color;
void main() { color = texelFetch(atlas, ivec2(pick), 0) * fade; }
