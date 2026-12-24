#include <gtest/gtest.h>
#include "render/ProceduralTextures.hpp"
#include "render/MeshBuilder.hpp"
#include "audio/AudioEngine.hpp"
#include <cmath>

using namespace apex;

TEST(ProceduralTexturesTest, AllMaterialsGenerateValidRGBAAndNormals) {
    const int res = 64;
    for (int i = 0; i < static_cast<int>(MaterialId::Count); ++i) {
        auto mat = static_cast<MaterialId>(i);
        auto tex = ProceduralTextures::generateMaterial(mat, res);
        EXPECT_EQ(tex.width, res);
        EXPECT_EQ(tex.height, res);
        EXPECT_EQ(tex.albedoRGBA.size(), static_cast<size_t>(res * res * 4));
        EXPECT_EQ(tex.normalRGBA.size(), static_cast<size_t>(res * res * 4));
        EXPECT_EQ(tex.ormRGBA.size(), static_cast<size_t>(res * res * 4));

        // Sample center normal should point predominantly along +Z (tangent space)
        size_t mid = static_cast<size_t>((res / 2 * res + res / 2) * 4);
        EXPECT_GT(tex.normalRGBA[mid + 2], 128u);
    }
}

TEST(MeshBuilderTest, SkateDeckAndBowlGeometryValidity) {
    MeshData deck = MeshBuilder::createSkateDeck();
    EXPECT_GT(deck.vertices.size(), 100u);
    EXPECT_GT(deck.indices.size(), 200u);
    for (const auto& v : deck.vertices) {
        EXPECT_FALSE(std::isnan(v.position.x));
        EXPECT_FALSE(std::isnan(v.normal.y));
        EXPECT_GT(glm::length(v.normal), 0.5f);
    }

    MeshData bowl = MeshBuilder::createBowl(14.0f, 10.0f, 3.5f, 4.0f);
    EXPECT_GT(bowl.vertices.size(), 300u);
    EXPECT_GT(bowl.indices.size(), 1000u);

    MeshData rail = MeshBuilder::createTubeRail({{0, 1, 0}, {5, 1, 0}, {10, 2, 0}}, 0.05f, true, 0.0f);
    EXPECT_GT(rail.vertices.size(), 50u);
    EXPECT_GT(rail.indices.size(), 100u);

    MeshData volcano = MeshBuilder::createVolcano(8.0f, 8.0f, 2.5f, 2.5f, 2.0f);
    EXPECT_GT(volcano.vertices.size(), 16u);
    EXPECT_GT(volcano.indices.size(), 24u);

    MeshData diamond = MeshBuilder::createDiamond(0.45f, 0.85f);
    EXPECT_GT(diamond.vertices.size(), 16u);
    EXPECT_GT(diamond.indices.size(), 30u);
}

TEST(AudioEngineTest, HeadlessProceduralSynthProducesFiniteAudio) {
    AudioEngine audio;
    ASSERT_TRUE(audio.init(true));

    AudioTelemetry tel;
    tel.speed = 15.0f;
    tel.grounded = true;
    tel.grinding = true;
    tel.surfaceType = 2; // wood ramp
    tel.masterVolume = 0.8f;
    tel.enableMusic = true;
    audio.updateTelemetry(tel);
    audio.playOlliePop();
    audio.playTrickChime(true);
    audio.playRailClank();
    audio.playSpeedBoost();
    audio.playCollectiblePickup();

    std::vector<float> buf(512 * 2, 0.0f);
    audio.renderSamples(buf.data(), 512, 48000);

    float energy = 0.0f;
    for (float s : buf) {
        EXPECT_TRUE(std::isfinite(s));
        EXPECT_GE(s, -1.0f);
        EXPECT_LE(s, 1.0f);
        energy += s * s;
    }
    EXPECT_GT(energy, 0.01f);
}
