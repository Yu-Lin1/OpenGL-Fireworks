#version 330 core
// 亮部提取：软阈值避免亮度抖动时闪烁，输出线性 HDR 亮度供模糊使用。
in vec2 uv;
uniform sampler2D scene;
uniform float threshold;
uniform float knee;
out vec4 fragment;

void main() {
    vec3 color = texture(scene, uv).rgb;
    float luminance = max(max(color.r, color.g), color.b);
    float edge = max(knee, .0001);
    float soft = clamp(luminance - threshold + edge, 0.0, 2.0 * edge);
    soft = soft * soft / (4.0 * edge);
    float contribution = max(soft, luminance - threshold) / max(luminance, .0001);
    fragment = vec4(color * contribution, 1.0);
}
