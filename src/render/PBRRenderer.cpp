#include "render/PBRRenderer.hpp"
#include "core/MathUtils.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <iostream>
#include <cmath>
#include <algorithm>

namespace apex {

// ============================================================================
// GLSL 410 Core Shaders (PBR + CSM + Atmospheric Sky + SSAO + Bloom + ACES/FXAA)
// ============================================================================

static const char* kShadowVS = R"GLSL(
#version 410 core
layout(location = 0) in vec3 aPos;
uniform mat4 uLightSpace;
uniform mat4 uModel;
void main() {
    gl_Position = uLightSpace * uModel * vec4(aPos, 1.0);
}
)GLSL";

static const char* kShadowFS = R"GLSL(
#version 410 core
void main() {}
)GLSL";

static const char* kPbrVS = R"GLSL(
#version 410 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec4 aTangent;
layout(location = 4) in vec3 aColor;

uniform mat4 uModel;
uniform mat3 uNormalMatrix;
uniform mat4 uView;
uniform mat4 uProj;

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUV;
out vec4 vTangent;
out vec3 vColor;
out float vViewDepth;

void main() {
    vec4 world = uModel * vec4(aPos, 1.0);
    vWorldPos = world.xyz;
    vNormal = normalize(uNormalMatrix * aNormal);
    vTangent = vec4(normalize(uNormalMatrix * aTangent.xyz), aTangent.w);
    vUV = aUV;
    vColor = aColor;
    vec4 viewPos = uView * world;
    vViewDepth = -viewPos.z;
    gl_Position = uProj * viewPos;
}
)GLSL";

static const char* kPbrFS = R"GLSL(
#version 410 core
in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in vec4 vTangent;
in vec3 vColor;
in float vViewDepth;

out vec4 FragColor;

uniform sampler2D uAlbedoMap;
uniform sampler2D uNormalMap;
uniform sampler2D uOrmMap;
uniform sampler2DArray uShadowMaps;

uniform vec3 uCamPos;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform float uSunIntensity;
uniform vec3 uSkyZenith;
uniform vec3 uSkyHorizon;
uniform float uWetness;
uniform float uNightFactor;
uniform int uEnableShadows;

uniform vec3 uTint;
uniform vec3 uEmissiveColor;
uniform float uEmissiveStrength;

uniform mat4 uLightSpace[3];
uniform vec3 uCascadeSplits;

uniform int uPointLightCount;
uniform vec4 uPointLightPosRad[16];
uniform vec4 uPointLightColInt[16];

const float PI = 3.14159265359;

const vec2 poissonDisk[9] = vec2[](
    vec2( 0.000,  0.000),
    vec2(-0.695,  0.457),
    vec2( 0.721, -0.312),
    vec2(-0.342, -0.781),
    vec2( 0.451,  0.713),
    vec2(-0.854, -0.194),
    vec2( 0.145, -0.921),
    vec2( 0.892,  0.228),
    vec2(-0.181,  0.884)
);

float interleavedGradientNoise(vec2 screenPos) {
    vec3 magic = vec3(0.06711056, 0.00583715, 52.9829189);
    return fract(magic.z * fract(dot(screenPos, magic.xy)));
}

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

float geometrySmith(vec3 N, vec3 V, vec3 L, float roughness) {
    return geometrySchlickGGX(max(dot(N, V), 0.0), roughness) *
           geometrySchlickGGX(max(dot(N, L), 0.0), roughness);
}

