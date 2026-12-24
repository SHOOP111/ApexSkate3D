#include "render/ProceduralTextures.hpp"
#include "core/MathUtils.hpp"
#include <cmath>
#include <algorithm>

namespace apex {
namespace ProceduralTextures {

static uint8_t toByte(float v) {
    return static_cast<uint8_t>(clampf(v, 0.0f, 1.0f) * 255.0f + 0.5f);
}

static void buildNormalFromHeight(const std::vector<float>& height, int w, int h, float strength, std::vector<uint8_t>& outNormal) {
    outNormal.resize(static_cast<size_t>(w * h * 4));
    auto sample = [&](int x, int y) -> float {
        int wx = (x % w + w) % w;
        int wy = (y % h + h) % h;
        return height[static_cast<size_t>(wy * w + wx)];
    };

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float tl = sample(x - 1, y - 1);
            float t  = sample(x,     y - 1);
            float tr = sample(x + 1, y - 1);
            float l  = sample(x - 1, y);
            float r  = sample(x + 1, y);
            float bl = sample(x - 1, y + 1);
            float b  = sample(x,     y + 1);
            float br = sample(x + 1, y + 1);

            float dx = (tr + 2.0f * r + br) - (tl + 2.0f * l + bl);
            float dy = (bl + 2.0f * b + br) - (tl + 2.0f * t + tr);
            glm::vec3 n = safeNormalize(glm::vec3(-dx * strength, -dy * strength, 1.0f));

            size_t idx = static_cast<size_t>((y * w + x) * 4);
            outNormal[idx + 0] = toByte(n.x * 0.5f + 0.5f);
            outNormal[idx + 1] = toByte(n.y * 0.5f + 0.5f);
            outNormal[idx + 2] = toByte(n.z * 0.5f + 0.5f);
            outNormal[idx + 3] = 255;
        }
    }
}

