#version 330

in vec3 a_Position;
in vec2 a_UV;
uniform vec4 u_Trans;
uniform vec4 u_UVRect;
uniform int u_Diamond;
uniform float u_Rotation;
out vec2 v_UV;

void main()
{
    vec2 position = a_Position.xy;
    if (u_Diamond != 0)
        position = vec2((a_Position.x + a_Position.y) * 0.5, (a_Position.y - a_Position.x) * 0.5);
    vec2 scaledPosition = position * u_Trans.zw;
    float rotationCos = cos(u_Rotation);
    float rotationSin = sin(u_Rotation);
    mat2 rotation = mat2(rotationCos, rotationSin, -rotationSin, rotationCos);
    gl_Position = vec4(rotation * scaledPosition + u_Trans.xy, 0.0, 1.0);
    v_UV = a_UV * u_UVRect.zw + u_UVRect.xy;
}
