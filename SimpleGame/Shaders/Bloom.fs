#version 330 core
in vec2 v_UV;
uniform sampler2D u_Source;
uniform vec2 u_Texel;
uniform int u_Mode;
out vec4 FragColor;

vec3 bright(vec3 c)
{
    float peak = max(c.r, max(c.g, c.b));
    float knee = clamp((peak - .7) / .6, 0., 1.);
    float energy = max(peak - 1., 0.) + knee * knee * .15;

    return c * (energy / max(peak, .0001));
}

void main()
{
    vec3 c = vec3(0);

    if (u_Mode == 0)
    {
        for (int x = -1; x <= 1; x += 2)
        {
            for (int y = -1; y <= 1; y += 2)
            {
                c += bright(texture(u_Source, v_UV + vec2(x, y) * u_Texel * .5).rgb) * .25;
            }
        }
    }
    else
    {
        vec2 axis = u_Mode == 1 ? vec2(u_Texel.x, 0) : vec2(0, u_Texel.y);
        c = texture(u_Source, v_UV).rgb * .227027;
        c += (texture(u_Source, v_UV + axis * 1.384615).rgb +
              texture(u_Source, v_UV - axis * 1.384615).rgb) *
             .316216;
        c += (texture(u_Source, v_UV + axis * 3.230769).rgb +
              texture(u_Source, v_UV - axis * 3.230769).rgb) *
             .070270;
    }

    FragColor = vec4(c, 1);
}