vec3 fresnelSchlick(float cosTheta, vec3 F0) {
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 fresnelSchlickRoughness(float cosTheta, vec3 F0, float roughness) {
    return F0 + (max(vec3(1.0 - roughness), F0) - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

float computeShadow(vec3 worldPos, vec3 N, vec3 L) {
    if (uEnableShadows == 0 || uSunIntensity < 0.05) return 1.0;

    int layer = 2;
    if (vViewDepth < uCascadeSplits.x) layer = 0;
    else if (vViewDepth < uCascadeSplits.y) layer = 1;

    float normalBias = (layer == 0) ? 0.035 : ((layer == 1) ? 0.11 : 0.26);
    vec4 lsPos = uLightSpace[layer] * vec4(worldPos + N * normalBias, 1.0);
    vec3 projCoords = lsPos.xyz / lsPos.w;
    projCoords = projCoords * 0.5 + 0.5;
    if (projCoords.z > 1.0 || projCoords.x < 0.0 || projCoords.x > 1.0 || projCoords.y < 0.0 || projCoords.y > 1.0) {
        return 1.0;
    }

    float bias = max(0.0016 * (1.0 - max(dot(N, L), 0.0)), 0.00035);
    float texelSize = 1.0 / 2048.0;
    float spread = (layer == 0) ? 1.55 : ((layer == 1) ? 1.85 : 2.3);

    // Per-pixel rotated Poisson disk eliminates PCF banding!
    float angle = interleavedGradientNoise(gl_FragCoord.xy) * 6.2831853;
    float sa = sin(angle);
    float ca = cos(angle);
    mat2 rot = mat2(ca, -sa, sa, ca);

    float shadow = 0.0;
    for (int i = 0; i < 9; ++i) {
        vec2 offset = (rot * poissonDisk[i]) * texelSize * spread;
        float pcfDepth = texture(uShadowMaps, vec3(projCoords.xy + offset, float(layer))).r;
        shadow += (projCoords.z - bias > pcfDepth) ? 0.0 : 1.0;
    }
    return shadow / 9.0;
}

vec3 evalSkyIBL(vec3 dir, float roughness) {
    float up = clamp(dir.y * 0.5 + 0.5, 0.0, 1.0);
    vec3 groundCol = uSkyHorizon * 0.22 + vec3(0.04, 0.04, 0.05);
    vec3 skyCol = mix(uSkyHorizon, uSkyZenith, pow(clamp(dir.y, 0.0, 1.0), 0.55));
    vec3 env = mix(groundCol, skyCol, smoothstep(0.42, 0.58, up));
    // Specular sun highlight in analytical environment reflection
    float sunSpec = pow(max(dot(dir, uSunDir), 0.0), mix(128.0, 6.0, roughness));
    env += uSunColor * sunSpec * uSunIntensity * (1.0 - roughness * 0.85) * 0.45;
    return env;
}

void main() {
    vec3 albedoSample = pow(texture(uAlbedoMap, vUV).rgb, vec3(2.2));
    vec3 albedo = albedoSample * vColor * uTint;

    vec4 orm = texture(uOrmMap, vUV);
    float ao = orm.r;
    float roughness = clamp(orm.g, 0.05, 0.98);
    float metallic = orm.b;
    float texEmissive = orm.a;

    // Wetness effect on upward-facing surfaces (wet asphalt/plaza sheen)
    vec3 geomN = normalize(vNormal);
    float wetMask = uWetness * smoothstep(0.65, 0.95, geomN.y);
    roughness = mix(roughness, 0.07, wetMask * 0.78);
    albedo *= mix(1.0, 0.72, wetMask * 0.5);

    // NaN-safe Tangent-space normal mapping
    vec3 orthoT = vTangent.xyz - geomN * dot(geomN, vTangent.xyz);
    vec3 N = geomN;
    if (dot(orthoT, orthoT) > 1e-6) {
        vec3 T = normalize(orthoT);
        vec3 B = cross(geomN, T) * vTangent.w;
        mat3 TBN = mat3(T, B, geomN);
        vec3 mapN = texture(uNormalMap, vUV).xyz * 2.0 - 1.0;
        N = normalize(TBN * mapN);
    }

    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 F0 = mix(vec3(0.04), albedo, metallic);

    vec3 Lo = vec3(0.0);

    // Directional Sun / Moon Light
    {
        vec3 L = normalize(uSunDir);
        vec3 H = normalize(V + L);
        float NdotL = max(dot(N, L), 0.0);
        if (NdotL > 0.0) {
            float shadow = computeShadow(vWorldPos, geomN, L);
            float NDF = distributionGGX(N, H, roughness);
            float G = geometrySmith(N, V, L, roughness);
            vec3 F = fresnelSchlick(max(dot(H, V), 0.0), F0);

            vec3 spec = (NDF * G * F) / max(4.0 * max(dot(N, V), 0.0) * NdotL, 0.001);
            vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);
            Lo += (kD * albedo / PI + spec) * uSunColor * uSunIntensity * NdotL * shadow;
        }
    }

    // Dynamic Point / Flood Lights (streetlamps, neon signs, stadium towers)
    for (int i = 0; i < uPointLightCount; ++i) {
        vec3 lPos = uPointLightPosRad[i].xyz;
        float lRad = uPointLightPosRad[i].w;
        vec3 toL = lPos - vWorldPos;
        float dist2 = dot(toL, toL);
        if (dist2 < lRad * lRad) {
            float dist = sqrt(max(dist2, 1e-6));
            vec3 L = toL / dist;
            vec3 H = normalize(V + L);
            float att = clamp(1.0 - (dist / lRad), 0.0, 1.0);
            att = att * att / (1.0 + 0.08 * dist2);
            float NdotL = max(dot(N, L), 0.0);
            if (NdotL > 0.0) {
                float NDF = distributionGGX(N, H, roughness);
                float G = geometrySmith(N, V, L, roughness);
                vec3 F = fresnelSchlick(max(dot(H, V), 0.0), F0);
                vec3 spec = (NDF * G * F) / max(4.0 * max(dot(N, V), 0.0) * NdotL, 0.001);
                vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);
                vec3 radiance = uPointLightColInt[i].rgb * uPointLightColInt[i].w * att;
                Lo += (kD * albedo / PI + spec) * radiance * NdotL;
            }
        }
    }

    // Analytical Hemisphere + Specular Environment IBL
    vec3 F_ibl = fresnelSchlickRoughness(max(dot(N, V), 0.0), F0, roughness);
    vec3 kD_ibl = (1.0 - F_ibl) * (1.0 - metallic);
    vec3 diffuseEnv = mix(uSkyHorizon * 0.25, mix(uSkyHorizon, uSkyZenith, 0.5), N.y * 0.5 + 0.5);
    vec3 R = reflect(-V, N);
    vec3 specEnv = evalSkyIBL(R, roughness);
    vec3 ambient = (kD_ibl * albedo * diffuseEnv * 0.85 + F_ibl * specEnv * (1.0 - roughness * 0.65)) * ao;

    // Emissive contribution (triggers HDR bloom!)
    vec3 emissive = uEmissiveColor * uEmissiveStrength + albedo * texEmissive * mix(1.4, 3.8, uNightFactor);

    vec3 color = ambient + Lo + emissive;

    // Atmospheric distance aerial perspective fog
    float dist = length(uCamPos - vWorldPos);
    float fogFactor = 1.0 - exp(-pow(dist * 0.0018, 1.65));
    vec3 fogColor = mix(uSkyHorizon, uSkyZenith, 0.22);
    color = mix(color, fogColor, clamp(fogFactor, 0.0, 0.85));

    FragColor = vec4(color, 1.0);
}
)GLSL";

static const char* kFullScreenVS = R"GLSL(
#version 410 core
out vec2 vUV;
void main() {
    vec2 pos = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
    vUV = pos * 0.5 + 0.5;
    gl_Position = vec4(pos, 1.0, 1.0);
}
)GLSL";

static const char* kSkyFS = R"GLSL(
#version 410 core
in vec2 vUV;
out vec4 FragColor;

uniform mat4 uInvViewProj;
uniform vec3 uCamPos;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform vec3 uSkyZenith;
uniform vec3 uSkyHorizon;
uniform float uTime;
uniform float uNightFactor;

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash(i);
    float b = hash(i + vec2(1.0, 0.0));
    float c = hash(i + vec2(0.0, 1.0));
    float d = hash(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm(vec2 p) {
    float v = 0.0;
    float a = 0.5;
    for (int i = 0; i < 4; ++i) {
        v += a * noise(p);
        p = p * 2.04 + vec2(13.1, 7.7);
        a *= 0.5;
    }
    return v;
}

void main() {
    vec4 ndc = vec4(vUV * 2.0 - 1.0, 1.0, 1.0);
    vec4 world = uInvViewProj * ndc;
    vec3 dir = normalize(world.xyz / world.w - uCamPos);

    float elev = clamp(dir.y, 0.0, 1.0);
    vec3 col = mix(uSkyHorizon, uSkyZenith, pow(elev, 0.52));

    // Horizon atmospheric glow
    float horizonGlow = pow(1.0 - abs(dir.y), 6.0);
    col += uSunColor * horizonGlow * (0.30 * (1.0 - uNightFactor));

    // Mie sun scattering halo & crisp sun disk
    float sunDot = max(dot(dir, normalize(uSunDir)), 0.0);
    col += uSunColor * pow(sunDot, 10.0) * 0.55 * (1.0 - uNightFactor * 0.7);
    col += uSunColor * pow(sunDot, 600.0) * 9.0 * (1.0 - uNightFactor * 0.65);

    // Animated procedural volumetric-style clouds
    if (dir.y > 0.02) {
        vec2 cloudUV = dir.xz / (dir.y + 0.14) * 1.15 + vec2(uTime * 0.008, uTime * 0.003);
        float c = fbm(cloudUV * 2.2);
        float cloudMask = smoothstep(0.46, 0.78, c) * smoothstep(0.02, 0.22, dir.y);
        vec3 cloudLit = mix(uSkyHorizon * 1.15, vec3(1.0, 0.96, 0.90) * 1.35, pow(sunDot, 2.0));
        vec3 cloudDark = mix(uSkyZenith * 0.55, uSkyHorizon * 0.65, 0.5);
        vec3 cloudCol = mix(cloudDark, cloudLit, clamp(c * 1.2, 0.0, 1.0)) * mix(1.0, 0.18, uNightFactor);
        col = mix(col, cloudCol, cloudMask * 0.72);
    }

    // Starfield at night
    if (uNightFactor > 0.05 && dir.y > 0.0) {
        vec2 starGrid = floor(dir.xz / (dir.y + 0.25) * 180.0);
        float s = hash(starGrid);
        if (s > 0.996) {
            float twinkle = 0.65 + 0.35 * sin(uTime * 3.0 + s * 200.0);
            col += vec3(1.4, 1.5, 1.8) * uNightFactor * twinkle * smoothstep(0.0, 0.25, dir.y);
        }
    }

    // Shimmering distant ocean below horizon!
    if (dir.y < 0.0) {
        vec3 oceanBase = mix(uSkyHorizon * 0.32, vec3(0.02, 0.06, 0.12), clamp(-dir.y * 4.0, 0.0, 1.0));
        float wave = noise(dir.xz / (abs(dir.y) + 0.08) * 2.5 + vec2(uTime * 0.35, uTime * 0.18));
        float sunGlint = pow(max(dot(normalize(vec3(dir.x, abs(dir.y) + wave * 0.06, dir.z)), normalize(uSunDir)), 0.0), 48.0);
        oceanBase += uSunColor * sunGlint * 1.25 * (1.0 - uNightFactor * 0.7);
        col = mix(col, oceanBase, smoothstep(0.0, -0.04, dir.y));
    }

    FragColor = vec4(col, 1.0);
}
)GLSL";

