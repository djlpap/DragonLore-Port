#version 450
#extension GL_GOOGLE_include_directive : require
#define SCENE_SET 1
#include "scene.glsl"
layout(location = 0) in vec3 p;
layout(location = 1) in vec3 n;
layout(location = 2) in vec3 t;   // u, v, material
layout(location = 0) centroid out vec3 at;
layout(location = 1) centroid out vec3 normal;
layout(location = 2) centroid out vec2 uv;
layout(location = 3) out flat int material;
void main() {
    at = p, normal = n, uv = t.xy, material = int(t.z + 0.5);
    gl_Position = view * vec4(p, 1.0);
}
