#include "world/WorldGenerator.hpp"
#include "core/MathUtils.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <unordered_map>

namespace apex {

std::string WorldData::findNearestDistrictName(const glm::vec3& pos) const {
    if (districts.empty()) return "Sunset Bay";
    float bestD2 = 1e30f;
    size_t bestIdx = 0;
    for (size_t i = 0; i < districts.size(); ++i) {
        glm::vec3 d = pos - districts[i].spawnPos;
        float d2 = d.x * d.x + d.z * d.z;
        if (d2 < bestD2) {
            bestD2 = d2;
            bestIdx = i;
        }
    }
    return districts[bestIdx].name;
}

namespace WorldGenerator {

struct WorldBuilder {
    WorldData world;
    int currentChunk = 0; // Per-district spatial batching for tight AABB frustum culling!
    std::unordered_map<int, size_t> matBatchIndex;

    WorldBatch& getBatch(MaterialId mat) {
        int key = currentChunk * 64 + static_cast<int>(mat);
        auto it = matBatchIndex.find(key);
        if (it != matBatchIndex.end()) return world.batches[it->second];
        size_t idx = world.batches.size();
        WorldBatch b;
        b.material = mat;
        if (mat == MaterialId::NeonEmissive) {
            b.emissiveColor = glm::vec3(1.0f, 0.32f, 0.72f);
            b.emissiveStrength = 2.6f;
        }
        world.batches.push_back(std::move(b));
        matBatchIndex[key] = idx;
        return world.batches[idx];
    }

    static uint8_t surfaceFromMat(MaterialId mat) {
        switch (mat) {
            case MaterialId::AsphaltRoad: return 1;
            case MaterialId::BirchPlywood: return 2;
            case MaterialId::BrushedSteel:
            case MaterialId::ShippingContainer: return 3;
            case MaterialId::GrassPark: return 4;
            default: return 0;
        }
    }

    void addGeometry(const MeshData& mesh, const glm::mat4& xf, MaterialId mat, bool collidable = true) {
        auto& batch = getBatch(mat);
        batch.mesh.append(mesh, xf);
        if (collidable) {
            uint8_t surf = surfaceFromMat(mat);
            for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
                glm::vec3 a = glm::vec3(xf * glm::vec4(mesh.vertices[mesh.indices[i]].position, 1.0f));
                glm::vec3 b = glm::vec3(xf * glm::vec4(mesh.vertices[mesh.indices[i + 1]].position, 1.0f));
                glm::vec3 c = glm::vec3(xf * glm::vec4(mesh.vertices[mesh.indices[i + 2]].position, 1.0f));
                world.bvh.addTriangle(a, b, c, surf);
            }
        }
    }

    void addBox(const glm::vec3& center, const glm::vec3& size, float yawDeg, MaterialId mat,
                const glm::vec3& color = glm::vec3(1.0f), bool collidable = true) {
        MeshData m = MeshBuilder::createBox(size, color);
        glm::mat4 xf = glm::translate(glm::mat4(1.0f), center) *
                       glm::rotate(glm::mat4(1.0f), yawDeg * DEG2RAD, glm::vec3(0, 1, 0));
        addGeometry(m, xf, mat, collidable);
    }

    void addQuarterPipe(const glm::vec3& pos, float yawDeg, float width, float height, float depth,
                        MaterialId mat, bool addCopingRail = true, const glm::vec3& color = glm::vec3(1.0f)) {
        MeshData qp = MeshBuilder::createQuarterPipe(width, height, depth, 14, 1.6f, color);
        glm::mat4 xf = glm::translate(glm::mat4(1.0f), pos) *
                       glm::rotate(glm::mat4(1.0f), yawDeg * DEG2RAD, glm::vec3(0, 1, 0));
        addGeometry(qp, xf, mat, true);

        if (addCopingRail) {
            glm::vec3 p0 = glm::vec3(xf * glm::vec4(-width * 0.5f, height + 0.04f, 0.0f, 1.0f));
            glm::vec3 p1 = glm::vec3(xf * glm::vec4( width * 0.5f, height + 0.04f, 0.0f, 1.0f));
            addRail("Quarter Coping", {p0, p1}, false, 0.0f, true);
        }
    }

