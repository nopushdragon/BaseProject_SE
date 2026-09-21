#version 330 core
in vec2 v_UV;
uniform sampler2D u_Scene;
uniform sampler2D u_Depth;
uniform vec3 u_Eye;
uniform vec3 u_Forward;
uniform vec3 u_Up;
uniform vec2 u_HalfExtent;
uniform float u_Time;
uniform int u_Fog;
out vec4 FragColor;

void main()
{
    float d = mix(.1, 140., texture(u_Depth, v_UV).r);
    vec2 plane = (v_UV * 2. - 1.) * u_HalfExtent;
    vec3 world = u_Eye + vec3(plane.x, 0, 0) + u_Up * plane.y + u_Forward * d;
    // Restore prototype 01's camera-distance range and density exactly.
    float fog = smoothstep(39., 83., length(world - u_Eye)) * .86;
    fog *= .83 + .17 * sin(world.x * .055 + u_Time * .055);

    if (u_Fog == 0)
    {
        fog = 0.;
    }

    vec3 scene = texture(u_Scene, v_UV).rgb;
    // Fog is composed before bright extraction, so distant lights attenuate too.
    vec3 fogColor = vec3(.175, .215, .205);
    FragColor = vec4(mix(scene, fogColor, fog), 1);
}