static const char* kSsaoFS = R"GLSL(
#version 410 core
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uDepthTex;
uniform vec2 uTexelSize;
uniform vec2 uNearFar;

float linearizeDepth(float d) {
    float z = d * 2.0 - 1.0;
    float near = uNearFar.x;
    float far = uNearFar.y;
    return (2.0 * near * far) / (far + near - z * (far - near));
}

float ign(vec2 p) {
    return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715))));
}

void main() {
    float centerD = texture(uDepthTex, vUV).r;
    if (centerD >= 0.9999) {
        FragColor = vec4(1.0);
        return;
    }
    float z = linearizeDepth(centerD);
    float radius = clamp(10.0 / max(z, 1.0), 1.5, 8.5);

    const vec2 dirs[8] = vec2[](
        vec2(1.0, 0.0), vec2(-1.0, 0.0), vec2(0.0, 1.0), vec2(0.0, -1.0),
        vec2(0.707, 0.707), vec2(-0.707, 0.707), vec2(0.707, -0.707), vec2(-0.707, -0.707)
    );

    float angle = ign(gl_FragCoord.xy) * 6.2831853;
    float sa = sin(angle);
    float ca = cos(angle);
    mat2 rot = mat2(ca, -sa, sa, ca);

    float occ = 0.0;
    for (int i = 0; i < 8; ++i) {
        float ringScale = (i < 4) ? 0.6 : 1.0;
        vec2 uv = vUV + (rot * dirs[i]) * uTexelSize * (radius * ringScale);
        float sampleZ = linearizeDepth(texture(uDepthTex, uv).r);
        float diff = z - sampleZ;
        if (diff > 0.04 && diff < 2.2) {
            occ += smoothstep(2.2, 0.04, diff);
        }
    }
    float ao = 1.0 - clamp((occ / 8.0) * 0.62, 0.0, 0.62);
    FragColor = vec4(ao, ao, ao, 1.0);
}
)GLSL";

static const char* kBloomDownFS = R"GLSL(
#version 410 core
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uSrcTex;
uniform vec2 uTexelSize;
uniform int uFirstPass;

void main() {
    vec3 c = texture(uSrcTex, vUV).rgb * 0.25;
    c += texture(uSrcTex, vUV + vec2(-uTexelSize.x, -uTexelSize.y)).rgb * 0.1875;
    c += texture(uSrcTex, vUV + vec2( uTexelSize.x, -uTexelSize.y)).rgb * 0.1875;
    c += texture(uSrcTex, vUV + vec2(-uTexelSize.x,  uTexelSize.y)).rgb * 0.1875;
    c += texture(uSrcTex, vUV + vec2( uTexelSize.x,  uTexelSize.y)).rgb * 0.1875;
    if (uFirstPass == 1) {
        // Clamp extreme fireflies before threshold so bloom stays clean
        c = min(c, vec3(24.0));
        float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
        float soft = smoothstep(0.95, 2.2, lum);
        c *= soft;
    }
    FragColor = vec4(c, 1.0);
}
)GLSL";

static const char* kBloomUpFS = R"GLSL(
#version 410 core
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uSrcTex;
uniform vec2 uTexelSize;

void main() {
    vec2 t = uTexelSize * 1.5;
    vec3 c = texture(uSrcTex, vUV + vec2(-t.x, -t.y)).rgb * 0.0625;
    c += texture(uSrcTex, vUV + vec2( 0.0, -t.y)).rgb * 0.125;
    c += texture(uSrcTex, vUV + vec2( t.x, -t.y)).rgb * 0.0625;
    c += texture(uSrcTex, vUV + vec2(-t.x,  0.0)).rgb * 0.125;
    c += texture(uSrcTex, vUV).rgb * 0.25;
    c += texture(uSrcTex, vUV + vec2( t.x,  0.0)).rgb * 0.125;
    c += texture(uSrcTex, vUV + vec2(-t.x,  t.y)).rgb * 0.0625;
    c += texture(uSrcTex, vUV + vec2( 0.0,  t.y)).rgb * 0.125;
    c += texture(uSrcTex, vUV + vec2( t.x,  t.y)).rgb * 0.0625;
    FragColor = vec4(c, 1.0);
}
)GLSL";

static const char* kPostFS = R"GLSL(
#version 410 core
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uSceneTex;
uniform sampler2D uBloomTex;
uniform sampler2D uSsaoTex;
uniform vec2 uTexelSize;
uniform float uExposure;
uniform float uBloomIntensity;
uniform int uEnableBloom;
uniform int uEnableSSAO;
uniform int uEnableFXAA;
uniform float uSpeedFactor;

