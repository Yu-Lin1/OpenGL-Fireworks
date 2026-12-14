#version 330 core
uniform mat4 vp;
out vec3 color;
const vec3 corners[4] = vec3[4](vec3(0,1,0), vec3(-1,-1,1), vec3(1,-1,1), vec3(0,-1,-1));
const int indices[12] = int[12](0,1,2, 0,2,3, 0,3,1, 1,3,2);
void main() {
    vec3 p = corners[indices[gl_VertexID]];
    color = 0.5 + 0.48*p;
    gl_Position = vp * vec4(p,1);
}
