#version 330 core
// 九抽样高斯，水平与垂直各传一次，dx/dy 是归一化的单像素步长。
in vec2 uv;
uniform sampler2D image;
uniform float dx;
uniform float dy;
out vec4 fragment;

const float weights[5] = float[5](.227027, .1945946, .1216216, .054054, .016216);

void main() {
    vec2 offset = vec2(dx, dy);
    vec3 result = texture(image, uv).rgb * weights[0];
    for (int i = 1; i < 5; ++i) {
        result += texture(image, uv + offset * float(i)).rgb * weights[i];
        result += texture(image, uv - offset * float(i)).rgb * weights[i];
    }
    fragment = vec4(result, 1.0);
}
