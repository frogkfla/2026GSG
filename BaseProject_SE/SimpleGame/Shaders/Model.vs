#version 330 core

layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Normal;
layout(location = 2) in vec2 a_UV;

uniform mat4 u_MVP;
uniform float u_Yaw;
out vec3 v_Normal;

void main()
{
    float c = cos(u_Yaw);
    float s = sin(u_Yaw);
    vec3 rotatedPosition = vec3(c * a_Position.x + s * a_Position.z,
        a_Position.y, -s * a_Position.x + c * a_Position.z);
    vec3 rotatedNormal = vec3(c * a_Normal.x + s * a_Normal.z,
        a_Normal.y, -s * a_Normal.x + c * a_Normal.z);
    gl_Position = u_MVP * vec4(rotatedPosition, 1.0);
    v_Normal = rotatedNormal;
}
