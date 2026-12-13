#version 330 core
in vec2 ndc;
out vec4 frag;
uniform mat4 inverseVP;
uniform vec3 eye;
uniform float grid, lake, water;
float line(vec2 p) {
    vec2 distance=abs(fract(p+.5)-.5)/max(fwidth(p),vec2(.00001));
    return 1.-smoothstep(.15,1.,min(distance.x,distance.y));
}
float hash(vec2 p) {return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}
void main(){
    vec4 farPoint=inverseVP*vec4(ndc,1,1);
    vec3 ray=normalize(farPoint.xyz/farPoint.w-eye);
    float altitude=max(0.,ray.y);
    vec3 sky=mix(vec3(.026,.052,.112),vec3(.135,.24,.37),exp(-5.*altitude));
    vec2 stars=vec2(atan(ray.z,ray.x),asin(ray.y))*145.;
    float h=hash(floor(stars));
    sky+=smoothstep(.982,1.,h)*smoothstep(.04,.35,altitude)*
        (1.-smoothstep(0.,.17,length(fract(stars)-.5)))*.55;
    float t=min(800.,(eye.y-lake)/max(.001,-ray.y));
    vec2 p=eye.xz+t*ray.xz;
    vec3 ground=mix(vec3(.024,.042,.078),vec3(.027,.10,.145),water);
    float minor=line(p/5.)*(1.-smoothstep(55.,135.,t));
    float major=line(p/20.)*(1.-smoothstep(90.,260.,t));
    ground+=grid*vec3(.10,.34,.41)*(.26*minor+.55*major);
    float haze=1.-smoothstep(0.,350.,t);
    frag=vec4(mix(sky,ground,ray.y<0.?haze:0.),1.);
}
