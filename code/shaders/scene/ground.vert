#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in float material;
uniform mat4 viewProjection;
out vec3 world;
out vec3 surfaceNormal;
flat out float surfaceType;
void main() {
    world = position;
    surfaceNormal = normal;
    surfaceType = material;
    gl_ClipDistance[0] = position.y;
    gl_Position = viewProjection * vec4(position, 1.0);
}
