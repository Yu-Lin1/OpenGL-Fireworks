#version 330 core
layout(location=0) in vec3 pos;
layout(location=1) in vec4 tint;
uniform mat4 vp;
out vec4 color;
void main() {
    gl_Position=vp*vec4(pos,1.);
    color=tint;
}