vec3 acesToneMap(vec3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

float luma(vec3 c) {
    return dot(c, vec3(0.299, 0.587, 0.114));
}

void main() {
    vec2 centered = vUV - 0.5;
    float dist2 = dot(centered, centered);

    // Sample low-frequency SSAO (with 4-tap bilateral-friendly smoothing) and Bloom ONCE per pixel!
    float ao = 1.0;
    if (uEnableSSAO == 1) {
        vec2 sOff = uTexelSize * 1.5;
        ao = (texture(uSsaoTex, vUV + vec2(-sOff.x, -sOff.y)).r +
              texture(uSsaoTex, vUV + vec2( sOff.x, -sOff.y)).r +
              texture(uSsaoTex, vUV + vec2(-sOff.x,  sOff.y)).r +
              texture(uSsaoTex, vUV + vec2( sOff.x,  sOff.y)).r) * 0.25;
    }
    vec3 bloom = (uEnableBloom == 1) ? (texture(uBloomTex, vUV).rgb * uBloomIntensity) : vec3(0.0);

    // Subtle speed chromatic aberration when bombing hills or flying off mega-ramps
    float ca = uSpeedFactor * 0.0042 * dist2;
    vec3 scene;
    if (ca > 0.0001) {
        scene.r = texture(uSceneTex, vUV + centered * ca).r;
        scene.g = texture(uSceneTex, vUV).g;
        scene.b = texture(uSceneTex, vUV - centered * ca).b;
    } else {
        scene = texture(uSceneTex, vUV).rgb;
    }

    vec3 mapped = acesToneMap((scene * ao + bloom) * uExposure);

    // Directional LDR FXAA (sharp edges without HDR bloom halos!)
    if (uEnableFXAA == 1) {
        vec3 rgbNW = acesToneMap((texture(uSceneTex, vUV + vec2(-uTexelSize.x, -uTexelSize.y)).rgb * ao + bloom) * uExposure);
        vec3 rgbNE = acesToneMap((texture(uSceneTex, vUV + vec2( uTexelSize.x, -uTexelSize.y)).rgb * ao + bloom) * uExposure);
        vec3 rgbSW = acesToneMap((texture(uSceneTex, vUV + vec2(-uTexelSize.x,  uTexelSize.y)).rgb * ao + bloom) * uExposure);
        vec3 rgbSE = acesToneMap((texture(uSceneTex, vUV + vec2( uTexelSize.x,  uTexelSize.y)).rgb * ao + bloom) * uExposure);

        float lM  = luma(mapped);
        float lNW = luma(rgbNW);
        float lNE = luma(rgbNE);
        float lSW = luma(rgbSW);
        float lSE = luma(rgbSE);

        float lMin = min(lM, min(min(lNW, lNE), min(lSW, lSE)));
        float lMax = max(lM, max(max(lNW, lNE), max(lSW, lSE)));

        if ((lMax - lMin) > max(0.04, lMax * 0.125)) {
            vec2 dir;
            dir.x = -((lNW + lNE) - (lSW + lSE));
            dir.y =  ((lNW + lSW) - (lNE + lSE));
            float dirReduce = max((lNW + lNE + lSW + lSE) * 0.03125, 1.0 / 128.0);
            float rcpDirMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + dirReduce);
            dir = clamp(dir * rcpDirMin, vec2(-8.0), vec2(8.0)) * uTexelSize;

            vec3 rgbA = 0.5 * (
                acesToneMap((texture(uSceneTex, vUV + dir * (1.0 / 3.0 - 0.5)).rgb * ao + bloom) * uExposure) +
                acesToneMap((texture(uSceneTex, vUV + dir * (2.0 / 3.0 - 0.5)).rgb * ao + bloom) * uExposure)
            );
            vec3 rgbB = rgbA * 0.5 + 0.25 * (
                acesToneMap((texture(uSceneTex, vUV + dir * -0.5).rgb * ao + bloom) * uExposure) +
                acesToneMap((texture(uSceneTex, vUV + dir *  0.5).rgb * ao + bloom) * uExposure)
            );
            float lB = luma(rgbB);
            mapped = (lB < lMin || lB > lMax) ? rgbA : rgbB;
        }
    }

    // Subtle cinematic vignette (stronger at high speed)
    float vig = 1.0 - dist2 * (0.42 + uSpeedFactor * 0.45);
    mapped *= clamp(vig, 0.38, 1.0);

    // Gamma encode sRGB
    mapped = pow(max(mapped, vec3(0.0)), vec3(1.0 / 2.2));
    FragColor = vec4(mapped, 1.0);
}
)GLSL";

// ============================================================================
// Implementation
// ============================================================================

PBRRenderer::~PBRRenderer() {
    destroy();
}

bool PBRRenderer::init(int width, int height) {
    m_width = std::max(width, 64);
    m_height = std::max(height, 64);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);

    gl::GenVertexArrays(1, &m_emptyVao);

    if (!initShaders()) return false;
    if (!initFramebuffers(m_width, m_height)) return false;
    initProceduralMaterials();

    return true;
}

bool PBRRenderer::initShaders() {
    bool ok = true;
    ok &= m_shadowShader.compile(kShadowVS, kShadowFS, "ShadowCSM");
    ok &= m_pbrShader.compile(kPbrVS, kPbrFS, "PBRForward");
    ok &= m_skyShader.compile(kFullScreenVS, kSkyFS, "AtmosphericSky");
    ok &= m_ssaoShader.compile(kFullScreenVS, kSsaoFS, "SSAO");
    ok &= m_bloomDownShader.compile(kFullScreenVS, kBloomDownFS, "BloomDown");
    ok &= m_bloomUpShader.compile(kFullScreenVS, kBloomUpFS, "BloomUp");
    ok &= m_postShader.compile(kFullScreenVS, kPostFS, "PostProcessACES");
    return ok;
}

