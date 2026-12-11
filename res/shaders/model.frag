#version 450 core

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;

layout(binding = 0) uniform sampler2D uTexture;

uniform vec3 uColor;
uniform bool uHasTexture;



uniform vec3 uLightDirection;
uniform vec3 uLightColor;
uniform bool uLightEnabled;
uniform vec3 uBaseColor;
uniform float uShininess;
uniform bool uPointEnabled;
uniform vec3 uPointPosition;
uniform vec3 uPointColor;
uniform bool uSpotEnabled;
uniform vec3 uSpotPosition;
uniform vec3 uSpotDirection;
uniform vec3 uSpotColor;
uniform float uSpotInnerCos;
uniform float uSpotOuterCos;
out vec4 FragColor;
layout(binding = 1) uniform sampler2D uShadowMap;

uniform mat4 uLightSpaceMatrix;
uniform float uShadowBias;

float calculateShadow(float diffuse)
{
    vec4 lightPosition =
        uLightSpaceMatrix * vec4(vWorldPos, 1.0);

    vec3 projected = lightPosition.xyz / lightPosition.w;
    projected = projected * 0.5 + 0.5;

    if (projected.x < 0.0 || projected.x > 1.0 ||
        projected.y < 0.0 || projected.y > 1.0 ||
        projected.z < 0.0 || projected.z > 1.0)
    {
        return 0.0;
    }

    float bias = max(
        uShadowBias * (1.0 - diffuse),
        uShadowBias * 0.1);

    vec2 texelSize =
        1.0 / vec2(textureSize(uShadowMap, 0));

    float shadow = 0.0;

    for (int y = -1; y <= 1; ++y)
    {
        for (int x = -1; x <= 1; ++x)
        {
            float closestDepth = texture(
                uShadowMap,
                projected.xy + vec2(x, y) * texelSize).r;

            if (projected.z - bias > closestDepth)
                shadow += 1.0;
        }
    }

    return shadow / 9.0;
}
layout(std140, binding = 0) uniform FrameData
{
    mat4 uView;
    mat4 uProjection;
    vec4 uCameraPosition;
};
void main()
{

    vec4 color = vec4(uColor, 1.0);

    if (uHasTexture)
        color *= texture(uTexture, vUV);

    vec3 albedo = color.rgb * uBaseColor;

    vec3 N = normalize(vNormal);
    vec3 L = normalize(-uLightDirection);
    vec3 V = normalize(uCameraPosition.xyz - vWorldPos);
    vec3 H = normalize(L + V);

    float diffuse = max(dot(N, L), 0.0);

    float specular = 0.0;
    if (diffuse > 0.0)
    {
        specular = pow(max(dot(N, H), 0.0), uShininess);
    }

        vec3 ambientColor = 0.15 * albedo;

    vec3 diffuseColor = vec3(0.0);
    vec3 specularColor = vec3(0.0);

            if (uLightEnabled && diffuse > 0.0)
    {
        float visibility = 1.0 - calculateShadow(diffuse);

        diffuseColor =
            uLightColor * diffuse * albedo * visibility;

        specularColor =
            uLightColor * 0.25 * specular * visibility;
    }
        if (uPointEnabled)
    {
        vec3 toPoint = uPointPosition - vWorldPos;
        float pointDistance = max(length(toPoint), 0.0001);

        vec3 pointL = toPoint / pointDistance;
        vec3 pointH = normalize(pointL + V);

        float pointDiffuse = max(dot(N, pointL), 0.0);

        float pointSpecular = 0.0;
        if (pointDiffuse > 0.0)
        {
            pointSpecular = pow(
                max(dot(N, pointH), 0.0),
                uShininess);
        }

        float attenuation = 1.0 /
            (1.0 + 0.09 * pointDistance
                 + 0.032 * pointDistance * pointDistance);

        diffuseColor +=
            uPointColor * pointDiffuse * albedo * attenuation;

        specularColor +=
            uPointColor * 0.25 * pointSpecular * attenuation;
    }
        if (uSpotEnabled)
    {
        vec3 toSpot = uSpotPosition - vWorldPos;
        float spotDistance = max(length(toSpot), 0.0001);
        vec3 spotL = toSpot / spotDistance;

        float theta = dot(
            spotL,
            normalize(-uSpotDirection));

        float cone = clamp(
            (theta - uSpotOuterCos) /
            (uSpotInnerCos - uSpotOuterCos),
            0.0,
            1.0);

        if (cone > 0.0)
        {
            vec3 spotH = normalize(spotL + V);

            float spotDiffuse = max(dot(N, spotL), 0.0);

            float spotSpecular = 0.0;
            if (spotDiffuse > 0.0)
            {
                spotSpecular = pow(
                    max(dot(N, spotH), 0.0),
                    uShininess);
            }

            float attenuation = 1.0 /
                (1.0 + 0.09 * spotDistance
                     + 0.032 * spotDistance * spotDistance);

            diffuseColor +=
                uSpotColor * spotDiffuse * albedo
                * attenuation * cone;

            specularColor +=
                uSpotColor * 0.25 * spotSpecular
                * attenuation * cone;
        }
    }

    FragColor = vec4(
        ambientColor + diffuseColor + specularColor,
        color.a);
}