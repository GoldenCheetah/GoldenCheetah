#version 440
layout(binding = 1) uniform sampler2D picture;
layout(location = 0) in vec2 pick;      // from 0 to 1 each way
layout(location = 1) flat in float fade;
layout(location = 0) out vec4 color;
void main() { color = texture(picture, pick) * fade; }