bool PBRRenderer::initFramebuffers(int w, int h) {
    destroyFramebuffers();

    // 1. Cascaded Shadow Map FBO + 2D Texture Array
    gl::GenFramebuffers(1, &m_shadowFbo);
    glGenTextures(1, &m_shadowTexArray);
    glBindTexture(GL_TEXTURE_2D_ARRAY, m_shadowTexArray);
    gl::TexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_DEPTH_COMPONENT32F, kShadowResolution, kShadowResolution, kShadowCascades, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float borderCol[] = {1.0f, 1.0f, 1.0f, 1.0f};
    glTexParameterfv(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_BORDER_COLOR, borderCol);

    gl::BindFramebuffer(GL_FRAMEBUFFER, m_shadowFbo);
    gl::FramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, m_shadowTexArray, 0, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    if (gl::CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "[PBRRenderer] Shadow FBO incomplete!\n";
        return false;
    }

    // 2. HDR Scene FBO (RGBA16F + Depth24)
    gl::GenFramebuffers(1, &m_hdrFbo);
    gl::BindFramebuffer(GL_FRAMEBUFFER, m_hdrFbo);

    glGenTextures(1, &m_hdrColorTex);
    glBindTexture(GL_TEXTURE_2D, m_hdrColorTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_hdrColorTex, 0);

    glGenTextures(1, &m_hdrDepthTex);
    glBindTexture(GL_TEXTURE_2D, m_hdrDepthTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, w, h, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_hdrDepthTex, 0);

    if (gl::CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "[PBRRenderer] HDR FBO incomplete!\n";
        return false;
    }

    // 3. Half-res SSAO FBO
    int sw = std::max(w / 2, 16);
    int sh = std::max(h / 2, 16);
    gl::GenFramebuffers(1, &m_ssaoFbo);
    gl::BindFramebuffer(GL_FRAMEBUFFER, m_ssaoFbo);
    glGenTextures(1, &m_ssaoTex);
    glBindTexture(GL_TEXTURE_2D, m_ssaoTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, sw, sh, 0, GL_RED, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_ssaoTex, 0);
    if (gl::CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "[PBRRenderer] SSAO FBO incomplete!\n";
        return false;
    }

    // 4. Bloom mip chain
    int bw = w / 2;
    int bh = h / 2;
    for (int i = 0; i < kBloomMips; ++i) {
        bw = std::max(bw, 8);
        bh = std::max(bh, 8);
        m_bloomSizes[i] = {bw, bh};
        gl::GenFramebuffers(1, &m_bloomFbos[i]);
        gl::BindFramebuffer(GL_FRAMEBUFFER, m_bloomFbos[i]);
        glGenTextures(1, &m_bloomTexs[i]);
        glBindTexture(GL_TEXTURE_2D, m_bloomTexs[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, bw, bh, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        gl::FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_bloomTexs[i], 0);
        if (gl::CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            std::cerr << "[PBRRenderer] Bloom FBO " << i << " incomplete!\n";
            return false;
        }
        bw /= 2;
        bh /= 2;
    }

    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    return true;
}

void PBRRenderer::destroyFramebuffers() {
    if (m_shadowFbo) { gl::DeleteFramebuffers(1, &m_shadowFbo); m_shadowFbo = 0; }
    if (m_shadowTexArray) { glDeleteTextures(1, &m_shadowTexArray); m_shadowTexArray = 0; }
    if (m_hdrFbo) { gl::DeleteFramebuffers(1, &m_hdrFbo); m_hdrFbo = 0; }
    if (m_hdrColorTex) { glDeleteTextures(1, &m_hdrColorTex); m_hdrColorTex = 0; }
    if (m_hdrDepthTex) { glDeleteTextures(1, &m_hdrDepthTex); m_hdrDepthTex = 0; }
    if (m_ssaoFbo) { gl::DeleteFramebuffers(1, &m_ssaoFbo); m_ssaoFbo = 0; }
    if (m_ssaoTex) { glDeleteTextures(1, &m_ssaoTex); m_ssaoTex = 0; }
    for (int i = 0; i < kBloomMips; ++i) {
        if (m_bloomFbos[i]) { gl::DeleteFramebuffers(1, &m_bloomFbos[i]); m_bloomFbos[i] = 0; }
        if (m_bloomTexs[i]) { glDeleteTextures(1, &m_bloomTexs[i]); m_bloomTexs[i] = 0; }
    }
}

void PBRRenderer::resize(int width, int height) {
    if (width <= 0 || height <= 0) return;
    if (width == m_width && height == m_height) return;
    m_width = width;
    m_height = height;
    initFramebuffers(m_width, m_height);
}

static GLuint uploadTex2D(int w, int h, const std::vector<uint8_t>& rgba, float maxAniso) {
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    gl::GenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    if (maxAniso > 1.0f) {
        glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, maxAniso);
    }
    return tex;
}

void PBRRenderer::initProceduralMaterials() {
    float maxAniso = 1.0f;
    glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &maxAniso);
    if (glGetError() != GL_NO_ERROR || !std::isfinite(maxAniso)) {
        maxAniso = 1.0f;
    } else {
        maxAniso = std::min(maxAniso, 8.0f);
    }

    for (int i = 0; i < static_cast<int>(MaterialId::Count); ++i) {
        auto id = static_cast<MaterialId>(i);
        int res = (id == MaterialId::SolidColor) ? 8 : 256;
        auto set = ProceduralTextures::generateMaterial(id, res);
        m_materials[i].albedo = uploadTex2D(set.width, set.height, set.albedoRGBA, maxAniso);
        m_materials[i].normal = uploadTex2D(set.width, set.height, set.normalRGBA, maxAniso);
        m_materials[i].orm    = uploadTex2D(set.width, set.height, set.ormRGBA, maxAniso);
    }
}

void PBRRenderer::destroy() {
    clearMeshes();
    destroyFramebuffers();
    for (auto& m : m_materials) {
        if (m.albedo) glDeleteTextures(1, &m.albedo);
        if (m.normal) glDeleteTextures(1, &m.normal);
        if (m.orm) glDeleteTextures(1, &m.orm);
        m = {};
    }
    if (m_emptyVao) { gl::DeleteVertexArrays(1, &m_emptyVao); m_emptyVao = 0; }
    // Destroy all shaders BEFORE GLFW destroys the GL context!
    m_shadowShader.destroy();
    m_pbrShader.destroy();
    m_skyShader.destroy();
    m_ssaoShader.destroy();
    m_bloomDownShader.destroy();
    m_bloomUpShader.destroy();
    m_postShader.destroy();
}

int PBRRenderer::uploadMesh(const MeshData& mesh, MaterialId mat, const glm::vec3& tint) {
    GpuMesh gm;
    gm.material = mat;
    gm.tint = tint;
    gm.indexCount = static_cast<uint32_t>(mesh.indices.size());
    for (const auto& v : mesh.vertices) {
        gm.localBounds.expand(v.position);
    }

    gl::GenVertexArrays(1, &gm.vao);
    gl::GenBuffers(1, &gm.vbo);
    gl::GenBuffers(1, &gm.ebo);

    gl::BindVertexArray(gm.vao);
    gl::BindBuffer(GL_ARRAY_BUFFER, gm.vbo);
    gl::BufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(mesh.vertices.size() * sizeof(Vertex)), mesh.vertices.data(), GL_STATIC_DRAW);

    gl::BindBuffer(GL_ELEMENT_ARRAY_BUFFER, gm.ebo);
    gl::BufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(mesh.indices.size() * sizeof(uint32_t)), mesh.indices.data(), GL_STATIC_DRAW);

    gl::EnableVertexAttribArray(0);
    gl::VertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, position)));
    gl::EnableVertexAttribArray(1);
    gl::VertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, normal)));
    gl::EnableVertexAttribArray(2);
    gl::VertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, uv)));
    gl::EnableVertexAttribArray(3);
    gl::VertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, tangent)));
    gl::EnableVertexAttribArray(4);
    gl::VertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, color)));

    gl::BindVertexArray(0);
    int handle = static_cast<int>(m_meshes.size());
    m_meshes.push_back(gm);
    return handle;
}

