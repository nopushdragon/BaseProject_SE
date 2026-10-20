#version 330 core
in vec2 v_UV;
in float v_Material;
uniform sampler2D u_Atlas;
uniform sampler2D u_HouseAtlas;

void main()
{
    if (v_Material > 10.5 && v_Material < 11.5 && texture(u_HouseAtlas, v_UV).a < .5)
    {
        discard;
    }
    if (v_Material > 7.5 && v_Material < 9.5 && texture(u_Atlas, v_UV).a < .5)
    {
        discard;
    }
}
