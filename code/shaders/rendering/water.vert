#version 330 core
// 测试场景的水面：顶点直接给世界坐标，同时算出反射纹理的裁剪坐标。
layout(location = 0) in vec3 position;
uniform mat4 viewProjection;
uniform mat4 reflectionProjection;
out vec3 world;
out vec4 reflected;

void main() {
    world = position;
    gl_Position = viewProjection * vec4(position, 1.0);
    reflected = reflectionProjection * vec4(position, 1.0);
}