    void addRamp(const glm::vec3& pos, float yawDeg, float width, float height, float depth,
                 MaterialId mat, const glm::vec3& color = glm::vec3(1.0f)) {
        MeshData r = MeshBuilder::createRamp(width, height, depth, color);
        glm::mat4 xf = glm::translate(glm::mat4(1.0f), pos) *
                       glm::rotate(glm::mat4(1.0f), yawDeg * DEG2RAD, glm::vec3(0, 1, 0));
        addGeometry(r, xf, mat, true);
    }

    void addVolcano(const glm::vec3& pos, float baseW, float baseD, float topW, float topD, float height,
                    MaterialId mat, const glm::vec3& color = glm::vec3(1.0f)) {
        MeshData v = MeshBuilder::createVolcano(baseW, baseD, topW, topD, height, color);
        addGeometry(v, glm::translate(glm::mat4(1.0f), pos), mat, true);
    }

    void addRail(const std::string& name, const std::vector<glm::vec3>& pts, bool posts, float groundY, bool isMetal = true) {
        if (pts.size() < 2) return;
        world.rails.push_back({name, pts, isMetal});
        MeshData tube = MeshBuilder::createTubeRail(pts, 0.06f, posts, groundY, glm::vec3(0.92f, 0.94f, 0.98f));
        addGeometry(tube, glm::mat4(1.0f), MaterialId::BrushedSteel, false);
    }

    void addStreetLamp(const glm::vec3& basePos, const glm::vec3& lightCol = glm::vec3(1.0f, 0.82f, 0.55f), float height = 8.5f) {
        MeshData pole = MeshBuilder::createCylinder(0.14f, 0.09f, height, 10, glm::vec3(0.25f, 0.27f, 0.30f));
        addGeometry(pole, glm::translate(glm::mat4(1.0f), basePos + glm::vec3(0, height * 0.5f, 0)), MaterialId::BrushedSteel, false);
        addBox(basePos + glm::vec3(0, height + 0.1f, 0), {0.9f, 0.22f, 0.45f}, 0.0f, MaterialId::NeonEmissive, lightCol, false);
        world.lights.push_back({basePos + glm::vec3(0, height - 0.3f, 0), lightCol, 35.0f, 34.0f});
    }

    void addPalmTree(const glm::vec3& basePos, float height = 9.0f) {
        MeshData trunk = MeshBuilder::createCylinder(0.26f, 0.14f, height, 8, glm::vec3(0.45f, 0.33f, 0.22f));
        addGeometry(trunk, glm::translate(glm::mat4(1.0f), basePos + glm::vec3(0, height * 0.5f, 0)), MaterialId::BirchPlywood, false);
        for (int i = 0; i < 6; ++i) {
            float ang = static_cast<float>(i) * 60.0f;
            glm::mat4 xf = glm::translate(glm::mat4(1.0f), basePos + glm::vec3(0, height, 0)) *
                           glm::rotate(glm::mat4(1.0f), ang * DEG2RAD, glm::vec3(0, 1, 0)) *
                           glm::rotate(glm::mat4(1.0f), 28.0f * DEG2RAD, glm::vec3(1, 0, 0)) *
                           glm::translate(glm::mat4(1.0f), glm::vec3(0, 0, 1.8f));
            MeshData frond = MeshBuilder::createBox({0.65f, 0.08f, 3.6f}, glm::vec3(0.18f, 0.52f, 0.18f));
            addGeometry(frond, xf, MaterialId::GrassPark, false);
        }
    }

