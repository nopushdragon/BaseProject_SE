#version 330 core
in vec3 v_Position;
in vec3 v_Normal;
in vec3 v_Color;
in vec2 v_UV;
in float v_Material;
in vec4 v_Shadow;
uniform sampler2D u_Atlas;
uniform sampler2D u_HouseAtlas;
uniform sampler2DArray u_GroundAtlas;
uniform float u_RegionSpacing;
uniform float u_WorldHalfWidth;
uniform sampler2D u_ShadowMap;
uniform float u_Time;
uniform vec3 u_Player;
uniform bool u_Level;
out vec4 FragColor;

float hash(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float visibility(vec3 normal)
{
    vec3 p = v_Shadow.xyz / v_Shadow.w * .5 + .5;

    if (p.x < 0 || p.x > 1 || p.y < 0 || p.y > 1 || p.z > 1)
    {
        return 1;
    }

    float bias = max(.0012 * (1 - dot(normal, normalize(vec3(-.6, 1, .4)))), .00035), s = 0;
    if (v_Material > 9.5)
    {
        // PCF neighbours lie on different depths on a sloped receiver plane.
        // Keep the new flat-color assets free of diagonal self-shadow striping.
        bias = max(bias, .0009);
    }

    for (int x = -1; x <= 1; x++)
    {
        for (int y = -1; y <= 1; y++)
        {
            s += p.z - bias <= texture(u_ShadowMap, p.xy + vec2(x, y) / 2048.0).r ? 1.0 : .24;
        }
    }

    return s / 9;
}

vec3 regionalGround(int region)
{
    float layer = float((region % 6) * 4);
    vec3 soil = texture(u_GroundAtlas, vec3(v_UV, layer)).rgb;
    vec3 grass = texture(u_GroundAtlas, vec3(v_UV, layer + 1)).rgb;
    vec3 path = texture(u_GroundAtlas, vec3(v_UV, layer + 2)).rgb;
    vec3 stones = texture(u_GroundAtlas, vec3(v_UV, layer + 3)).rgb;
    return mix(mix(mix(soil, grass, v_Color.r), path, v_Color.g), stones, v_Color.b);
}

void main()
{
    float mat = v_Material;
    vec3 c = v_Color, n = normalize(v_Normal);

    // Dither foliage between the camera and player; keep terrain and collision unchanged.
    if (u_Level && (((mat > 1.5 && mat < 2.5) && v_Position.y > .6) || (mat > 6.5 && mat < 7.5) ||
                    (mat > 3.5 && mat < 4.5) || (mat > 10.5 && mat < 11.5) || mat > 12.5))
    {
        vec3 relative = v_Position - (u_Player + vec3(0, 1, 0));
        vec2 projected = vec2(relative.x, relative.y * .779 - relative.z * .627);
        float hole = 1.0 - smoothstep(.60, 1.0, length(projected / vec2(2.8, 3.0)));
        if (dot(relative, vec3(0, 25, 31)) > 0 && hash(floor(gl_FragCoord.xy)) < hole * .95)
        {
            discard;
        }
    }

    if (mat > 11.5)
    {
        // Palette image samples are display RGB; the common HDR stage decodes them once.
    }
    else if (mat > 10.5)
    {
        vec4 tex = texture(u_HouseAtlas, v_UV);
        if (tex.a < .5)
        {
            discard;
        }
        c = tex.rgb;
    }
    else if (mat > 9.5)
    {
        float regionX = (v_Position.x + u_WorldHalfWidth) / u_RegionSpacing - .5;
        int last = int(round(2.0 * u_WorldHalfWidth / u_RegionSpacing)) - 1;
        int left = clamp(int(floor(regionX)), 0, last);
        int right = min(left + 1, last);
        float gateX = float(left + 1) * u_RegionSpacing - u_WorldHalfWidth;
        float t = smoothstep(gateX - 32, gateX + 32, v_Position.x);
        c = mix(regionalGround(left), regionalGround(right), t) * .80;
    }
    else if (mat > 7.5)
    {
        vec4 tex = texture(u_Atlas, v_UV);

        if (tex.a < .5)
        {
            discard;
        }

        c *= tex.rgb;
        n = vec3(0, .4, .9);
    }
    else
    {
        c *= .94 + hash(floor(v_Position.xz * 23)) * .12;

        if (mat > 1.5 && mat < 2.5)
        {
            vec2 p =
                abs(n.y) > .5 ? v_Position.xz : vec2(v_Position.x + v_Position.z, v_Position.y);
            p *= vec2(2.25, 3.2);
            p.x += mod(floor(p.y), 2) * .5;
            vec2 f = fract(p);
            float edge = min(min(f.x, 1 - f.x), min(f.y, 1 - f.y));
            c *= mix(.63, 1.06, smoothstep(.015, .09, edge)) * (.86 + hash(floor(p)) * .24);
        }

        if (mat > 2.5 && mat < 3.5)
        {
            vec2 p = vec2(v_Position.z * 3.5, v_Position.y * 4.6);
            p.x += mod(floor(p.y), 2) * .5;
            vec2 f = fract(p);
            c *= .80 + hash(floor(p)) * .26;
            c *= mix(.55, 1.18, smoothstep(.0, .15, f.y));
            c *= mix(.65, 1., smoothstep(.0, .08, min(f.x, 1 - f.x)));
        }

        if (mat > 3.5 && mat < 4.5)
        {
            c *= .83 + .17 * sin((v_Position.x + v_Position.z) * 35 + sin(v_Position.y * 6));
        }

        if (mat > 4.5 && mat < 5.5)
        {
            float wave =
                sin(v_Position.x * 3 + u_Time * .7 + sin(v_Position.z * 7 - u_Time)) * .5 + .5;
            c += vec3(.07, .10, .08) * pow(wave, 9);
        }
    }

    float diffuse = max(dot(n, normalize(vec3(-.6, 1, .4))), 0);
    vec3 light = vec3(.56, .62, .63) + vec3(.70, .60, .42) * diffuse * visibility(n);
    // Authored material/sprite colors are display-space colors. Light in linear HDR.
    c = pow(max(c, vec3(0)), vec3(2.2)) * light * 1.35;

    // Warm painted windows share the lantern accent without brightening the entire house.
    if (mat > 10.5 && mat < 11.5)
    {
        vec3 paint = texture(u_HouseAtlas, v_UV).rgb;
        if (paint.r > .7 && paint.g > .55 && paint.b < .4)
        {
            c = pow(paint, vec3(2.2)) * 2.1;
        }
    }

    if (mat > 8.5 && mat < 9.5)
    {
        c *= 2.3;
    }

    if (mat > 5.5 && mat < 6.5)
    {
        c = pow(v_Color, vec3(2.2)) * 4.0;
    }

    vec3 lamps[3] = vec3[3](vec3(2.5, 2, 3.1), vec3(-4, 2, -1), vec3(3, 2, -4));

    for (int i = 0; i < 3; i++)
    {
        c += vec3(.16, .065, .009) * exp(-length(v_Position - lamps[i]) * .68);
    }

    FragColor = vec4(c, 1);
}
