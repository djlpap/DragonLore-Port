#version 450
#extension GL_GOOGLE_include_directive : require
#define SCENE_SET 1
#include "land.glsl"
layout(location = 0) in vec3 p;
layout(location = 1) in vec3 n;
layout(location = 2) in vec3 t;   // u, v, material and (its fraction) how much the wind moves it
layout(location = 0) out vec3 at;
layout(location = 1) out vec3 normal;
layout(location = 2) out vec2 uv;
layout(location = 3) out flat int material;
layout(location = 4) out float sway;
void main() {
    material = int(t.z), sway = t.z - floor(t.z);
    at = p, normal = n, uv = t.xy;
    if (sway > 0.0 && material != 6) at += Wind(p, sway) * right.w;
    gl_Position = view * vec4(at, 1.0);
}
