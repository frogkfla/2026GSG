#version 330

in vec2 v_UV;
uniform sampler2D u_Texture;
uniform vec4 u_Tint;
layout(location = 0) out vec4 FragColor;

void main()
{
    vec4 sampleColor = texture(u_Texture, v_UV);
    FragColor = vec4(sampleColor.rgb * u_Tint.rgb, sampleColor.a * u_Tint.a);
}