void PBRRenderer::clearMeshes() {
    for (auto& m : m_meshes) {
        if (m.ebo) gl::DeleteBuffers(1, &m.ebo);
        if (m.vbo) gl::DeleteBuffers(1, &m.vbo);
        if (m.vao) gl::DeleteVertexArrays(1, &m.vao);
    }
    m_meshes.clear();
}

void PBRRenderer::computeSunAndSky(float timeOfDay) {
    float hour = std::fmod(timeOfDay, 24.0f);
    if (hour < 0.0f) hour += 24.0f;

    // Sun angle: rises at 6:00, zenith at 12:00, sets at 18:00
    float sunAngle = ((hour - 6.0f) / 12.0f) * PI;
    float elev = std::sin(sunAngle);
    float horiz = std::cos(sunAngle);

    m_sunDir = safeNormalize(glm::vec3(horiz * 0.82f, std::max(elev, 0.08f), -0.57f));
    m_nightFactor = smoothstepf(0.12f, -0.18f, elev);

    float golden = smoothstepf(-0.08f, 0.25f, elev) * (1.0f - smoothstepf(0.25f, 0.65f, elev));
    float day = smoothstepf(0.05f, 0.50f, elev);

    glm::vec3 nightZenith(0.015f, 0.025f, 0.065f);
    glm::vec3 nightHorizon(0.05f, 0.06f, 0.14f);
    glm::vec3 goldenZenith(0.14f, 0.22f, 0.48f);
    glm::vec3 goldenHorizon(0.98f, 0.42f, 0.18f);
    glm::vec3 dayZenith(0.11f, 0.34f, 0.82f);
    glm::vec3 dayHorizon(0.62f, 0.78f, 0.96f);

    m_skyZenith = glm::mix(nightZenith, dayZenith, day);
    m_skyZenith = glm::mix(m_skyZenith, goldenZenith, golden * 0.75f);

    m_skyHorizon = glm::mix(nightHorizon, dayHorizon, day);
    m_skyHorizon = glm::mix(m_skyHorizon, goldenHorizon, golden * 0.88f);

    glm::vec3 daySun(1.0f, 0.96f, 0.88f);
    glm::vec3 goldenSun(1.0f, 0.56f, 0.24f);
    glm::vec3 moonCol(0.45f, 0.58f, 0.85f);

    m_sunColor = glm::mix(daySun, goldenSun, golden);
    m_sunColor = glm::mix(m_sunColor, moonCol, m_nightFactor);
    m_sunIntensity = lerpf(4.2f, 0.55f, m_nightFactor) * lerpf(1.0f, 0.85f, golden);
}

void PBRRenderer::computeCascadeMatrices(const glm::mat4& view, const glm::mat4& /*proj*/) {
    glm::vec3 center = m_camPos;
    const float extents[kShadowCascades] = {20.0f, 65.0f, 185.0f};
    const float zRange[kShadowCascades]  = {80.0f, 160.0f, 280.0f};

    glm::vec3 camForward = -glm::vec3(view[0][2], view[1][2], view[2][2]);
    camForward.y = 0.0f;
    camForward = safeNormalize(camForward, glm::vec3(0, 0, -1));
    glm::vec3 lightUp = (std::abs(m_sunDir.y) > 0.95f) ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);

    for (int i = 0; i < kShadowCascades; ++i) {
        float ext = extents[i];
        glm::vec3 focus = center + camForward * (ext * 0.45f);
        glm::mat4 lightView = glm::lookAt(focus + m_sunDir * (zRange[i] * 0.5f), focus, lightUp);
        glm::mat4 lightProj = glm::ortho(-ext, ext, -ext, ext, 1.0f, zRange[i] * 1.6f);
        glm::mat4 shadowMat = lightProj * lightView;

        // Exact light-space texel snapping eliminates shadow shimmering completely!
        glm::vec4 shadowOrigin = shadowMat * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
        shadowOrigin *= (static_cast<float>(kShadowResolution) * 0.5f);
        glm::vec2 roundedOrigin = glm::round(glm::vec2(shadowOrigin.x, shadowOrigin.y));
        glm::vec2 roundOffset = (roundedOrigin - glm::vec2(shadowOrigin.x, shadowOrigin.y)) * (2.0f / static_cast<float>(kShadowResolution));
        lightProj[3][0] += roundOffset.x;
        lightProj[3][1] += roundOffset.y;

        m_lightSpaceMats[i] = lightProj * lightView;
    }
}

void PBRRenderer::extractFrustumPlanes(const glm::mat4& vp) {
    // Gribb-Hartmann frustum plane extraction (column-major GLM)
    glm::vec4 row0(vp[0][0], vp[1][0], vp[2][0], vp[3][0]);
    glm::vec4 row1(vp[0][1], vp[1][1], vp[2][1], vp[3][1]);
    glm::vec4 row2(vp[0][2], vp[1][2], vp[2][2], vp[3][2]);
    glm::vec4 row3(vp[0][3], vp[1][3], vp[2][3], vp[3][3]);

    m_frustumPlanes[0] = row3 + row0; // Left
    m_frustumPlanes[1] = row3 - row0; // Right
    m_frustumPlanes[2] = row3 + row1; // Bottom
    m_frustumPlanes[3] = row3 - row1; // Top
    m_frustumPlanes[4] = row3 + row2; // Near
    m_frustumPlanes[5] = row3 - row2; // Far

    for (auto& p : m_frustumPlanes) {
        float len = glm::length(glm::vec3(p));
        if (len > 1e-6f) p /= len;
    }
}

AABB PBRRenderer::transformAABB(const AABB& local, const glm::mat4& m) {
    glm::vec3 center = local.center();
    glm::vec3 halfExt = local.extent() * 0.5f;
    glm::vec3 worldCenter = glm::vec3(m * glm::vec4(center, 1.0f));
    glm::vec3 worldHalf(
        std::abs(m[0][0]) * halfExt.x + std::abs(m[1][0]) * halfExt.y + std::abs(m[2][0]) * halfExt.z,
        std::abs(m[0][1]) * halfExt.x + std::abs(m[1][1]) * halfExt.y + std::abs(m[2][1]) * halfExt.z,
        std::abs(m[0][2]) * halfExt.x + std::abs(m[1][2]) * halfExt.y + std::abs(m[2][2]) * halfExt.z
    );
    AABB out;
    out.min = worldCenter - worldHalf;
    out.max = worldCenter + worldHalf;
    return out;
}

