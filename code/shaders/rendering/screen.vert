#version 330 core
// 全屏三角形，不需要顶点缓冲；uv 覆盖整个视口。
out vec2 uv;

void main() {
    vec2 corner = vec2(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0);
    uv = corner * .5 + .5;
    gl_Position = vec4(corner, 0.0, 1.0);
}
