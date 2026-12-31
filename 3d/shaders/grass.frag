#version 450
#extension GL_GOOGLE_include_directive : require
#define SCENE_SET 3
#include "land.glsl"
layout(set = 2, binding = 0) uniform sampler2D paint;
#include "sunlight.glsl"
layout(location = 0) centroid in vec3 at;
layout(location = 1) centroid in vec3 normal;
layout(location = 2) centroid in vec3 tint;
layout(location = 3) centroid in float up_;
layout(location = 0) out vec4 colour;
void main() {
    vec3 n = normalize(normal);
    float open = glow[0].w > 0.0 ? mix(1.0, Sunshine(at, vec3(0, 1, 0), Turn(gl_FragCoord.xy)), glow[0].w) : 1.0;
    float back = pow(max(dot(normalize(at - eye.xyz), sun.xyz), 0.0), 3.0);
    vec3 l = Daylight(n.y, max(dot(n, sun.xyz), 0.0) * open) + vec3(0.9, 1.0, 0.35) * back * open * up_ * 0.8;
    l *= mix(1.0, BesideMan(at), glow[0].w);
    colour = vec4(Mist(Far(tint * l * mix(0.55, 1.15, up_), at, 0.0), at), 1.0);
}
