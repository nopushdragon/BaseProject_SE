#version 330 core
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Normal;
layout(location = 2) in vec3 a_Color;
layout(location = 3) in vec2 a_UV;
layout(location = 4) in float a_Material;
uniform mat4 u_ViewProjection;
uniform mat4 u_Model;
uniform mat4 u_LightProjection;
uniform float u_Time;
out vec3 v_Position;
out vec3 v_Normal;
out vec3 v_Color;
out vec2 v_UV;
out float v_Material;
out vec4 v_Shadow;

void main()
{
    vec3 p = (u_Model * vec4(a_Position, 1)).xyz;

    if (a_Material > 6.5 && a_Material < 7.5)
    {
        p.x += sin(p.x * 1.5 + p.z + u_Time * 1.4) * .035 * max(p.y, 0.0);
    }

    v_Position = p;
    v_Normal = normalize(transpose(inverse(mat3(u_Model))) * a_Normal);
    v_Color = a_Color;
    v_UV = a_UV;
    v_Material = a_Material;
    v_Shadow = u_LightProjection * vec4(p, 1);
    gl_Position = u_ViewProjection * vec4(p, 1);
}
