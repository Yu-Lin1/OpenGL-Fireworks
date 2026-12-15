#version 330 core
// 合成辉光后做曝光、色调映射与 Gamma；只有这里做 Gamma 校正。
in vec2 uv;
uniform sampler2D scene;
uniform sampler2D glow;
uniform float exposure;
uniform float gamma;
uniform float bloomStrength;
uniform int hdr;
uniform int hasGlow;
out vec4 fragment;

vec3 aces(vec3 x) {
    return (x * (2.51 * x + .03)) / (x * (2.43 * x + .59) + .14);
}

void main() {
    vec3 color = texture(scene, uv).rgb;
    if (hasGlow == 1) color += texture(glow, uv).rgb * bloomStrength;
    color *= exposure;
    color = hdr == 1 ? aces(color) : clamp(color, 0.0, 1.0);
    color = pow(max(color, 0.0), vec3(1.0 / max(gamma, .01)));
    fragment = vec4(color, 1.0);
}