bool PBRRenderer::isBoxInFrustum(const AABB& box) const {
    for (const auto& p : m_frustumPlanes) {
        glm::vec3 pv(
            (p.x >= 0.0f) ? box.max.x : box.min.x,
            (p.y >= 0.0f) ? box.max.y : box.min.y,
            (p.z >= 0.0f) ? box.max.z : box.min.z
        );
        if (glm::dot(glm::vec3(p), pv) + p.w < 0.0f) {
            return false;
        }
    }
    return true;
}

void PBRRenderer::beginFrame(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& camPos,
                             const GraphicsSettings& settings, float elapsedTime, float speedFactor) {
    m_view = view;
    m_proj = proj;
    m_camPos = camPos;
    m_settings = settings;
    m_time = elapsedTime;
    m_speedFactor = clampf(speedFactor, 0.0f, 1.0f);
    m_drawQueue.clear();
    computeSunAndSky(settings.timeOfDay);
    computeCascadeMatrices(view, proj);
    extractFrustumPlanes(proj * view);
}

void PBRRenderer::submit(const DrawCommand& cmd) {
    if (cmd.meshHandle >= 0 && cmd.meshHandle < static_cast<int>(m_meshes.size())) {
        m_drawQueue.push_back(cmd);
    }
}

void PBRRenderer::setPointLights(const std::vector<PointLight>& lights) {
    m_pointLights = lights;
}

