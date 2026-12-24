#version 450

layout(location = 0) in vec3 inWorldPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUV;

struct PointLightData {
    vec3 position;
    float range;
    vec3 color;
    float intensity;
};

layout(set = 0, binding = 0) uniform CameraUBO {
    mat4 view;
    mat4 proj;
    vec3 cameraPos;
    float fogDensity;
    vec3 sunDirection;
    float sunIntensity;
    vec3 sunColor;
    int pointLightCount;
    vec3 fogColor;
    float _pad0;
    PointLightData pointLights[4];
} ubo;

layout(push_constant) uniform DrawPC {
    mat4 model;
    vec3 albedo;
    float metallic;
    float roughness;
} pc;

layout(location = 0) out vec4 outColor;

const float PI = 3.14159265359;

float distributionGGX(vec3 N, vec3 H, float roughness) {
    float a = roughness * roughness;
    float a2 = a * a;
    float NdotH = max(dot(N, H), 0.0);
    float denom = (NdotH * NdotH * (a2 - 1.0) + 1.0);
    return a2 / max(PI * denom * denom, 0.0001);
}

float geometrySchlickGGX(float NdotV, float roughness) {
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return NdotV / max(NdotV * (1.0 - k) + k, 0.0001);
}

vec3 fresnelSchlick(float cosTheta, vec3 F0) {
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 calcBRDF(vec3 N, vec3 V, vec3 L, vec3 radiance, vec3 F0, float rough) {
    vec3 H = normalize(V + L);
    float NDF = distributionGGX(N, H, rough);
    float G = geometrySchlickGGX(max(dot(N, V), 0.0), rough)
            * geometrySchlickGGX(max(dot(N, L), 0.0), rough);
    vec3 F = fresnelSchlick(max(dot(H, V), 0.0), F0);
    vec3 spec = (NDF * G * F) / (4.0 * max(dot(N, V), 0.0) * max(dot(N, L), 0.0) + 0.0001);
    vec3 kD = (vec3(1.0) - F) * (1.0 - pc.metallic);
    float NdotL = max(dot(N, L), 0.0);
    return (kD * pc.albedo / PI + spec) * radiance * NdotL;
}

vec3 acesToneMap(vec3 x) {
    const float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec3 N = normalize(inNormal);
    vec3 V = normalize(ubo.cameraPos - inWorldPos);
    float rough = clamp(pc.roughness, 0.05, 1.0);
    vec3 F0 = mix(vec3(0.04), pc.albedo, pc.metallic);

    vec3 Lo = calcBRDF(N, V, normalize(-ubo.sunDirection), ubo.sunColor * ubo.sunIntensity, F0, rough);

    for (int i = 0; i < ubo.pointLightCount && i < 4; ++i) {
        vec3 lv = ubo.pointLights[i].position - inWorldPos;
        float dist = length(lv);
        if (dist < ubo.pointLights[i].range && dist > 0.001) {
            float att = clamp(1.0 - dist / ubo.pointLights[i].range, 0.0, 1.0);
            vec3 rad = ubo.pointLights[i].color * (ubo.pointLights[i].intensity * att * att);
            Lo += calcBRDF(N, V, lv / dist, rad, F0, rough);
        }
    }

    float hemi = N.y * 0.5 + 0.5;
    vec3 ambient = mix(vec3(0.08, 0.10, 0.07), vec3(0.16, 0.22, 0.34), hemi) * pc.albedo;
    vec3 color = ambient + Lo;

    if (ubo.fogDensity > 0.0) {
        float dist = length(ubo.cameraPos - inWorldPos);
        float fog = 1.0 - exp(-dist * ubo.fogDensity);
        color = mix(color, ubo.fogColor, clamp(fog, 0.0, 1.0));
    }

    color = pow(acesToneMap(color), vec3(1.0 / 2.2));
    outColor = vec4(color, 1.0);
}
