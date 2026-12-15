#version 330 core
// 烟花火花：世界尺寸的点精灵，按距离换算成像素大小，并写入反射裁剪距离。
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 color;
layout(location = 2) in float intensity;
layout(location = 3) in float size;
uniform mat4 viewProjection;
uniform float pixelScale;      // 视口高度 / (2 · tan(视野角一半))
out vec3 tint;

void main() {
    vec4 clip = viewProjection * vec4(position, 1.0);
    gl_Position = clip;
    gl_ClipDistance[0] = position.y;                 // 水面 y=0，反射通道裁掉水下部分
    gl_PointSize = clamp(size * pixelScale / max(clip.w, .001), 1.0, 64.0);
    tint = color * intensity;
}
