// shared by every shader. Matches Uniforms in RhiRenderer.cpp. Pixels are physical, from the top left
layout(std140, binding = 0) uniform U {
    mat4 proj;
    vec4 x;         // at, scale, pixel
    vec4 y;
    vec4 color;     // not premultiplied
    vec4 bottom;
    vec4 other;     // unselected
    vec4 selection; // left, top, right, bottom
    vec4 clip;
    vec4 line;      // half width, base, opacity, selecting
    vec4 dash;      // on, off, unused, dot. For points the last two are whether each has a colour, relative to bottom.x, and the symbol
    vec4 channel;
} u;
// a missing value is sent as 1e30, as not every GPU keeps a NaN
bool missing(float v) { return v > 1e29; }
