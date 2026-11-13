#version 330 core

in vec3 v_Normal;
uniform vec4 u_Color;
uniform vec3 u_Tint;
layout(location = 0) out vec4 FragColor;

void main()
{
    vec3 normal = normalize(v_Normal);
    float light = 0.42 + 0.58 * max(dot(normal, normalize(vec3(-0.4, 0.7, 1.0))), 0.0);
    FragColor = vec4(u_Color.rgb * u_Tint * light, u_Color.a);
}
