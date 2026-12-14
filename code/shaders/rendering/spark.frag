#version 330 core
// 圆形的软边火花：界面坐标到中心的距离决定亮度衰减，配合加性混合形成光点。
in vec3 tint;
out vec4 fragment;

void main() {
    float distance = length(gl_PointCoord - .5) * 2.0;
    float falloff = clamp(1.0 - distance, 0.0, 1.0);
    float glow = falloff * falloff;
    fragment = vec4(tint * (0.2 + 0.8 * glow) * glow, 1.0);
}
