#version 330 core
// 夜空渐变、地平线暖光与稀疏星点，给测试画面提供可辨认的 HDR 背景。
in vec2 uv;
uniform mat4 inverseVP;
uniform vec3 eye;
out vec4 fragment;

float scramble(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void main() {
    vec4 far = inverseVP * vec4(uv * 2.0 - 1.0, 1.0, 1.0);
    vec3 direction = normalize(far.xyz / far.w - eye);
    float height = clamp(direction.y, 0.0, 1.0);
    vec3 top = vec3(.004, .007, .016);
    vec3 horizon = vec3(.045, .070, .115);
    vec3 color = mix(horizon, top, pow(height, .55));
    color += vec3(.16, .09, .035) * exp(-abs(direction.y) * 14.0);

    // 星点：把视线方向展开成经纬网格，每格最多一颗随机位置与亮度的星。
    if (direction.y > .01) {
        float longitude = atan(direction.z, direction.x);
        float latitude = asin(clamp(direction.y, -1.0, 1.0));
        vec2 cell = vec2(longitude * 240.0, latitude * 240.0);
        vec2 cellId = floor(cell);
        vec2 local = fract(cell) - .5;
        vec2 offset = vec2(scramble(cellId), scramble(cellId + 7.3)) - .5;
        float size = .10 + .10 * scramble(cellId + 13.7);
        float brightness = .25 + .75 * scramble(cellId + 21.1);
        float mask = 1.0 - smoothstep(0.0, size, length(local - offset * .8));
        color += vec3(.82, .88, 1.0) * mask * brightness * .22;
    }
    fragment = vec4(color, 1.0);
}
