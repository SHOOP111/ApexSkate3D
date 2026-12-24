#pragma once

#include <cstdint>
#include <vector>

namespace apex {

enum class MaterialId : int {
    ConcretePlaza = 0,
    BowlConcrete = 1,
    AsphaltRoad = 2,
    BrushedSteel = 3,
    MarbleTile = 4,
    BirchPlywood = 5,
    BrickWall = 6,
    ShippingContainer = 7,
    GrassPark = 8,
    NeonEmissive = 9,
    GlassFacade = 10,
    GripTape = 11,
    DeckGraphicSunset = 12,
    DeckGraphicCyber = 13,
    DeckGraphicMaple = 14,
    DeckGraphicGold = 15,
    DeckGraphicGraffiti = 16,
    DeckGraphicCarbon = 17,
    SolidColor = 18,
    Count
};

struct ProceduralTextureSet {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> albedoRGBA;   // sRGB albedo
    std::vector<uint8_t> normalRGBA;   // Tangent-space normal (XYZ mapped to 0..255)
    std::vector<uint8_t> ormRGBA;      // R = AO, G = Roughness, B = Metallic, A = Emissive mask
};

namespace ProceduralTextures {

ProceduralTextureSet generateMaterial(MaterialId id, int resolution = 256);

} // namespace ProceduralTextures

} // namespace apex
