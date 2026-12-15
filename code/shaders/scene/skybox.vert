#version 330 core
uniform mat4 inverseViewProjection;
out vec3 ray;
void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2.0 - 1.0;
    ray = (inverseViewProjection * vec4(p, 1.0, 1.0)).xyz;
    gl_ClipDistance[0] = 1.0;
    gl_Position = vec4(p, 1.0, 1.0);
}
