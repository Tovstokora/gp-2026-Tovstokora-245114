#version 450 core

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aColor;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec3 aNormal;

layout(std140, binding = 0) uniform FrameData
{
    mat4 uView;
    mat4 uProjection;
    vec4 uCameraPosition;
};

uniform mat4 uModel;
uniform mat3 uNormalMatrix;

out vec3 vWorldPos;
out vec3 vNormal;
out vec3 vColor;
out vec2 vUV;

void main()
{
    vec4 worldPos = uModel * vec4(aPos, 1.0);

    vWorldPos = worldPos.xyz;
    vNormal = uNormalMatrix * aNormal;
    vColor = aColor;
    vUV = aUV;

    gl_Position = uProjection * uView * worldPos;
}