    void addSpeedPad(const glm::vec3& pos, const glm::vec3& dir, float boostSpeed = 28.0f) {
        world.speedPads.push_back({pos, safeNormalize(dir), 3.2f, boostSpeed});
        float yaw = std::atan2(dir.x, dir.z) * RAD2DEG;
        addBox(pos + glm::vec3(0, 0.04f, 0), {2.8f, 0.06f, 4.5f}, yaw, MaterialId::NeonEmissive, glm::vec3(0.1f, 0.95f, 1.0f), false);
    }
};

WorldData generateSunsetBayMetropolis() {
    WorldBuilder wb;

    // ------------------------------------------------------------------------
    // Base World Ground (600m x 600m Asphalt City Floor) — Chunk 0
    // ------------------------------------------------------------------------
    wb.currentChunk = 0;
    {
        MeshData ground = MeshBuilder::createGroundPlane(600.0f, 600.0f, 6.0f, glm::vec3(1.0f));
        wb.addGeometry(ground, glm::mat4(1.0f), MaterialId::AsphaltRoad, true);
    }

    // ========================================================================
    // DISTRICT 0: DOWNTOWN CONCRETE PLAZA (Center: 0, 0, 0) — Chunk 1
    // ========================================================================
    wb.currentChunk = 1;
    wb.world.districts.push_back({
        "Downtown Concrete Plaza",
        "Marble ledges, 10-stair handrails, fountain transfer, rainbow rail & neon skyline.",
        {0.0f, 0.4f, 24.0f}, 0.0f
    });

    // Main raised concrete plaza apron
    wb.addBox({0, 0.04f, 0}, {92.0f, 0.08f, 92.0f}, 0.0f, MaterialId::ConcretePlaza);

    // Central marble tiered platform with 10-stair set + dual Hubba ledges + center rail
    wb.addBox({0, 1.1f, -14.0f}, {22.0f, 2.2f, 14.0f}, 0.0f, MaterialId::MarbleTile);
    {
        MeshData stairs = MeshBuilder::createStairs(12.0f, 2.2f, 6.5f, 10, glm::vec3(0.95f, 0.94f, 0.91f));
        wb.addGeometry(stairs, glm::translate(glm::mat4(1.0f), {0.0f, 0.0f, -3.75f}), MaterialId::MarbleTile, true);
    }
    // Center stair handrail
    wb.addRail("Downtown 10-Stair Rail", {{0.0f, 3.05f, -7.0f}, {0.0f, 0.85f, -0.3f}}, true, 0.0f);
    // Flanking Hubba ledges
    wb.addBox({-7.2f, 1.6f, -3.7f}, {1.8f, 3.2f, 7.0f}, 0.0f, MaterialId::ConcretePlaza);
    wb.addRail("West Hubba Ledge", {{-7.2f, 3.25f, -7.2f}, {-7.2f, 1.1f, -0.2f}}, false, 0.0f, false);
    wb.addBox({ 7.2f, 1.6f, -3.7f}, {1.8f, 3.2f, 7.0f}, 0.0f, MaterialId::ConcretePlaza);
    wb.addRail("East Hubba Ledge", {{ 7.2f, 3.25f, -7.2f}, { 7.2f, 1.1f, -0.2f}}, false, 0.0f, false);

    // Back roll-up ramps to the marble platform
    wb.addRamp({-15.5f, 0.0f, -14.0f}, -90.0f, 10.0f, 2.2f, 9.0f, MaterialId::ConcretePlaza);
    wb.addRamp({ 15.5f, 0.0f, -14.0f},  90.0f, 10.0f, 2.2f, 9.0f, MaterialId::ConcretePlaza);

    // Plaza Fountain + Kicker Gap
    wb.addBox({0.0f, 0.45f, 12.0f}, {7.5f, 0.9f, 5.5f}, 0.0f, MaterialId::MarbleTile, glm::vec3(0.85f, 0.92f, 0.98f));
    wb.addRamp({-6.5f, 0.0f, 12.0f}, -90.0f, 4.5f, 1.35f, 4.2f, MaterialId::BirchPlywood);
    wb.addRamp({ 6.5f, 0.0f, 12.0f},  90.0f, 4.5f, 1.35f, 4.2f, MaterialId::BirchPlywood);
    wb.world.gaps.push_back({"PLAZA FOUNTAIN TRANSFER", {-6.5f, 1.5f, 12.0f}, {6.5f, 1.5f, 12.0f}, 4.5f, 2000});

    // Long street grind rails, curved Rainbow Rail & manual pads around plaza
    wb.addRail("Plaza Long Flatbar", {{-22.0f, 0.72f, 18.0f}, {-22.0f, 0.72f, -4.0f}}, true, 0.0f);
    wb.addRail("Plaza Kinked S-Rail", {{22.0f, 0.75f, 20.0f}, {22.0f, 1.15f, 8.0f}, {26.0f, 1.15f, -4.0f}, {26.0f, 0.70f, -16.0f}}, true, 0.0f);
    {
        // Curved Rainbow Arch Rail in front of the plaza!
        std::vector<glm::vec3> rainbowPts;
        for (int i = 0; i <= 10; ++i) {
            float t = static_cast<float>(i) / 10.0f;
            float x = lerpf(-14.0f, 14.0f, t);
            float y = 0.65f + std::sin(t * PI) * 1.45f;
            rainbowPts.push_back({x, y, 28.0f});
        }
        wb.addRail("Plaza Rainbow Arch", rainbowPts, true, 0.0f);
    }
    wb.addBox({-28.0f, 0.28f, 6.0f}, {4.5f, 0.56f, 16.0f}, 0.0f, MaterialId::MarbleTile); // Manual pad
    wb.addBox({ 30.0f, 0.28f, 6.0f}, {4.5f, 0.56f, 16.0f}, 0.0f, MaterialId::MarbleTile); // Manual pad

    // Wallride billboard wall on the northwest plaza edge!
    wb.addBox({-26.0f, 2.5f, -26.0f}, {16.0f, 5.0f, 1.2f}, 0.0f, MaterialId::BrickWall);
    wb.addBox({-26.0f, 5.2f, -26.0f}, {16.2f, 0.35f, 1.3f}, 0.0f, MaterialId::NeonEmissive, {0.15f, 0.95f, 1.0f}, false);

    // Perimeter Quarter-pipes framing the Plaza
    wb.addQuarterPipe({-40.0f, 0.0f, 0.0f},  90.0f, 26.0f, 3.4f, 4.0f, MaterialId::ConcretePlaza);
    wb.addQuarterPipe({ 40.0f, 0.0f, 0.0f}, -90.0f, 26.0f, 3.4f, 4.0f, MaterialId::ConcretePlaza);
    wb.addQuarterPipe({0.0f, 0.0f, 40.0f},  180.0f, 28.0f, 3.2f, 3.8f, MaterialId::ConcretePlaza);

    // Downtown Skyscrapers & Neon Billboards around skyline perimeter
    const glm::vec3 towerSpecs[] = {
        {-68, 52, -72}, {-32, 68, -88}, {36, 76, -86}, {74, 58, -68},
        {-82, 46, 54},  {82, 62, 58},   {-60, 42, 82}, {62, 48, 86}
    };
    for (int i = 0; i < 8; ++i) {
        glm::vec3 ts = towerSpecs[i];
        wb.addBox({ts.x, ts.y * 0.5f, ts.z}, {22.0f, ts.y, 22.0f}, 0.0f, MaterialId::GlassFacade);
        glm::vec3 neonCol = (i % 2 == 0) ? glm::vec3(1.0f, 0.22f, 0.65f) : glm::vec3(0.12f, 0.88f, 1.0f);
        wb.addBox({ts.x, ts.y - 2.0f, ts.z}, {22.6f, 1.4f, 22.6f}, 0.0f, MaterialId::NeonEmissive, neonCol, false);
    }

    // Plaza streetlamps
    wb.addStreetLamp({-30, 0, 28});
    wb.addStreetLamp({ 30, 0, 28});
    wb.addStreetLamp({-30, 0, -26});
    wb.addStreetLamp({ 30, 0, -26});

    // ========================================================================
    // DISTRICT 1: VENICE POOL & BOWL PARK (Center: -118, 0, -36) — Chunk 2
    // ========================================================================
    wb.currentChunk = 2;
    wb.world.districts.push_back({
        "Venice Pool & Bowl Park",
        "Deep concrete skate bowls, 360 coping, spine transfers, volcano pyramid & palms.",
        {-92.0f, 0.4f, -36.0f}, -HALF_PI
    });

    // Concrete deck slab around bowls
    wb.addBox({-118.0f, 0.04f, -36.0f}, {84.0f, 0.08f, 84.0f}, 0.0f, MaterialId::BowlConcrete);

    // Big oval concrete bowl (raised above ground on a solid concrete podium!)
    {
        float bowlDeckH = 4.2f;
        MeshData bowl = MeshBuilder::createBowl(15.0f, 11.5f, 3.8f, 4.2f, 36, 12);
        wb.addGeometry(bowl, glm::translate(glm::mat4(1.0f), {-124.0f, bowlDeckH, -36.0f}), MaterialId::BowlConcrete, true);

        // Solid exterior skirt walls enclosing the raised bowl deck (no floating saucer!)
        wb.addBox({-124.0f, bowlDeckH * 0.5f, -50.6f}, {36.4f, bowlDeckH, 0.8f}, 0.0f, MaterialId::ConcretePlaza);
        wb.addBox({-124.0f, bowlDeckH * 0.5f, -21.4f}, {36.4f, bowlDeckH, 0.8f}, 0.0f, MaterialId::ConcretePlaza);
        wb.addBox({-142.2f, bowlDeckH * 0.5f, -36.0f}, {0.8f, bowlDeckH, 29.2f}, 0.0f, MaterialId::ConcretePlaza);
        wb.addBox({-105.8f, bowlDeckH * 0.5f, -36.0f}, {0.8f, bowlDeckH, 29.2f}, 0.0f, MaterialId::ConcretePlaza);

        // Roll-up access ramps onto the bowl deck (FIXED +90 deg so high edge meets bowl at x=-106!)
        wb.addRamp({-100.0f, 0.0f, -36.0f},  90.0f, 12.0f, bowlDeckH, 12.0f, MaterialId::BowlConcrete);
        wb.addRamp({-124.0f, 0.0f, -15.5f},   0.0f, 14.0f, bowlDeckH, 12.0f, MaterialId::BowlConcrete);

        // Bowl coping grind ring (24-segment closed loop for endless 360° grinds!)
        std::vector<glm::vec3> copingPts;
        for (int i = 0; i <= 24; ++i) {
            float a = (static_cast<float>(i) / 24.0f) * TWO_PI;
            copingPts.push_back({-124.0f + std::cos(a) * 15.0f, bowlDeckH + 0.06f, -36.0f + std::sin(a) * 11.5f});
        }
        wb.addRail("Venice Bowl Coping", copingPts, false, 0.0f, true);
    }

    // Venice Volcano Pyramid obstacle!
    wb.addVolcano({-96.0f, 0.0f, -14.0f}, 12.0f, 12.0f, 3.6f, 3.6f, 2.3f, MaterialId::BowlConcrete);
    wb.world.gaps.push_back({"VENICE VOLCANO FLY", {-96.0f, 2.5f, -8.5f}, {-96.0f, 2.5f, -19.5f}, 4.5f, 1900});

    // Spine transfer (two back-to-back quarter-pipes)
    wb.addQuarterPipe({-112.0f, 0.0f, -64.0f},   0.0f, 14.0f, 3.2f, 3.8f, MaterialId::BowlConcrete);
    wb.addQuarterPipe({-112.0f, 0.0f, -67.2f}, 180.0f, 14.0f, 3.2f, 3.8f, MaterialId::BowlConcrete);
    wb.world.gaps.push_back({"VENICE SPINE TRANSFER", {-112.0f, 3.5f, -63.0f}, {-112.0f, 3.5f, -68.0f}, 4.5f, 1800});

    // Palm trees & warm sunset lights around Venice Park
    for (int i = 0; i < 6; ++i) {
        float ang = static_cast<float>(i) * 60.0f * DEG2RAD;
        wb.addPalmTree({-118.0f + std::cos(ang) * 44.0f, 0.0f, -36.0f + std::sin(ang) * 44.0f}, 9.5f + (i % 2) * 2.0f);
    }
    wb.addStreetLamp({-100.0f, 0.0f, -12.0f}, {1.0f, 0.62f, 0.35f});
    wb.addStreetLamp({-144.0f, 0.0f, -58.0f}, {1.0f, 0.62f, 0.35f});

    // ========================================================================
    // DISTRICT 2: X-GAMES MEGA-RAMP ARENA (Center: 132, 0, -65) — Chunk 3
    // ========================================================================
    wb.currentChunk = 3;
    wb.world.districts.push_back({
        "X-Games Mega-Ramp Arena",
        "22m drop-in tower, 20m canyon gap jump & colossal 11m vert quarter-pipe!",
        {132.0f, 20.6f, -15.0f}, 0.0f
    });

    // Giant start tower platform at (132, 20, -15) facing -Z
    wb.addBox({132.0f, 10.0f, -12.0f}, {14.0f, 20.0f, 10.0f}, 0.0f, MaterialId::BirchPlywood);
    // Steep mega roll-in ramp descending toward -Z (from z=-17 down to z=-57)
    wb.addRamp({132.0f, 0.0f, -37.0f}, 180.0f, 14.0f, 20.0f, 40.0f, MaterialId::BirchPlywood);
    // Speed boost strip at bottom of roll-in
    wb.addSpeedPad({132.0f, 0.05f, -62.0f}, {0.0f, 0.0f, -1.0f}, 36.0f);
    // Mega Launch Kicker (z=-68 to z=-80, rises to 7.5m!)
    wb.addRamp({132.0f, 0.0f, -74.0f}, 0.0f, 14.0f, 7.5f, 12.0f, MaterialId::BirchPlywood);
    // 18-meter CANYON GAP -> Landing Downslope (z=-98 to z=-122)
    wb.addRamp({132.0f, 0.0f, -110.0f}, 180.0f, 18.0f, 6.5f, 24.0f, MaterialId::BirchPlywood);
    wb.world.gaps.push_back({"MEGA CANYON GAP", {132.0f, 8.5f, -80.0f}, {132.0f, 5.5f, -104.0f}, 9.0f, 5000});

    // Colossal 11m Mega Quarter-Pipe Wall at the end (z=-148)
    wb.addQuarterPipe({132.0f, 0.0f, -148.0f}, 0.0f, 24.0f, 11.0f, 10.5f, MaterialId::BirchPlywood);

    // Stadium floodlight towers around Mega-Ramp
    wb.addStreetLamp({114.0f, 0.0f, -65.0f},  {0.85f, 0.94f, 1.0f}, 18.0f);
    wb.addStreetLamp({150.0f, 0.0f, -65.0f},  {0.85f, 0.94f, 1.0f}, 18.0f);
    wb.addStreetLamp({114.0f, 0.0f, -135.0f}, {0.85f, 0.94f, 1.0f}, 18.0f);
    wb.addStreetLamp({150.0f, 0.0f, -135.0f}, {0.85f, 0.94f, 1.0f}, 18.0f);

    // ========================================================================
    // DISTRICT 3: INDUSTRIAL DOCKYARD (Center: 115, 0, 115) — Chunk 4
    // ========================================================================
    wb.currentChunk = 4;
    wb.world.districts.push_back({
        "Industrial Dockyard",
        "Shipping container rooftop bridges, kinked steel rails & crane leaps.",
        {86.0f, 0.4f, 115.0f}, HALF_PI // FIXED: +HALF_PI faces +X directly into the Dockyard!
    });

    wb.addBox({115.0f, 0.04f, 115.0f}, {86.0f, 0.08f, 86.0f}, 0.0f, MaterialId::ConcretePlaza);

    // Shipping containers with ramp bridges
    wb.addBox({105.0f, 1.5f, 105.0f}, {12.0f, 3.0f, 4.0f},  0.0f, MaterialId::ShippingContainer, {0.82f, 0.22f, 0.18f});
    wb.addBox({125.0f, 1.5f, 105.0f}, {12.0f, 3.0f, 4.0f},  0.0f, MaterialId::ShippingContainer, {0.16f, 0.44f, 0.72f});
    wb.addBox({125.0f, 4.5f, 105.0f}, {12.0f, 3.0f, 4.0f},  0.0f, MaterialId::ShippingContainer, {0.88f, 0.65f, 0.14f});
    wb.addRamp({94.5f, 0.0f, 105.0f}, -90.0f, 4.0f, 3.0f, 9.0f, MaterialId::BrushedSteel);
    wb.addRamp({115.0f, 3.0f, 105.0f}, -90.0f, 4.0f, 3.0f, 8.0f, MaterialId::BrushedSteel);
    wb.addRamp({136.0f, 0.0f, 105.0f},  90.0f, 4.0f, 6.0f, 12.0f, MaterialId::BrushedSteel);
    wb.world.gaps.push_back({"CONTAINER ROOFTOP LEAP", {111.0f, 4.2f, 105.0f}, {120.0f, 6.5f, 105.0f}, 5.5f, 2500});

    // Massive dockyard double-kink rail
    wb.addRail("Dockyard Crane Rail", {
        {92.0f, 0.85f, 130.0f},
        {108.0f, 1.85f, 130.0f},
        {126.0f, 1.85f, 124.0f},
        {142.0f, 0.85f, 124.0f}
    }, true, 0.0f);

    wb.addQuarterPipe({148.0f, 0.0f, 115.0f}, -90.0f, 26.0f, 4.2f, 4.8f, MaterialId::BrickWall);
    wb.addStreetLamp({100.0f, 0.0f, 138.0f}, {1.0f, 0.55f, 0.22f}, 11.0f);
    wb.addStreetLamp({135.0f, 0.0f, 95.0f},  {1.0f, 0.55f, 0.22f}, 11.0f);

    // ========================================================================
    // DISTRICT 4: SUNSET BOULEVARD HILL BOMB (Center: -135, 0, 120) — Chunk 5
    // ========================================================================
    wb.currentChunk = 5;
    wb.world.districts.push_back({
        "Sunset Boulevard Hill Bomb",
        "High-speed downhill boulevard with speed pads, street kickers & curb rails.",
        {-135.0f, 16.5f, 220.0f}, 0.0f
    });

    // Elevated hillside platform + 130m sweeping downhill road!
    wb.addBox({-135.0f, 8.0f, 224.0f}, {20.0f, 16.0f, 16.0f}, 0.0f, MaterialId::AsphaltRoad);
    wb.addRamp({-135.0f, 0.0f, 151.0f}, 180.0f, 20.0f, 16.0f, 130.0f, MaterialId::AsphaltRoad);
    wb.addSpeedPad({-135.0f, 10.2f, 170.0f}, {0.0f, -0.12f, -1.0f}, 32.0f);
    wb.addSpeedPad({-135.0f, 4.1f, 120.0f},  {0.0f, -0.12f, -1.0f}, 36.0f);

    // Side rails down Sunset Boulevard
    wb.addRail("Sunset Blvd West Rail", {{-144.2f, 16.7f, 216.0f}, {-144.2f, 0.7f, 86.0f}}, true, 0.0f);
    wb.addRail("Sunset Blvd East Rail", {{-125.8f, 16.7f, 216.0f}, {-125.8f, 0.7f, 86.0f}}, true, 0.0f);

    // Catcher quarter-pipe at the bottom of the hill bomb
    wb.addQuarterPipe({-135.0f, 0.0f, 52.0f}, 0.0f, 26.0f, 6.0f, 6.5f, MaterialId::ConcretePlaza);
    wb.world.gaps.push_back({"SUNSET HILL LAUNCH", {-135.0f, 3.0f, 92.0f}, {-135.0f, 7.0f, 54.0f}, 7.0f, 3000});
    wb.addStreetLamp({-147.0f, 8.0f, 150.0f}, {1.0f, 0.45f, 0.75f}, 10.0f);
    wb.addStreetLamp({-123.0f, 4.0f, 115.0f}, {0.25f, 0.85f, 1.0f}, 10.0f);

    // ========================================================================
    // DISTRICT 5: VERT HALFPIPE & STREET LEAGUE ARENA (Center: 0, 0, -145) — Chunk 6
    // ========================================================================
    wb.currentChunk = 6;
    wb.world.districts.push_back({
        "Vert Halfpipe & Street Arena",
        "Competition 5m vert halfpipe, euro-gap funbox & pro street rails.",
        {0.0f, 0.4f, -120.0f}, 0.0f
    });

    wb.addBox({0.0f, 0.04f, -145.0f}, {88.0f, 0.08f, 76.0f}, 0.0f, MaterialId::ConcretePlaza);

    // Pro 5m Vert Halfpipe (facing each other along X)
    wb.addQuarterPipe({-26.0f, 0.0f, -150.0f},  90.0f, 22.0f, 5.0f, 5.2f, MaterialId::BirchPlywood);
    wb.addQuarterPipe({ -4.0f, 0.0f, -150.0f}, -90.0f, 22.0f, 5.0f, 5.2f, MaterialId::BirchPlywood);
    wb.world.gaps.push_back({"HALFPIPE CHANNEL TRANSFER", {-15.0f, 5.5f, -142.0f}, {-15.0f, 5.5f, -158.0f}, 5.5f, 2200});

    // Street League Funbox + A-Frame Rail on the east side
    wb.addBox({22.0f, 0.85f, -148.0f}, {8.0f, 1.7f, 8.0f}, 0.0f, MaterialId::ConcretePlaza);
    wb.addRamp({22.0f, 0.0f, -141.0f},   0.0f, 8.0f, 1.7f, 6.0f, MaterialId::ConcretePlaza);
    wb.addRamp({22.0f, 0.0f, -155.0f}, 180.0f, 8.0f, 1.7f, 6.0f, MaterialId::ConcretePlaza);
    wb.addRail("Street League A-Frame Rail", {
        {22.0f, 0.65f, -138.0f},
        {22.0f, 2.35f, -144.0f},
        {22.0f, 2.35f, -152.0f},
        {22.0f, 0.65f, -158.0f}
    }, true, 0.0f);
    wb.world.gaps.push_back({"STREET LEAGUE FUNBOX FLY", {22.0f, 2.2f, -141.0f}, {22.0f, 2.2f, -155.0f}, 4.5f, 1800});

    wb.addStreetLamp({-30.0f, 0.0f, -128.0f}, {0.3f, 0.92f, 1.0f}, 11.0f);
    wb.addStreetLamp({ 30.0f, 0.0f, -128.0f}, {1.0f, 0.35f, 0.85f}, 11.0f);

    // ========================================================================
    // COLLECTIBLES: S-K-A-T-E Letters + 3 Golden Tapes across the Metropolis!
    // ========================================================================
    wb.world.collectibles = {
        {"letter_S", "S", CollectibleType::SkateLetter, {  0.0f, 3.6f,  -7.0f}, false}, // Above Downtown 10-stair
        {"letter_K", "K", CollectibleType::SkateLetter, {-112.0f, 5.2f, -65.5f}, false}, // Above Venice Spine
        {"letter_A", "A", CollectibleType::SkateLetter, { 132.0f, 11.5f, -90.0f}, false}, // Mid-air Mega Canyon Gap!
        {"letter_T", "T", CollectibleType::SkateLetter, { 125.0f, 7.6f, 105.0f}, false}, // Dockyard container top
        {"letter_E", "E", CollectibleType::SkateLetter, {  22.0f, 3.8f, -148.0f}, false}, // Street League Funbox
        {"tape_1",   "GOLDEN TAPE", CollectibleType::GoldenTape, {  0.0f, 3.2f,  12.0f}, false}, // Plaza Fountain
        {"tape_2",   "GOLDEN TAPE", CollectibleType::GoldenTape, {-135.0f, 8.5f, 52.0f}, false}, // Hill Bomb Quarter Lip
        {"tape_3",   "GOLDEN TAPE", CollectibleType::GoldenTape, {-96.0f, 4.2f, -14.0f}, false}  // Venice Volcano Peak
    };

    // Build accelerated SAH Spatial BVH over all world collision triangles
    wb.world.bvh.build();

    return std::move(wb.world);
}

} // namespace WorldGenerator
} // namespace apex
