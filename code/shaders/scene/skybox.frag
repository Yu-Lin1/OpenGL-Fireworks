#version 330 core
in vec3 ray;
out vec4 fragment;

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float noise(vec2 p) {
    vec2 cell = floor(p), f = fract(p);
    f = f*f*(3.0-2.0*f);
    return mix(mix(hash(cell), hash(cell+vec2(1,0)), f.x),
               mix(hash(cell+vec2(0,1)), hash(cell+vec2(1,1)), f.x), f.y);
}

vec3 stars(vec2 uv, vec2 grid, float threshold) {
    vec2 p = uv * grid, cell = floor(p);
    // Wrap longitude so the star field has no seam.
    cell.x = mod(cell.x, grid.x);
    float seed = hash(cell);
    vec2 offset = .22 * vec2(hash(cell + 52.0), hash(cell + 87.0)) - .11;
    float r = length(fract(p) - .5 - offset);
    float glow = (1.0 - smoothstep(.014, .11, r)) * step(threshold, seed);
    vec3 tint = mix(vec3(.34,.58,1), vec3(1,.72,.43), hash(cell + 21.0));
    return tint * glow * (.10 + .83 * pow(seed, 18.0));
}

void main() {
    vec3 d = normalize(ray);
    vec2 uv = vec2(atan(d.z,d.x) / 6.2831853 + .5, asin(clamp(d.y,-1,1)) / 3.14159265 + .5);
    float height = max(d.y,0.0);
    vec3 color = mix(vec3(.018,.028,.058), vec3(.0018,.0032,.012), smoothstep(0.0,.58,height));
    float haze = noise(uv*25.0)*.6 + noise(uv*59.0)*.3 + noise(uv*132.0)*.1;
    float offset = (dot(d,normalize(vec3(.64,-.78,.43)))+.23)*6.8;
    float lane = exp(-offset*offset);
    color += vec3(.009,.010,.030) * lane * pow(haze,1.9);
    color += smoothstep(.005,.19,d.y) *
        (stars(uv,vec2(420,210),.95) + stars(uv,vec2(176,88),.976));
    vec3 moon = normalize(vec3(-.53,.32,-1.0));
    float disk = distance(d,moon);
    float cut = distance(d,normalize(moon+vec3(.009,.005,-.001)));
    color += vec3(.50,.67,.94) * (1.0-smoothstep(.012,.014,disk)) * smoothstep(.012,.014,cut);
    color += vec3(.015,.023,.053) * exp(-disk*23.0);
    color = max(vec3(0), color + (hash(gl_FragCoord.xy)-.5)*.0012);
    fragment = vec4(color,1.0);
}
