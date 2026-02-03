#version 330 core

struct Light {
    vec3 pos;     // Position
    vec3 kA;      // Ambient component
    vec3 kD;      // Diffuse component
    vec3 kS;      // Specular component
};

struct Material {
    vec3 kA;
    vec3 kD;
    vec3 kS;
    float shine;
};

in vec3 chNor;
in vec3 chFragPos;
in vec4 chCol;
in vec2 chTex;

out vec4 outCol;

uniform Light uLight;                           // original main light
uniform Material uMaterial;
uniform vec3 uViewPos;
uniform vec3 uObjectColor;                      // per-object base color/tint

const int MAX_POINT_LIGHTS = 1;
uniform int uNumPointLights;                    // usually 0 or 1 in your case
uniform Light uPointLights[MAX_POINT_LIGHTS];

uniform sampler2D uTexture;
uniform int uUseTexture;

vec3 CalcPointLight(Light light, vec3 normal, vec3 fragPos, vec3 viewDir) {
    vec3 lightDir = normalize(light.pos - fragPos);
    vec3 reflectDir = reflect(-lightDir, normal);

    vec3 ambient  = light.kA * uMaterial.kA;
    float diff    = max(dot(normal, lightDir), 0.0);
    vec3 diffuse  = light.kD * (diff * uMaterial.kD);
    float spec    = pow(max(dot(viewDir, reflectDir), 0.0), uMaterial.shine);
    vec3 specular = light.kS * (spec * uMaterial.kS);

    return ambient + diffuse + specular;
}

void main()
{
    vec3 normal    = normalize(chNor);
    vec3 viewDir   = normalize(uViewPos - chFragPos);

    vec3 totalLighting = vec3(0.0);

    {
        vec3 lightDir = normalize(uLight.pos - chFragPos);
        vec3 reflectDir = reflect(-lightDir, normal);

        vec3 ambient  = uLight.kA * uMaterial.kA;
        float diff    = max(dot(normal, lightDir), 0.0);
        vec3 diffuse  = uLight.kD * (diff * uMaterial.kD);
        float spec    = pow(max(dot(viewDir, reflectDir), 0.0), uMaterial.shine);
        vec3 specular = uLight.kS * (spec * uMaterial.kS);

        totalLighting += ambient + diffuse + specular;
    }

    for (int i = 0; i < uNumPointLights; ++i) {
        totalLighting += CalcPointLight(uPointLights[i], normal, chFragPos, viewDir);
    }

    // Base color = object color * vertex color * lighting
    vec3 litColor = totalLighting * uObjectColor * chCol.rgb;

    // NEW: decide whether to use texture or not
    vec4 finalColor;
    if (uUseTexture == 1) {
        vec4 texColor = texture(uTexture, chTex);
        finalColor = texColor * vec4(uObjectColor, chCol.a);
        // Alternative (most common for HUD): ignore lighting for 2D overlay
        // finalColor = texColor * vec4(uObjectColor, chCol.a);
    } else {
        finalColor = vec4(litColor, chCol.a);
    }

    outCol = vec4(clamp(finalColor, 0.0, 1.0));
}