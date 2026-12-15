#version 330 core
// 测试场景的天空：全屏三角形，不写深度。
out vec2 uv;

void main() {
    vec2 corner = vec2(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0);
    uv = corner * .5 + .5;
    gl_ClipDistance[0] = 1000.0;      // 反射通道裁剪时保留天空
    gl_Position = vec4(corner, 0.0, 1.0);
}
