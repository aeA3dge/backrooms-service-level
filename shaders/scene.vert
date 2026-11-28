#version 330 core

layout (location = 0) in vec3 position;
layout (location = 1) in vec3 normal;
layout (location = 2) in vec2 uv;
layout (location = 3) in vec3 color;
layout (location = 4) in float material;

uniform mat4 projectionView;

out vec3 worldPosition;
out vec3 surfaceNormal;
out vec2 surfaceUV;
out vec3 surfaceColor;
flat out int surfaceMaterial;

void main() {
    worldPosition = position;
    surfaceNormal = normal;
    surfaceUV = uv;
    surfaceColor = color;
    surfaceMaterial = int(material);
    gl_Position = projectionView * vec4(position, 1.0);
}
