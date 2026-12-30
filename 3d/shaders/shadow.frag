#version 450
layout(location = 0) in flat int material;
void main() {
    // Glass keeps back a third of the light: one point in three of it is there.
    if (material == 1 && (int(gl_FragCoord.x) + int(gl_FragCoord.y)) % 3 != 0) discard;
}
