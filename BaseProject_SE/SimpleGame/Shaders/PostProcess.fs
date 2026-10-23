#version 330

in vec2 v_UV;
uniform sampler2D u_Scene;
uniform vec2 u_Resolution;
uniform float u_Time;
uniform int u_LightCount;
uniform vec4 u_Lights[8];
uniform vec3 u_LightColors[8];
layout(location = 0) out vec4 FragColor;

void main()
{
    vec3 color = texture(u_Scene, v_UV).rgb;
    vec2 texel = 1.5 / u_Resolution;
    vec3 glow = vec3(0.0);
    glow += max(texture(u_Scene, v_UV + vec2( texel.x, 0.0)).rgb - vec3(0.70), vec3(0.0));
    glow += max(texture(u_Scene, v_UV + vec2(-texel.x, 0.0)).rgb - vec3(0.70), vec3(0.0));
    glow += max(texture(u_Scene, v_UV + vec2(0.0,  texel.y)).rgb - vec3(0.70), vec3(0.0));
    glow += max(texture(u_Scene, v_UV + vec2(0.0, -texel.y)).rgb - vec3(0.70), vec3(0.0));
    glow += max(texture(u_Scene, v_UV + texel).rgb - vec3(0.70), vec3(0.0));
    glow += max(texture(u_Scene, v_UV - texel).rgb - vec3(0.70), vec3(0.0));
    color += glow * 0.12;

    for (int i = 0; i < u_LightCount; ++i)
    {
        vec2 pixelDelta = (v_UV - u_Lights[i].xy) * u_Resolution;
        float falloff = max(0.0, 1.0 - length(pixelDelta) / u_Lights[i].z);
        color += u_LightColors[i] * (falloff * falloff) * u_Lights[i].w;
    }

    color *= vec3(1.045, 1.0, 0.93);
    color = color / (color + vec3(0.22));
    color = mix(vec3(dot(color, vec3(0.299, 0.587, 0.114))), color, 1.12);
    float distanceFromCenter = length((v_UV - vec2(0.5)) * vec2(u_Resolution.x / u_Resolution.y, 1.0));
    float vignette = 1.0 - smoothstep(0.30, 0.82, distanceFromCenter) * 0.24;
    float grain = sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233)) + u_Time * 19.0) * 0.003;
    color = clamp(color * vignette + grain, 0.0, 1.0);
    FragColor = vec4(color, 1.0);
}
