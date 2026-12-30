#version 450
#extension GL_GOOGLE_include_directive : require
#define SCENE_SET 1
#include "land.glsl"
// Grass about the camera: blades of the ground's own colour at their place, made here; there is no model of them.
layout(set = 0, binding = 0) uniform sampler2D paint;
layout(location = 0) centroid out vec3 at;
layout(location = 1) centroid out vec3 normal;
layout(location = 2) centroid out vec3 tint;
layout(location = 3) centroid out float up_;
const int SIDE = 176, BLADES = 4;        // as in gpu.cpp
const float CELL = 8.5;
const int CORNER[15] = int[15](0, 1, 2, 1, 3, 2, 2, 3, 4, 3, 5, 4, 4, 5, 6);   // seven points, two on a level but the tip
float Rise(vec2 p) {                      // as in outdoor.h
    return 3.2 * sin(p.x * 0.0131 + 1.3) * sin(p.y * 0.0117) + 1.7 * sin(p.x * 0.031 + p.y * 0.022) * sin(p.y * 0.037 - p.x * 0.012 + 2.0);
}
void main() {
    int blade = gl_VertexIndex / 15, corner = CORNER[gl_VertexIndex % 15];
    vec2 cell = floor(eye.xz / CELL) + vec2(gl_InstanceIndex % SIDE, gl_InstanceIndex / SIDE) - float(SIDE / 2);
    vec2 own = cell + float(blade) * vec2(17.13, 31.7);
    float a = Hash(own), b = Hash(own + 91.7), c = Hash(own + 13.3), e = Hash(own * 1.7 + 5.1);
    vec2 p = (cell + vec2(a, b)) * CELL;
    float far = distance(p, eye.xz), much = 1.0 - smoothstep(420.0, 720.0, far);
    vec4 g = textureLod(paint, vec2(p.x * window[0].x + window[0].y, p.y * window[0].z + window[0].w), 1.0);
    float flat_ = clamp(max((abs(p.x - light[2].x) - light[2].z) / 200.0, (abs(p.y - light[2].y) - light[2].w) / 200.0), 0.0, 1.0);
    float high = (5.0 + 9.0 * c * c + 6.0 * Noise(p * 0.012)) * smoothstep(0.25, 0.75, g.a) * much * right.w * light[3].y;
    if (high < 1.0 || e > 0.35 + g.a) { gl_Position = vec4(2.0, 2.0, 2.0, 1.0); at = normal = tint = vec3(0.0); up_ = 0.0; return; }
    float turn = c * 40.0, t = float(corner / 2) / 3.0, side = corner == 6 ? 0.0 : float(corner % 2) - 0.5;
    vec2 d = vec2(cos(turn), sin(turn));
    vec3 q = vec3(p.x, light[3].x + Rise(p) * flat_ - 1.0, p.y);
    float lean = (0.25 + 0.55 * e) * high;
    vec3 w = Wind(q, 0.55) * t * t;
    q += vec3(d.x, 0.0, d.y) * lean * t * t + vec3(0.0, high * (t - 0.18 * t * t), 0.0) + w;
    q.xz += vec2(-d.y, d.x) * side * (1.5 + 0.0022 * far) * (1.0 - t * 0.75);
    at = q, up_ = t;
    normal = normalize(vec3(-d.x * 0.35, 1.0, -d.y * 0.35) + vec3(-d.y, 0.0, d.x) * side * 0.8);
    tint = g.rgb * mix(vec3(0.75, 0.80, 0.62), vec3(1.30, 1.22, 0.86), e) + vec3(0.006, 0.012, 0.0);
    gl_Position = view * vec4(q, 1.0);
}
