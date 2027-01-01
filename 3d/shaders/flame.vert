#version 450
#extension GL_GOOGLE_include_directive : require
#define SCENE_SET 1
#include "scene.glsl"
// Flames, and the dust in the sun: squares that face the camera.
layout(location = 0) in vec3 p;      // its middle
layout(location = 1) in vec3 n;      // half its width, half its height, a number of its own
layout(location = 2) in vec3 t;      // which corner; what it is: 0 a candle's flame, 1 its halo, 2 the fire, 3 dust, 4 a torch's flame, 5 a ball of fire, 6 a blade of it (its corners are where p is), 7 a spark, 8 what is left of the blade (the same)
layout(location = 0) out vec2 at;
layout(location = 1) out flat vec2 what;
layout(location = 2) out vec3 where;
void main() {
    vec3 c = p, r = right.xyz, u = up.xyz;
    if (t.z < 0.5 || (t.z > 1.5 && t.z < 2.5) || (t.z > 3.5 && t.z < 4.5)) u = vec3(0.0, 1.0, 0.0), r = normalize(vec3(right.x, 0.0, right.z));
    if (t.z > 2.5 && t.z < 3.5) {
        float s = eye.w;
        c += vec3(sin(s * 0.11 + n.z * 9.0), sin(s * 0.07 + n.z * 5.0), cos(s * 0.09 + n.z * 7.0)) * 26.0;
    }
    if (t.z < 5.5 || (t.z > 6.5 && t.z < 7.5)) c += r * t.x * n.x + u * t.y * n.y;
    where = c, at = t.xy, what = vec2(t.z, n.z);
    gl_Position = view * vec4(c, 1.0);
}
