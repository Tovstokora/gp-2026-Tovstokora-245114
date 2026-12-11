#version 450 core

layout(location = 0) in vec3 aPos;

uniform mat4 uModel;

layout(std140, binding = 0) uniform FrameData
{
    mat4 uView;
    mat4 uProjection;
    vec4 uCameraPosition;
};

void main()
{
    gl_Position = uProjection * uView * uModel * vec4(aPos, 1.0);
}