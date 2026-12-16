#version 330 core
in vec3 world;
in vec3 surfaceNormal;
flat in float surfaceType;
out vec4 fragment;

struct Light { vec3 position; vec3 color; float power; float radius; };
uniform Light lights[12];
uniform float lightCount;
uniform vec3 eye;
const float flashGain = 1.2;

float hash(vec2 p) {
    vec3 q = fract(vec3(p.xyx) * .1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}
float noise(vec2 p) {
    vec2 f = fract(p), c = floor(p);
    f = f*f*(3.0-2.0*f);
    return mix(mix(hash(c),hash(c+vec2(1,0)),f.x),
               mix(hash(c+vec2(0,1)),hash(c+vec2(1,1)),f.x),f.y);
}

void main() {
    vec3 N = normalize(surfaceNormal);
    vec3 V = normalize(eye-world);
    float grain = .48*noise(world.xz*2.8) + .32*noise(world.xz*.58) + .20*noise(world.xz*16.0);
    vec3 gravel = mix(vec3(.19,.135,.100),vec3(.38,.31,.23),grain);
    vec3 grass = mix(vec3(.035,.075,.068),vec3(.17,.23,.14),grain);
    vec3 stone = mix(vec3(.12,.15,.22),vec3(.25,.27,.34),grain);
    vec3 ground = mix(gravel, grass, smoothstep(.3,1.75,world.y));
    ground = mix(ground, stone, max(smoothstep(6.0,24.0,world.y), .5*(1.0-N.y)));
    // Low, irregular patches of damp gravel soften the transition at the waterline.
    float wetHeight = mix(.30,.95,noise(world.xz*.19));
    float wetness = 1.0-smoothstep(.02,wetHeight,world.y);
    vec3 albedo = ground;
    float specularWeight = .10;
    float shininess = 22.0;
    if (surfaceType == 1.0) {
        float needles = noise(world.xz*.85+world.y*.35);
        albedo = mix(vec3(.016,.037,.029),vec3(.060,.109,.076),needles);
        specularWeight = .022;
        shininess = 11.0;
        wetness = 0.0;
    } else if (surfaceType == 2.0) {
        albedo = mix(vec3(.028,.020,.018),vec3(.078,.052,.040),grain);
        specularWeight = .019;
        wetness = 0.0;
    } else if (surfaceType == 3.0) {
        albedo = mix(vec3(.075,.081,.090),vec3(.19,.18,.16),grain);
        specularWeight = .075;
        shininess = 36.0;
    }
    albedo *= mix(vec3(1),vec3(.54,.62,.66),wetness*.83);
    vec3 moon = normalize(vec3(-.53,.32,-1));
    // 环境光与月光压得较暗，让烟花点光源成为地面上的主要光照，闪烁对比更明显。
    vec3 color = albedo * (vec3(.008,.012,.027) + vec3(.015,.023,.046)*max(dot(N,moon),0.0));
    for (int i=0; i<int(lightCount); ++i) {
        vec3 offset = lights[i].position-world;
        float dist = max(length(offset), .001);
        vec3 L = offset/dist;
        vec3 H = normalize(L + V + vec3(0,.0001,0));
        float lambert = max(dot(N,L),0.0);
        float specular = specularWeight*mix(1.0,.43,wetness)*pow(max(dot(N,H),0.0),shininess);
        float range = max(lights[i].radius,1.0);
        float x = dist / range;
        // 衰减比常规更平缓，使数十米外的湖岸和山坡也能被爆炸照亮。
        float attenuation = 1.0 / (1.0+1.2*x+.8*x*x);
        color += lights[i].color * lights[i].power * flashGain * attenuation * lambert * (albedo + specular);
    }
    float haze = 1.0-exp(-max(0.0,length(eye-world)-30.0)*.0033);
    color = mix(color, vec3(.010,.016,.034), haze*.84);
    fragment = vec4(color,1.0);
}