ProceduralTextureSet generateMaterial(MaterialId id, int res) {
    ProceduralTextureSet set;
    set.width = res;
    set.height = res;
    size_t count = static_cast<size_t>(res * res);
    set.albedoRGBA.resize(count * 4, 255);
    set.ormRGBA.resize(count * 4, 255);
    std::vector<float> heightMap(count, 0.5f);

    float normalStrength = 2.0f;

    for (int y = 0; y < res; ++y) {
        float v = static_cast<float>(y) / static_cast<float>(res);
        for (int x = 0; x < res; ++x) {
            float u = static_cast<float>(x) / static_cast<float>(res);
            size_t p = static_cast<size_t>(y * res + x);
            size_t i4 = p * 4;

            glm::vec3 albedo(0.75f);
            float ao = 1.0f;
            float rough = 0.65f;
            float metal = 0.0f;
            float emissive = 0.0f;
            float h = 0.5f;

            switch (id) {
                case MaterialId::ConcretePlaza: {
                    float n1 = fbmTileable2D(u, v, 6, 4, 0.55f, 11);
                    float n2 = fbmTileable2D(u, v, 24, 3, 0.5f, 29);
                    // Concrete expansion joint grid (2x2 slabs)
                    float gx = std::min(std::fmod(u * 2.0f, 1.0f), 1.0f - std::fmod(u * 2.0f, 1.0f));
                    float gy = std::min(std::fmod(v * 2.0f, 1.0f), 1.0f - std::fmod(v * 2.0f, 1.0f));
                    float seam = smoothstepf(0.008f, 0.022f, std::min(gx, gy));
                    float base = 0.58f + (n1 - 0.5f) * 0.16f + (n2 - 0.5f) * 0.06f;
                    albedo = glm::vec3(base * 1.01f, base, base * 0.96f) * lerpf(0.62f, 1.0f, seam);
                    rough = clampf(0.58f + (1.0f - n1) * 0.25f, 0.35f, 0.92f);
                    ao = lerpf(0.55f, 1.0f, seam);
                    h = base * seam;
                    normalStrength = 2.4f;
                    break;
                }
                case MaterialId::BowlConcrete: {
                    float n1 = fbmTileable2D(u, v, 8, 4, 0.5f, 41);
                    float grime = fbmTileable2D(u, v, 3, 3, 0.6f, 47);
                    float base = 0.68f + (n1 - 0.5f) * 0.12f - grime * 0.08f;
                    // Smooth troweled skatepark concrete with subtle blue-teal tint
                    albedo = glm::vec3(base * 0.94f, base * 0.99f, base * 1.02f);
                    rough = clampf(0.32f + n1 * 0.22f, 0.22f, 0.65f);
                    h = 0.5f + (n1 - 0.5f) * 0.35f;
                    normalStrength = 1.4f;
                    break;
                }
                case MaterialId::AsphaltRoad: {
                    float grain = fbmTileable2D(u, v, 32, 3, 0.6f, 61);
                    float macro = fbmTileable2D(u, v, 4, 3, 0.55f, 67);
                    float puddle = smoothstepf(0.58f, 0.72f, macro);
                    float base = 0.14f + grain * 0.10f + (macro - 0.5f) * 0.05f;
                    albedo = glm::vec3(base * 0.98f, base, base * 1.04f) * lerpf(1.0f, 0.72f, puddle);
                    rough = lerpf(0.78f - grain * 0.15f, 0.09f, puddle);
                    h = grain * lerpf(1.0f, 0.1f, puddle);
                    normalStrength = 3.2f;
                    break;
                }
                case MaterialId::BrushedSteel: {
                    float streak = fbmTileable2D(u * 0.25f, v * 4.0f, 8, 4, 0.5f, 83);
                    float scratch = fbmTileable2D(u, v, 20, 3, 0.5f, 89);
                    float base = 0.72f + (streak - 0.5f) * 0.16f;
                    albedo = glm::vec3(base * 0.96f, base * 0.98f, base * 1.03f);
                    rough = clampf(0.18f + scratch * 0.22f, 0.10f, 0.48f);
                    metal = 0.94f;
                    h = streak * 0.6f + scratch * 0.4f;
                    normalStrength = 1.6f;
                    break;
                }
                case MaterialId::MarbleTile: {
                    float vein = std::sin((u * 3.0f + fbmTileable2D(u, v, 4, 4, 0.55f, 101) * 1.8f) * TWO_PI) * 0.5f + 0.5f;
                    vein = std::pow(vein, 3.0f);
                    float gx = std::min(std::fmod(u * 4.0f, 1.0f), 1.0f - std::fmod(u * 4.0f, 1.0f));
                    float gy = std::min(std::fmod(v * 4.0f, 1.0f), 1.0f - std::fmod(v * 4.0f, 1.0f));
                    float seam = smoothstepf(0.01f, 0.025f, std::min(gx, gy));
                    albedo = glm::mix(glm::vec3(0.86f, 0.85f, 0.82f), glm::vec3(0.45f, 0.47f, 0.50f), vein * 0.45f) * lerpf(0.65f, 1.0f, seam);
                    rough = lerpf(0.7f, 0.16f + vein * 0.12f, seam);
                    ao = lerpf(0.65f, 1.0f, seam);
                    h = seam * (0.6f + 0.1f * (1.0f - vein));
                    normalStrength = 1.5f;
                    break;
                }
                case MaterialId::BirchPlywood: {
                    float grain = fbmTileable2D(u * 0.5f, v * 3.0f, 6, 4, 0.55f, 127);
                    float rings = std::sin((v * 14.0f + grain * 4.0f) * PI) * 0.5f + 0.5f;
                    albedo = glm::mix(glm::vec3(0.76f, 0.60f, 0.42f), glm::vec3(0.62f, 0.46f, 0.29f), rings * 0.5f);
                    rough = 0.42f + grain * 0.18f;
                    h = 0.5f + (rings - 0.5f) * 0.25f;
                    normalStrength = 1.3f;
                    break;
                }
                case MaterialId::BrickWall: {
                    float row = std::floor(v * 8.0f);
                    float bu = std::fmod(u * 4.0f + (std::fmod(row, 2.0f) * 0.5f), 1.0f);
                    float bv = std::fmod(v * 8.0f, 1.0f);
                    float mortar = smoothstepf(0.03f, 0.06f, std::min(std::min(bu, 1.0f - bu), std::min(bv, 1.0f - bv)));
                    float n = fbmTileable2D(u, v, 10, 3, 0.55f, 149);
                    glm::vec3 brickCol = glm::vec3(0.56f, 0.24f, 0.18f) * (0.85f + n * 0.3f);
                    glm::vec3 mortarCol = glm::vec3(0.62f, 0.60f, 0.56f);
                    albedo = glm::mix(mortarCol, brickCol, mortar);
                    rough = lerpf(0.88f, 0.72f, mortar);
                    ao = lerpf(0.6f, 1.0f, mortar);
                    h = mortar * (0.7f + n * 0.3f);
                    normalStrength = 3.5f;
                    break;
                }
                case MaterialId::ShippingContainer: {
                    float rib = std::sin(u * 24.0f * TWO_PI) * 0.5f + 0.5f;
                    float rust = smoothstepf(0.62f, 0.80f, fbmTileable2D(u, v, 6, 4, 0.55f, 163));
                    glm::vec3 paint = glm::vec3(0.75f, 0.78f, 0.80f) * (0.85f + 0.15f * rib);
                    glm::vec3 rustCol = glm::vec3(0.42f, 0.19f, 0.09f);
                    albedo = glm::mix(paint, rustCol, rust * 0.6f);
                    rough = lerpf(0.38f, 0.85f, rust);
                    metal = lerpf(0.65f, 0.15f, rust);
                    h = rib * 0.85f;
                    normalStrength = 3.0f;
                    break;
                }
                case MaterialId::GrassPark: {
                    float n1 = fbmTileable2D(u, v, 16, 4, 0.55f, 181);
                    float n2 = worleyTileable2D(u, v, 18, 191);
                    albedo = glm::mix(glm::vec3(0.16f, 0.36f, 0.14f), glm::vec3(0.32f, 0.52f, 0.20f), n1);
                    rough = 0.84f;
                    ao = 0.75f + 0.25f * n2;
                    h = n1 * 0.6f + n2 * 0.4f;
                    normalStrength = 2.6f;
                    break;
                }
                case MaterialId::NeonEmissive: {
                    float scan = 0.85f + 0.15f * std::sin(v * 60.0f * PI);
                    albedo = glm::vec3(1.0f, 1.0f, 1.0f) * scan;
                    rough = 0.15f;
                    metal = 0.1f;
                    emissive = 1.0f;
                    h = 0.5f;
                    break;
                }
                case MaterialId::GlassFacade: {
                    float gx = std::min(std::fmod(u * 4.0f, 1.0f), 1.0f - std::fmod(u * 4.0f, 1.0f));
                    float gy = std::min(std::fmod(v * 8.0f, 1.0f), 1.0f - std::fmod(v * 8.0f, 1.0f));
                    float frame = smoothstepf(0.03f, 0.06f, std::min(gx, gy));
                    float lit = hash2D(static_cast<int>(u * 4.0f), static_cast<int>(v * 8.0f), 211) > 0.65f ? 1.0f : 0.0f;
                    glm::vec3 glassCol = glm::mix(glm::vec3(0.12f, 0.20f, 0.28f), glm::vec3(0.95f, 0.78f, 0.48f), lit * 0.35f);
                    albedo = glm::mix(glm::vec3(0.18f, 0.19f, 0.22f), glassCol, frame);
                    rough = lerpf(0.45f, 0.08f, frame);
                    metal = lerpf(0.8f, 0.35f, frame);
                    emissive = frame * lit * 0.35f;
                    h = lerpf(0.75f, 0.45f, frame);
                    normalStrength = 2.0f;
                    break;
                }
                case MaterialId::GripTape: {
                    float grit = hash2D(x, y, 223);
                    float base = 0.06f + grit * 0.06f;
                    albedo = glm::vec3(base);
                    rough = 0.95f;
                    h = grit;
                    normalStrength = 2.8f;
                    break;
                }
                case MaterialId::DeckGraphicSunset: {
                    // Retro vaporwave sunset gradient + horizon stripes
                    glm::vec3 top(0.12f, 0.05f, 0.32f);
                    glm::vec3 mid(0.95f, 0.24f, 0.45f);
                    glm::vec3 bot(1.0f, 0.76f, 0.18f);
                    albedo = (v < 0.5f) ? glm::mix(bot, mid, v * 2.0f) : glm::mix(mid, top, (v - 0.5f) * 2.0f);
                    float sunDist = std::hypot((u - 0.5f) * 1.4f, (v - 0.45f) * 2.2f);
                    if (sunDist < 0.36f) {
                        float stripe = std::sin(v * 90.0f);
                        if (v > 0.42f || stripe > -0.2f) {
                            albedo = glm::mix(glm::vec3(1.0f, 0.92f, 0.32f), glm::vec3(1.0f, 0.30f, 0.42f), (v - 0.25f) * 2.0f);
                        }
                    }
                    rough = 0.22f;
                    break;
                }
                case MaterialId::DeckGraphicCyber: {
                    float grid = (std::fmod(u * 8.0f, 1.0f) < 0.08f || std::fmod(v * 16.0f, 1.0f) < 0.08f) ? 1.0f : 0.0f;
                    albedo = glm::mix(glm::vec3(0.05f, 0.07f, 0.14f), glm::vec3(0.05f, 0.95f, 0.92f), grid);
                    float diag = smoothstepf(0.45f, 0.52f, std::abs(u - v));
                    albedo = glm::mix(glm::vec3(0.98f, 0.12f, 0.65f), albedo, diag);
                    rough = 0.18f;
                    emissive = grid * 0.4f;
                    break;
                }
                case MaterialId::DeckGraphicMaple: {
                    float grain = fbmTileable2D(u * 0.4f, v * 2.5f, 6, 4, 0.5f, 251);
                    albedo = glm::mix(glm::vec3(0.84f, 0.68f, 0.45f), glm::vec3(0.68f, 0.48f, 0.28f), grain);
                    rough = 0.25f;
                    break;
                }
                case MaterialId::DeckGraphicGold: {
                    float n = fbmTileable2D(u, v, 8, 3, 0.5f, 263);
                    albedo = glm::vec3(0.95f, 0.78f, 0.28f) * (0.88f + 0.2f * n);
                    rough = 0.16f;
                    metal = 0.95f;
                    break;
                }
                case MaterialId::DeckGraphicGraffiti: {
                    float w1 = worleyTileable2D(u, v, 5, 271);
                    float w2 = fbmTileable2D(u, v, 6, 3, 0.6f, 277);
                    glm::vec3 c1(0.95f, 0.22f, 0.18f);
                    glm::vec3 c2(0.12f, 0.85f, 0.55f);
                    glm::vec3 c3(0.98f, 0.85f, 0.12f);
                    albedo = (w1 < 0.35f) ? c1 : ((w2 > 0.52f) ? c2 : c3);
                    rough = 0.28f;
                    break;
                }
                case MaterialId::DeckGraphicCarbon: {
                    int cx = (x / 4) % 2;
                    int cy = (y / 4) % 2;
                    float weave = ((cx ^ cy) == 0) ? 0.16f : 0.08f;
                    albedo = glm::vec3(weave, weave * 1.02f, weave * 1.08f);
                    rough = 0.20f;
                    metal = 0.35f;
                    h = weave * 3.0f;
                    break;
                }
                case MaterialId::SolidColor:
                default: {
                    albedo = glm::vec3(1.0f);
                    rough = 0.45f;
                    metal = 0.05f;
                    h = 0.5f;
                    normalStrength = 0.0f;
                    break;
                }
            }

            set.albedoRGBA[i4 + 0] = toByte(albedo.r);
            set.albedoRGBA[i4 + 1] = toByte(albedo.g);
            set.albedoRGBA[i4 + 2] = toByte(albedo.b);
            set.albedoRGBA[i4 + 3] = 255;

            set.ormRGBA[i4 + 0] = toByte(ao);
            set.ormRGBA[i4 + 1] = toByte(rough);
            set.ormRGBA[i4 + 2] = toByte(metal);
            set.ormRGBA[i4 + 3] = toByte(emissive);

            heightMap[p] = h;
        }
    }

    buildNormalFromHeight(heightMap, res, res, normalStrength, set.normalRGBA);
    return set;
}

} // namespace ProceduralTextures
} // namespace apex
