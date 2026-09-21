#version 330 core
in vec2 v_UV;
in float v_Material;
uniform sampler2D u_Atlas;

void main()
{
    if (v_Material > 7.5 && texture(u_Atlas, v_UV).a < .5)
    {
        discard;
    }
}