void PBRRenderer::endFrame(ParticleSystem* particles) {
    // Sort draw queue by (material, meshHandle) to minimize GL texture & VAO state changes!
    std::sort(m_drawQueue.begin(), m_drawQueue.end(), [&](const DrawCommand& a, const DrawCommand& b) {
        MaterialId ma = (a.materialOverride != MaterialId::Count) ? a.materialOverride : m_meshes[a.meshHandle].material;
        MaterialId mb = (b.materialOverride != MaterialId::Count) ? b.materialOverride : m_meshes[b.meshHandle].material;
        if (ma != mb) return static_cast<int>(ma) < static_cast<int>(mb);
        return a.meshHandle < b.meshHandle;
    });

    // ------------------------------------------------------------------------
    // Pass 1: Cascaded Shadow Maps
    // ------------------------------------------------------------------------
    if (m_settings.enableShadows && m_sunIntensity > 0.05f) {
        gl::BindFramebuffer(GL_FRAMEBUFFER, m_shadowFbo);
        glViewport(0, 0, kShadowResolution, kShadowResolution);
        glEnable(GL_DEPTH_TEST);
        glCullFace(GL_FRONT);
        m_shadowShader.use();

        for (int c = 0; c < kShadowCascades; ++c) {
            gl::FramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, m_shadowTexArray, 0, c);
            glClear(GL_DEPTH_BUFFER_BIT);
            m_shadowShader.setMat4("uLightSpace", m_lightSpaceMats[c]);
            GLuint boundVao = 0;
            for (const auto& cmd : m_drawQueue) {
                if (!cmd.castShadow) continue;
                const auto& gm = m_meshes[cmd.meshHandle];
                m_shadowShader.setMat4("uModel", cmd.model);
                if (gm.vao != boundVao) {
                    gl::BindVertexArray(gm.vao);
                    boundVao = gm.vao;
                }
                glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(gm.indexCount), GL_UNSIGNED_INT, nullptr);
            }
        }
        glCullFace(GL_BACK);
    }

    // ------------------------------------------------------------------------
    // Pass 2: HDR Scene PBR Pass + Atmospheric Sky
    // ------------------------------------------------------------------------
    gl::BindFramebuffer(GL_FRAMEBUFFER, m_hdrFbo);
    glViewport(0, 0, m_width, m_height);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // Draw PBR geometry
    m_pbrShader.use();
    m_pbrShader.setMat4("uView", m_view);
    m_pbrShader.setMat4("uProj", m_proj);
    m_pbrShader.setVec3("uCamPos", m_camPos);
    m_pbrShader.setVec3("uSunDir", m_sunDir);
    m_pbrShader.setVec3("uSunColor", m_sunColor);
    m_pbrShader.setFloat("uSunIntensity", m_sunIntensity);
    m_pbrShader.setVec3("uSkyZenith", m_skyZenith);
    m_pbrShader.setVec3("uSkyHorizon", m_skyHorizon);
    m_pbrShader.setFloat("uWetness", m_settings.wetness);
    m_pbrShader.setFloat("uNightFactor", m_nightFactor);
    m_pbrShader.setInt("uEnableShadows", m_settings.enableShadows ? 1 : 0);
    m_pbrShader.setVec3("uCascadeSplits", {m_cascadeSplits[0], m_cascadeSplits[1], m_cascadeSplits[2]});
    m_pbrShader.setMat4Array("uLightSpace[0]", kShadowCascades, m_lightSpaceMats.data());

    // Select up to 16 nearest point lights to camera (zero allocations via reused buffer + partial_sort!)
    m_lightOrder.clear();
    m_lightOrder.reserve(m_pointLights.size());
    for (size_t i = 0; i < m_pointLights.size(); ++i) {
        glm::vec3 diff = m_pointLights[i].position - m_camPos;
        m_lightOrder.push_back({glm::dot(diff, diff), static_cast<int>(i)});
    }
    int activeLights = std::min(static_cast<int>(m_lightOrder.size()), kMaxPointLights);
    if (activeLights > 0 && m_lightOrder.size() > static_cast<size_t>(activeLights)) {
        std::partial_sort(m_lightOrder.begin(), m_lightOrder.begin() + activeLights, m_lightOrder.end());
    }
    m_pbrShader.setInt("uPointLightCount", activeLights);
    float nightBoost = lerpf(0.25f, 1.35f, m_nightFactor);
    for (int i = 0; i < activeLights; ++i) {
        const auto& pl = m_pointLights[m_lightOrder[i].second];
        m_lightPosRadBuf[i] = glm::vec4(pl.position, pl.radius);
        m_lightColIntBuf[i] = glm::vec4(pl.color, pl.intensity * nightBoost);
    }
    if (activeLights > 0) {
        m_pbrShader.setVec4Array("uPointLightPosRad[0]", activeLights, m_lightPosRadBuf.data());
        m_pbrShader.setVec4Array("uPointLightColInt[0]", activeLights, m_lightColIntBuf.data());
    }

    gl::ActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D_ARRAY, m_shadowTexArray);
    m_pbrShader.setInt("uAlbedoMap", 0);
    m_pbrShader.setInt("uNormalMap", 1);
    m_pbrShader.setInt("uOrmMap", 2);
    m_pbrShader.setInt("uShadowMaps", 3);

    MaterialId boundMat = MaterialId::Count;
    GLuint boundVao = 0;
    int visibleDraws = 0;
    int culledDraws = 0;
    const glm::mat3 identityMat3(1.0f);

    for (const auto& cmd : m_drawQueue) {
        const auto& gm = m_meshes[cmd.meshHandle];
        AABB worldBox = (cmd.model == glm::mat4(1.0f)) ? gm.localBounds : transformAABB(gm.localBounds, cmd.model);
        if (!isBoxInFrustum(worldBox)) {
            culledDraws++;
            continue;
        }
        visibleDraws++;

        MaterialId mat = (cmd.materialOverride != MaterialId::Count) ? cmd.materialOverride : gm.material;
        if (mat != boundMat) {
            boundMat = mat;
            const auto& mt = m_materials[static_cast<size_t>(mat)];
            gl::ActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, mt.albedo);
            gl::ActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, mt.normal);
            gl::ActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, mt.orm);
        }
        m_pbrShader.setMat4("uModel", cmd.model);
        glm::mat3 normalMat = (cmd.model == glm::mat4(1.0f)) ? identityMat3 : glm::mat3(glm::inverseTranspose(cmd.model));
        m_pbrShader.setMat3("uNormalMatrix", normalMat);
        m_pbrShader.setVec3("uTint", gm.tint * cmd.tint);
        m_pbrShader.setVec3("uEmissiveColor", cmd.emissiveColor);
        m_pbrShader.setFloat("uEmissiveStrength", cmd.emissiveStrength);

        if (gm.vao != boundVao) {
            gl::BindVertexArray(gm.vao);
            boundVao = gm.vao;
        }
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(gm.indexCount), GL_UNSIGNED_INT, nullptr);
    }
    m_lastVisibleDraws = visibleDraws;
    m_lastCulledDraws = culledDraws;

    // Draw Atmospheric Sky Dome + Shimmering Ocean Horizon at exact far plane (depth test LEQUAL)
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_CULL_FACE);
    m_skyShader.use();
    m_skyShader.setMat4("uInvViewProj", glm::inverse(m_proj * m_view));
    m_skyShader.setVec3("uCamPos", m_camPos);
    m_skyShader.setVec3("uSunDir", m_sunDir);
    m_skyShader.setVec3("uSunColor", m_sunColor);
    m_skyShader.setVec3("uSkyZenith", m_skyZenith);
    m_skyShader.setVec3("uSkyHorizon", m_skyHorizon);
    m_skyShader.setFloat("uTime", m_time);
    m_skyShader.setFloat("uNightFactor", m_nightFactor);
    gl::BindVertexArray(m_emptyVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDepthFunc(GL_LESS);

    // Draw HDR Particles into HDR scene buffer so sparks bloom!
    if (particles) {
        particles->render(m_view, m_proj);
    }

    glDisable(GL_DEPTH_TEST);

    // ------------------------------------------------------------------------
    // Pass 3: Half-Res Jittered SSAO
    // ------------------------------------------------------------------------
    if (m_settings.enableSSAO) {
        int sw = std::max(m_width / 2, 16);
        int sh = std::max(m_height / 2, 16);
        gl::BindFramebuffer(GL_FRAMEBUFFER, m_ssaoFbo);
        glViewport(0, 0, sw, sh);
        m_ssaoShader.use();
        gl::ActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, m_hdrDepthTex);
        m_ssaoShader.setInt("uDepthTex", 0);
        m_ssaoShader.setVec2("uTexelSize", {1.0f / static_cast<float>(sw), 1.0f / static_cast<float>(sh)});
        m_ssaoShader.setVec2("uNearFar", {0.15f, 850.0f});
        gl::BindVertexArray(m_emptyVao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }

    // ------------------------------------------------------------------------
    // Pass 4: 5-Mip HDR Bloom Downsample & Additive Upsample
    // ------------------------------------------------------------------------
    if (m_settings.enableBloom) {
        m_bloomDownShader.use();
        GLuint srcTex = m_hdrColorTex;
        glm::ivec2 srcSize = {m_width, m_height};
        for (int i = 0; i < kBloomMips; ++i) {
            gl::BindFramebuffer(GL_FRAMEBUFFER, m_bloomFbos[i]);
            glViewport(0, 0, m_bloomSizes[i].x, m_bloomSizes[i].y);
            gl::ActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, srcTex);
            m_bloomDownShader.setInt("uSrcTex", 0);
            m_bloomDownShader.setVec2("uTexelSize", {1.0f / static_cast<float>(srcSize.x), 1.0f / static_cast<float>(srcSize.y)});
            m_bloomDownShader.setInt("uFirstPass", i == 0 ? 1 : 0);
            gl::BindVertexArray(m_emptyVao);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            srcTex = m_bloomTexs[i];
            srcSize = m_bloomSizes[i];
        }

        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        m_bloomUpShader.use();
        for (int i = kBloomMips - 1; i > 0; --i) {
            gl::BindFramebuffer(GL_FRAMEBUFFER, m_bloomFbos[i - 1]);
            glViewport(0, 0, m_bloomSizes[i - 1].x, m_bloomSizes[i - 1].y);
            gl::ActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, m_bloomTexs[i]);
            m_bloomUpShader.setInt("uSrcTex", 0);
            m_bloomUpShader.setVec2("uTexelSize", {1.0f / static_cast<float>(m_bloomSizes[i].x), 1.0f / static_cast<float>(m_bloomSizes[i].y)});
            gl::BindVertexArray(m_emptyVao);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
        glDisable(GL_BLEND);
    }

    // ------------------------------------------------------------------------
    // Pass 5: ACES Tone Mapping + Chromatic Aberration + Vignette + Directional FXAA
    // ------------------------------------------------------------------------
    gl::BindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, m_width, m_height);
    m_postShader.use();
    gl::ActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, m_hdrColorTex);
    gl::ActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, m_bloomTexs[0]);
    gl::ActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, m_ssaoTex);
    m_postShader.setInt("uSceneTex", 0);
    m_postShader.setInt("uBloomTex", 1);
    m_postShader.setInt("uSsaoTex", 2);
    m_postShader.setVec2("uTexelSize", {1.0f / static_cast<float>(m_width), 1.0f / static_cast<float>(m_height)});
    m_postShader.setFloat("uExposure", m_settings.exposure);
    m_postShader.setFloat("uBloomIntensity", m_settings.bloomIntensity);
    m_postShader.setInt("uEnableBloom", m_settings.enableBloom ? 1 : 0);
    m_postShader.setInt("uEnableSSAO", m_settings.enableSSAO ? 1 : 0);
    m_postShader.setInt("uEnableFXAA", m_settings.enableFXAA ? 1 : 0);
    m_postShader.setFloat("uSpeedFactor", m_speedFactor);

    gl::BindVertexArray(m_emptyVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
}

} // namespace apex
