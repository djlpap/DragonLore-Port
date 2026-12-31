#version 450
#extension GL_GOOGLE_include_directive : require
#define SCENE_SET 1
#include "land.glsl"
layout(location = 0) in vec3 p;
layout(location = 1) in vec3 n;
layout(location = 2) in vec3 t;   // u, v, material and (its fraction) how much the wind moves it
layout(location = 0) centroid out vec3 at;   // (centroid: a thin triangle would else take values from beyond its edge, and glitter)
layout(location = 1) centroid out vec3 normal;
layout(location = 2) centroid out vec2 uv;
layout(location = 3) out flat int material;
layout(location = 4) centroid out float sway;
void main() {
    material = int(t.z), sway = t.z - floor(t.z);
    at = p, normal = n, uv = t.xy;
    if (sway > 0.0 && material != 6) at += Wind(p, sway) * right.w;
    if (glow[4].y > 0.5 && (material == 10 || material == 11)) at.xz += eye.xz - glow[4].zw;
    gl_Position = view * vec4(at, 1.0);
}
