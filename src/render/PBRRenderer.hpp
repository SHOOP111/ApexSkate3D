#pragma once

#include "render/GLApi.hpp"
#include "render/Shader.hpp"
#include "render/MeshBuilder.hpp"
#include "render/ProceduralTextures.hpp"
#include "render/ParticleSystem.hpp"
#include "physics/SpatialBVH.hpp"
#include "core/ProfileSave.hpp"
#include <glm/glm.hpp>
#include <vector>
#include <array>
#include <utility>

namespace apex {

struct GpuMesh {
    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint ebo = 0;
    uint32_t indexCount = 0;
    MaterialId material = MaterialId::ConcretePlaza;
    glm::vec3 tint{1.0f};
    glm::vec3 emissiveColor{0.0f};
    float emissiveStrength = 0.0f;
    AABB localBounds;
};

struct DrawCommand {
    int meshHandle = -1;
    glm::mat4 model{1.0f};
    MaterialId materialOverride = MaterialId::Count; // Count = use mesh default
    glm::vec3 tint{1.0f};
    glm::vec3 emissiveColor{0.0f};
    float emissiveStrength = 0.0f;
    bool castShadow = true;
};

struct PointLight {
    glm::vec3 position{0.0f};
    glm::vec3 color{1.0f, 0.85f, 0.65f};
    float intensity = 25.0f;
    float radius = 28.0f;
};

class PBRRenderer {
public:
    static constexpr int kShadowCascades = 3;
    static constexpr int kShadowResolution = 2048;
    static constexpr int kMaxPointLights = 16;

    PBRRenderer() = default;
    ~PBRRenderer();

    bool init(int width, int height);
    void resize(int width, int height);
    void destroy();

    int uploadMesh(const MeshData& mesh, MaterialId mat, const glm::vec3& tint = glm::vec3(1.0f));
    void clearMeshes();

    void beginFrame(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& camPos,
                    const GraphicsSettings& settings, float elapsedTime, float speedFactor);
    void submit(const DrawCommand& cmd);
    void setPointLights(const std::vector<PointLight>& lights);
    void endFrame(ParticleSystem* particles = nullptr);

    glm::vec3 sunDirection() const { return m_sunDir; }
    glm::vec3 sunColor() const { return m_sunColor; }
    int lastVisibleDrawCalls() const { return m_lastVisibleDraws; }
    int lastCulledDrawCalls() const { return m_lastCulledDraws; }

private:
    struct MaterialTextures {
        GLuint albedo = 0;
        GLuint normal = 0;
        GLuint orm = 0;
    };

    bool initShaders();
    bool initFramebuffers(int w, int h);
    void destroyFramebuffers();
    void initProceduralMaterials();
    void computeSunAndSky(float timeOfDay);
    void computeCascadeMatrices(const glm::mat4& view, const glm::mat4& proj);
    void extractFrustumPlanes(const glm::mat4& viewProj);
    bool isBoxInFrustum(const AABB& worldBox) const;
    static AABB transformAABB(const AABB& local, const glm::mat4& m);

    int m_width = 1280;
    int m_height = 720;

    // Materials & meshes
    std::array<MaterialTextures, static_cast<size_t>(MaterialId::Count)> m_materials{};
    std::vector<GpuMesh> m_meshes;
    std::vector<DrawCommand> m_drawQueue;
    std::vector<PointLight> m_pointLights;
    std::vector<std::pair<float, int>> m_lightOrder;
    std::array<glm::vec4, kMaxPointLights> m_lightPosRadBuf{};
    std::array<glm::vec4, kMaxPointLights> m_lightColIntBuf{};
    std::array<glm::vec4, 6> m_frustumPlanes{};

    // Frame state
    glm::mat4 m_view{1.0f};
    glm::mat4 m_proj{1.0f};
    glm::vec3 m_camPos{0.0f};
    GraphicsSettings m_settings{};
    float m_time = 0.0f;
    float m_speedFactor = 0.0f;
    int m_lastVisibleDraws = 0;
    int m_lastCulledDraws = 0;

    // Sun & Sky
    glm::vec3 m_sunDir{0.5f, 0.5f, 0.5f};
    glm::vec3 m_sunColor{1.0f, 0.92f, 0.80f};
    glm::vec3 m_skyZenith{0.15f, 0.38f, 0.78f};
    glm::vec3 m_skyHorizon{0.85f, 0.55f, 0.35f};
    float m_sunIntensity = 4.0f;
    float m_nightFactor = 0.0f;

    // Cascaded Shadow Maps
    GLuint m_shadowFbo = 0;
    GLuint m_shadowTexArray = 0;
    std::array<glm::mat4, kShadowCascades> m_lightSpaceMats{};
    std::array<float, kShadowCascades> m_cascadeSplits{18.0f, 65.0f, 220.0f};

    // HDR Scene FBO
    GLuint m_hdrFbo = 0;
    GLuint m_hdrColorTex = 0;
    GLuint m_hdrDepthTex = 0;

    // SSAO FBO
    GLuint m_ssaoFbo = 0;
    GLuint m_ssaoTex = 0;

    // Bloom mip chain (5 levels)
    static constexpr int kBloomMips = 5;
    std::array<GLuint, kBloomMips> m_bloomFbos{};
    std::array<GLuint, kBloomMips> m_bloomTexs{};
    std::array<glm::ivec2, kBloomMips> m_bloomSizes{};

    // Fullscreen triangle VAO
    GLuint m_emptyVao = 0;

    // Shaders
    Shader m_shadowShader;
    Shader m_pbrShader;
    Shader m_skyShader;
    Shader m_ssaoShader;
    Shader m_bloomDownShader;
    Shader m_bloomUpShader;
    Shader m_postShader;
};

} // namespace apex
