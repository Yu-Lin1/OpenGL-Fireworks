#version 330 core
in vec3 emission;
out vec4 fragment;
void main() {
    fragment = vec4(emission,1.0);
}
