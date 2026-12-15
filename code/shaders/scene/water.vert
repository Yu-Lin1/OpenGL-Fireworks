#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 bankDistances;
uniform mat4 viewProjection;
uniform mat4 reflectionProjection;
out vec3 world;
out vec3 shoreDistance;
out vec4 reflected;
void main() {
    world = position;
    shoreDistance = bankDistances;
    reflected = reflectionProjection * vec4(position,1.0);
    gl_Position = viewProjection * vec4(position,1.0);
}
