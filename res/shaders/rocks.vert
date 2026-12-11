#version 450 core

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;

layout(std140, binding = 0) uniform FrameData
{
    mat4 uView;
    mat4 uProjection;
    vec4 uCameraPosition;
};

layout(std430, binding = 1) readonly buffer InstanceData
{
    vec4 instances[];
};

uniform mat4 uModel;
uniform mat3 uNormalMatrix;

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUV;

void main()
{
    vec4 instance = instances[gl_InstanceID];

    vec3 localPos = aPos * instance.w + instance.xyz;
    vec4 worldPos = uModel * vec4(localPos, 1.0);

    vWorldPos = worldPos.xyz;
    vNormal = uNormalMatrix * aNormal;
    vUV = aUV;

    gl_Position = uProjection * uView * worldPos;
}