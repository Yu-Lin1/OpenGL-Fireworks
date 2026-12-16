#version 330 core
in vec3 world;
in vec3 shoreDistance;
in vec4 reflected;
out vec4 fragment;

struct Light { vec3 position; vec3 color; float power; float radius; };
uniform Light lights[12];
uniform float lightCount;
uniform vec3 eye;
uniform float time;
uniform float rippleEnabled;
uniform float reflectionEnabled;
uniform sampler2D reflectionTexture;
uniform float impactCount;
uniform vec3 impactPositionAge[16];
uniform vec3 impactColor[16];

float hash(vec2 p) {
    vec3 q = fract(vec3(p.xyx) * .1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}

float noise(vec2 p) {
    vec2 cell = floor(p);
    vec2 f = fract(p);
    f = f*f*(3.0-2.0*f);
    return mix(mix(hash(cell), hash(cell+vec2(1,0)), f.x),
               mix(hash(cell+vec2(0,1)), hash(cell+vec2(1,1)), f.x), f.y);
}

vec2 waveSlope(vec2 p, float phase, vec2 direction, float speed,
               float strength, float footprint) {
    float visible = 1.0-smoothstep(.35, 1.8, length(direction)*footprint);
    return normalize(direction) * cos(dot(p,direction)+phase+time*speed) * strength * visible;
}

vec2 lakeSlope(vec2 p, float footprint) {
    float phase = 3.0*noise(p*.041);
    float gust = mix(.45,1.0,noise(p*.079+vec2(.055,-.032)*time));
    vec2 slope = waveSlope(p, phase, vec2(.34,.52), .75, .022, footprint);
    slope += waveSlope(p, -phase, vec2(-.49,.88), -.95, .018, footprint);
    slope += waveSlope(p, phase*1.8, vec2(.66,1.63), 1.54, .018, footprint);
    slope += waveSlope(p, phase, vec2(-1.28,1.87), -1.31, .013, footprint);
    slope += waveSlope(p, -phase*2.0, vec2(1.89,3.77), 2.16, .010, footprint);
    slope += waveSlope(p, phase, vec2(-2.23,4.36), -2.48, .008, footprint);
    return slope*gust*rippleEnabled;
}

vec3 reflectedColor(vec2 uv, vec2 spread) {
    vec3 color = vec3(0);
    // A small Gaussian filter softens the reflection without a separate render pass.
    for (int y=-1; y<=1; ++y) {
        for (int x=-1; x<=1; ++x) {
            float weight = (x == 0 ? .5 : .25) * (y == 0 ? .5 : .25);
            color += texture(reflectionTexture,clamp(uv+vec2(x,y)*spread,0.0,1.0)).rgb * weight;
        }
    }
    // Compress intense HDR sparks before the final bloom pass, preserving hue.
    float peak = max(color.r,max(color.g,color.b));
    // Lift bright, sparse firework highlights without lifting the dark sky.
    return color * (1.0 + .9*smoothstep(.045,.40,peak)) / (1.0 + .18*peak);
}

void main() {
    vec2 p = world.xz;
    float footprint = max(length(dFdx(p)),length(dFdy(p)));
    vec2 slope = lakeSlope(p,footprint);
    vec3 impactGlints = vec3(0.0);
    for (int i = 0; i < int(impactCount); ++i) {
        vec3 impact = impactPositionAge[i];
        float age = impact.z;
        vec2 offset = p - impact.xy;
        float distanceToImpact = length(offset);
        if (distanceToImpact > 4.0 || age >= 1.1) continue;
        float fade = 1.0 - smoothstep(0.15,1.1,age);
        float front = distanceToImpact - age*2.8;
        float width = .12 + min(footprint,.25);
        float ring = exp(-abs(front)/width);
        float inner = exp(-abs(front+.36)/width)*smoothstep(.08,.22,age);
        float spark = exp(-distanceToImpact*8.0-age*23.0);
        impactGlints += (impactColor[i] + .16) * (spark*.7 + (ring+.35*inner)*fade*.17);
        slope += rippleEnabled * offset / max(distanceToImpact,.1) *
                 sin(front*12.0)*ring*fade*.026;
    }
    vec3 N = normalize(vec3(-slope.x,1.0,-slope.y));
    vec3 toEye = eye-world;
    float distanceToEye = length(toEye);
    vec3 V = toEye / max(distanceToEye,.001);
    float facing = clamp(dot(V,N),0.0,1.0);
    float fresnel = .02+.98*pow(1.0-facing,5.0);

    float fromBank = min(min(shoreDistance.x,shoreDistance.y),shoreDistance.z);
    // Blend the submerged gravel gradually, with irregular gaps along the shelf.
    float sediment = noise(p*.13);
    float shelfWidth = mix(6.0,17.0,noise(p*.067));
    float bedVisibility = (1.0-smoothstep(0.0,shelfWidth,fromBank)) *
                          mix(.40,.88,smoothstep(.18,.78,sediment));
    float fineGravel = mix(noise(p*2.8),.5,smoothstep(.25,1.1,footprint));
    float gravel = .58*fineGravel + .42*noise(p*.58);
    vec3 gravelColor = mix(vec3(.19,.135,.100),vec3(.38,.31,.23),gravel);
    vec3 deep = vec3(.0022,.0060,.0110);
    vec3 shallow = deep + gravelColor * vec3(.024,.044,.064);
    vec3 water = mix(deep,shallow,bedVisibility);
    vec3 sky = vec3(.012,.020,.037);
    float distanceBlur = smoothstep(24.0,155.0,distanceToEye);
    if (reflectionEnabled > .5 && reflected.w > 0.0) {
        vec2 uv = reflected.xy/reflected.w*.5+.5;
        // Short crests stretch bright reflections in the viewing direction.
        vec2 along = V.xz / max(length(V.xz),.001);
        vec2 across = vec2(along.y,-along.x);
        vec2 wind = p + vec2(.15,-.24)*time;
        float chop = noise(wind*vec2(.68,4.3)) - .5;
        chop += .50*(noise(wind*vec2(1.35,8.1)+time*.28)-.5);
        chop *= rippleEnabled*(1.0-smoothstep(.12,.8,footprint));
        uv.x += dot(slope,across) * .13;
        uv.y += dot(slope,along)*.46 + chop*.032;
        vec2 edge = min(uv,1.0-uv);
        float visible = smoothstep(0.0,.035,min(edge.x,edge.y));
        vec2 pixel = 1.0/vec2(textureSize(reflectionTexture,0));
        vec2 spread = pixel * mix(vec2(.75,1.15),vec2(2.6,3.4),distanceBlur);
        spread *= 1.0 + .25*bedVisibility;
        sky = mix(sky,reflectedColor(uv,spread),visible);
    }
    // Mild changes in roughness break up the regular mirror image in the foreground.
    float ripplePatches = noise(p*vec2(.24,.59)+vec2(.035,-.027)*time);
    float roughness = mix(1.0,mix(.63,1.0,ripplePatches),rippleEnabled*(1.0-distanceBlur*.6));
    float reflectance = (.105+.76*fresnel) * mix(1.0,.82,bedVisibility) * roughness;
    vec3 color = mix(water,sky,reflectance);
    for (int i=0; i<int(lightCount); ++i) {
        vec3 delta = lights[i].position-world;
        float dist = max(length(delta),.001);
        vec3 L = delta/dist;
        vec3 H = normalize(V+L+vec3(0,.0001,0));
        float x = dist/max(lights[i].radius,1.0);
        float lambert = max(dot(N,L),0.0);
        float glint = pow(max(dot(N,H),0.0),135.0);
        float glintVariation = mix(.34, .88, noise(p*vec2(.46,1.27)+vec2(.08,-.11)*time));
        glintVariation = mix(1.0,glintVariation,rippleEnabled);
        color += lights[i].color * lights[i].power *
                 ((.0025+.004*bedVisibility)*lambert+.14*glint*glintVariation*lambert)/(1.0+2.0*x+1.4*x*x);
    }
    fragment = vec4(color + impactGlints,1.0);
}
