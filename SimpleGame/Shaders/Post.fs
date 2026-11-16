#version 330 core
in vec2 v_UV;
uniform sampler2D u_Scene;
uniform sampler2D u_Depth;
uniform sampler2D u_Bloom;
uniform vec2 u_Resolution;
uniform vec2 u_FocusUV;
uniform float u_FocusDepth;
uniform float u_Exposure;
uniform int u_Blur;
uniform int u_BloomOn;
uniform int u_Vignette;
uniform bool u_Invasion;
out vec4 FragColor;

vec3 tonemap(vec3 x)
{
    // ACES-style fitted curve for SDR display of a floating-point HDR scene.
    return clamp((x * (2.51 * x + .03)) / (x * (2.43 * x + .59) + .14), 0., 1.);
}

void main()
{
    float depth = mix(.1, 140., texture(u_Depth, v_UV).r);
    float radius = length((v_UV - u_FocusUV) * 2.);
    float edge = smoothstep(.36, 1.10, radius);
    float defocus = smoothstep(4., 24., abs(depth - u_FocusDepth));
    float blur = u_Blur != 0 ? max(edge * 6.5, defocus * 3.5) : 0.;
    vec3 c = texture(u_Scene, v_UV).rgb;

    if (blur > .02)
    {
        vec3 total = c * 2.;
        float weight = 2.;
        // Disk taps prevent a visible square blur pattern at the corners.
        for (int i = 0; i < 16; i++)
        {
            float angle = float(i) * 2.399963;
            float r = sqrt((float(i) + .5) / 16.);
            vec2 uv = v_UV + vec2(cos(angle), sin(angle)) * r * blur / u_Resolution;
            float sampleDepth = mix(.1, 140., texture(u_Depth, uv).r);
            float w = exp(-abs(sampleDepth - depth) * .65);
            total += texture(u_Scene, uv).rgb * w;
            weight += w;
        }

        c = total / weight;
    }

    if (u_BloomOn != 0)
    {
        c += texture(u_Bloom, v_UV).rgb * .22;
    }

    if (u_Invasion)
    {
        c *= vec3(.47, .40, .56);
        c += vec3(.015, .004, .020) * edge;
    }
    c = tonemap(c * u_Exposure);
    // Separate screen-edge darkening from world-space atmospheric fog.
    if (u_Vignette != 0)
    {
        c *= 1. - .47 * smoothstep(.35, 1.32, radius);
    }

    c = pow(max(c, vec3(0)), vec3(1. / 2.2));
    FragColor = vec4(c, 1);
}
