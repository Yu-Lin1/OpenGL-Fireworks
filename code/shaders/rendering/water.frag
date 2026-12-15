#version 330 core
// 测试场景的水面：菲涅耳混合深水色与反射纹理，验证反射矩阵与采样约定。
in vec3 world;
in vec4 reflected;
uniform sampler2D reflectionTexture;
uniform float reflectionEnabled;
uniform float rippleEnabled;
uniform float time;
uniform vec3 eye;
out vec4 fragment;

void main() {
    vec2 uv = reflected.xy / reflected.w * .5 + .5;
    uv += vec2(sin(world.x * .35 + time * .8), cos(world.z * .27 - time * .6)) * .0025 * rippleEnabled;

    // 倒影按镜像矩阵采样，不做垂直翻转；关闭反射时纹理为 0，只保留深水色。
    vec3 reflection = texture(reflectionTexture, clamp(uv, 0.0, 1.0)).rgb;
    vec3 view = normalize(eye - world);
    float grazing = 1.0 - clamp(view.y, 0.0, 1.0);
    float fresnel = .16 + .84 * pow(grazing, 4.0);
    vec3 deep = vec3(.004, .010, .020);
    vec3 color = mix(deep, reflection, fresnel * clamp(reflectionEnabled, 0.0, 1.0));
    fragment = vec4(color, 1.0);
}
