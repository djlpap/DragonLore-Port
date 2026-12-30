#version 450
// The model as a light sees it: only how far off it is.
layout(std140, set = 1, binding = 0) uniform Light { mat4 view; };
layout(location = 0) in vec3 p;
layout(location = 1) in vec3 n;
layout(location = 2) in vec3 t;
layout(location = 0) out flat int material;
void main() {
    material = int(t.z + 0.5);
    gl_Position = view * vec4(p, 1.0);
}
