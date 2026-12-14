#version 330 core

in vec2 vLocalPos;
in vec3 vColor;
in float vAlpha;
in float vBrightness;
in float vKind;

out vec4 fragColor;

void main() {
    // 裁掉单位圆外的四个角，将四边形裁剪为圆形发光点
    float r2 = dot(vLocalPos, vLocalPos);
    if (r2 >= 1.0) discard;

    // 在边缘 r=1 处一阶连续归零，彻底消除方形边界硬边
    float edgeFade = (1.0 - r2) * (1.0 - r2);

    vec3 baseColor = max(vColor, vec3(0.0));
    float brightness = max(vBrightness, 0.0);
    float alpha = clamp(vAlpha, 0.0, 1.0);

    vec3 radiance;
    if (vKind < 0.5) {
        // 升空火箭：高亮度暖白灼热核心 + 柔和外圈辉光
        float core = exp(-r2 * 16.0);
        float halo = exp(-r2 * 3.2) * edgeFade;
        vec3 col = mix(baseColor, vec3(1.0, 0.97, 0.88), 0.72 * core);
        radiance = col * brightness * (core * 1.35 + halo * 0.55);
    } else if (vKind > 1.5) {
        // 拖尾余烬：柔和的高斯微光，衬托轨迹而不喧宾夺主
        float glow = exp(-r2 * 4.5) * edgeFade;
        radiance = baseColor * brightness * (glow * 0.55);
    } else {
        // 爆炸火花：白热中心 + 高饱和度彩色外晕（输出 > 1.0 的 HDR 值以驱动 Bloom 辉光）
        float core = exp(-r2 * 14.0);
        float halo = exp(-r2 * 3.0) * edgeFade;
        vec3 col = mix(baseColor, vec3(1.0), 0.52 * core);
        radiance = col * brightness * (core * 1.15 + halo * 0.42);
    }

    // 输出未截断的线性 HDR 辐射度，配合加法混合（GL_SRC_ALPHA, GL_ONE）按 alpha 叠加
    fragColor = vec4(radiance, alpha);
}
