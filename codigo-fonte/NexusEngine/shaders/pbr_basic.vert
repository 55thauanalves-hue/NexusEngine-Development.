#version 450

layout(location = 0) in vec3 inPosition;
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

layout(location = 0) out vec3 outWorldPos;
layout(location = 1) out vec3 outNormal;
layout(location = 2) out vec2 outUV;

void main() {
    vec4 worldPos = pc.model * vec4(inPosition, 1.0);
    outWorldPos = worldPos.xyz;
    outNormal = mat3(pc.model) * inNormal;
    outUV = inUV;
    gl_Position = ubo.proj * ubo.view * worldPos;
}
