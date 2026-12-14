#version 330 core
// 夜空渐变 + 地平线暖光，给测试画面提供可辨认的 HDR 背景。
in vec2 uv;
uniform mat4 inverseVP;
uniform vec3 eye;
out vec4 fragment;

void main() {
    vec4 far = inverseVP * vec4(uv * 2.0 - 1.0, 1.0, 1.0);
    vec3 direction = normalize(far.xyz / far.w - eye);
    float height = clamp(direction.y, 0.0, 1.0);
    vec3 top = vec3(.004, .007, .016);
    vec3 horizon = vec3(.045, .070, .115);
    vec3 color = mix(horizon, top, pow(height, .55));
    color += vec3(.16, .09, .035) * exp(-abs(direction.y) * 14.0);
    fragment = vec4(color, 1.0);
}
