#version 330 core
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Normal;
layout(location = 2) in vec3 a_Color;
layout(location = 3) in vec2 a_UV;
layout(location = 4) in float a_Material;
layout(location = 5) in mat4 a_InstanceModel;
layout(location = 9) in vec3 a_InstanceColor;
layout(location = 10) in vec4 a_InstanceUV;
layout(location = 11) in vec4 a_InstanceParameters;
uniform bool u_Instanced;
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
out vec2 v_LocalUV;
flat out float v_Opacity;
uniform int u_FadeCount;
uniform ivec2 u_FadeRanges[16];

void main()
{
    mat4 model = u_Instanced ? a_InstanceModel : u_Model;
    vec3 local = a_Position;
    if (u_Instanced && a_InstanceParameters.w > .5)
    {
        float radius = mix(a_InstanceParameters.y,
                           max(0.0, a_InstanceParameters.y - a_InstanceParameters.z), a_UV.x);
        local.xz *= radius;
    }
    vec3 p = (model * vec4(local, 1)).xyz;

    if (a_Material > 6.5 && a_Material < 7.5)
    {
        p.x += sin(p.x * 1.5 + p.z + u_Time * 1.4) * .035 * max(p.y, 0.0);
    }

    v_LocalUV = a_UV;
    v_Opacity = 1.;
    if (!u_Instanced)
    {
        for (int i = 0; i < u_FadeCount; ++i)
        {
            if (gl_VertexID >= u_FadeRanges[i].x && gl_VertexID < u_FadeRanges[i].y)
            {
                v_Opacity = .38;
                break;
            }
        }
    }
    v_Position = p;
    v_Normal = normalize(transpose(inverse(mat3(model))) * a_Normal);
    v_Color = u_Instanced ? a_InstanceColor : a_Color;
    v_UV = u_Instanced ? mix(a_InstanceUV.xy, a_InstanceUV.zw, a_UV) : a_UV;
    v_Material = u_Instanced ? a_InstanceParameters.x : a_Material;
    v_Shadow = u_LightProjection * vec4(p, 1);
    gl_Position = u_ViewProjection * vec4(p, 1);
}
