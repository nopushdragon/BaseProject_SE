#version 330 core
layout(location=0) in mat4 a_Model;
layout(location=4) in vec4 a_Color;
layout(location=5) in vec4 a_Mesh;
layout(location=6) in vec4 a_Animation;
uniform samplerBuffer u_Vertices;
uniform samplerBuffer u_Bones;
uniform samplerBuffer u_Masks;
uniform mat4 u_ViewProjection;
uniform mat4 u_LightProjection;
out vec3 v_Position;
out vec3 v_Normal;
out vec3 v_Color;
out vec2 v_UV;
out float v_Material;
out vec4 v_Shadow;
out vec2 v_LocalUV;
flat out float v_Opacity;

mat4 bone(int base, int joint)
{
    int p = base + joint*4;
    return mat4(texelFetch(u_Bones,p),texelFetch(u_Bones,p+1),
                texelFetch(u_Bones,p+2),texelFetch(u_Bones,p+3));
}
void main()
{
    v_Position=vec3(0); v_Normal=vec3(0,1,0); v_Color=vec3(0);
    v_LocalUV=vec2(0); v_Opacity=abs(a_Color.w);
    v_UV=vec2(0); v_Material=a_Mesh.z < -1.5 ? 13 : 12; v_Shadow=vec4(0);
    gl_Position=vec4(2,2,2,1);
    if(gl_VertexID>=int(a_Mesh.y)) { return; }
    int p=(int(a_Mesh.x)+gl_VertexID)*7;
    vec4 position=texelFetch(u_Vertices,p);
    if(a_Mesh.z>=0 && texelFetch(u_Masks,int(a_Mesh.z)+int(position.w)).r>.5) { return; }
    vec3 normal=texelFetch(u_Vertices,p+1).xyz;
    vec4 weights=texelFetch(u_Vertices,p+3);
    ivec4 joints=ivec4(texelFetch(u_Vertices,p+4));
    mat4 skin=mat4(1);
    if(a_Color.w>0.)
    {
        skin=mat4(0);
        for(int i=0;i<4;i++)
        {
            if(weights[i]>0)
            {
                skin+=weights[i]*(bone(int(a_Animation.x),joints[i])*(1-a_Mesh.w)
                               +bone(int(a_Animation.y),joints[i])*a_Mesh.w);
            }
        }
    }
    vec3 local=position.xyz + texelFetch(u_Vertices,p+5).xyz*a_Animation.z
                            + texelFetch(u_Vertices,p+6).xyz*a_Animation.w;
    mat4 transform=a_Model*skin;
    vec4 world=transform*vec4(local,1);
    v_Position=world.xyz;
    // Baked monster clips contain non-uniform scale; inverse transpose preserves lighting.
    mat3 basis=mat3(transform);
    v_Normal=abs(determinant(basis))>0.000001 ? normalize(transpose(inverse(basis))*normal) : vec3(0,1,0);
    v_Color=texelFetch(u_Vertices,p+2).xyz*a_Color.xyz;
    v_Shadow=u_LightProjection*world;
    gl_Position=u_ViewProjection*world;
}
