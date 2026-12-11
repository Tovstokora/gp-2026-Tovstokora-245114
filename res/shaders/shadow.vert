#version 450 core

layout(location = 0) in vec3 aPos;

layout(std430, binding = 1) readonly buffer InstanceData
{
    vec4 instances[];
};

uniform mat4 uModel;
uniform mat4 uLightSpaceMatrix;
uniform bool uInstanced;

void main()
{
    vec3 position = aPos;

    if (uInstanced)
    {
        vec4 instance = instances[gl_InstanceID];
        position = position * instance.w + instance.xyz;
    }

    gl_Position =
        uLightSpaceMatrix * uModel * vec4(position, 1.0);
}