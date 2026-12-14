#version 330 core
// 测试场景的实体块：输出世界坐标给反射通道做水下裁剪。
layout(location = 0) in vec3 position;
uniform mat4 model;
uniform mat4 viewProjection;
uniform vec3 color;
uniform float intensity;
out vec3 tint;

void main() {
    vec4 world = model * vec4(position, 1.0);
    gl_Position = viewProjection * world;
    gl_ClipDistance[0] = world.y;      // 水面 y=0，负值被反射通道裁掉
    tint = color * intensity;
}
