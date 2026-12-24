#include "render/MeshBuilder.hpp"
#include "core/MathUtils.hpp"
#include <glm/gtc/matrix_inverse.hpp>
#include <cmath>

namespace apex {

void MeshData::append(const MeshData& other, const glm::mat4& transform) {
    uint32_t baseIdx = static_cast<uint32_t>(vertices.size());
    vertices.reserve(vertices.size() + other.vertices.size());

    bool isIdentity = (transform == glm::mat4(1.0f));
    if (isIdentity) {
        vertices.insert(vertices.end(), other.vertices.begin(), other.vertices.end());
    } else {
        glm::mat3 normalMat = glm::mat3(glm::inverseTranspose(transform));
        glm::mat3 rotMat = glm::mat3(transform);
        for (const auto& v : other.vertices) {
            Vertex out = v;
            out.position = glm::vec3(transform * glm::vec4(v.position, 1.0f));
            out.normal = safeNormalize(normalMat * v.normal);
            glm::vec3 t = safeNormalize(rotMat * glm::vec3(v.tangent), glm::vec3(1.0f, 0.0f, 0.0f));
            out.tangent = glm::vec4(t, v.tangent.w);
            vertices.push_back(out);
        }
    }
    indices.reserve(indices.size() + other.indices.size());
    for (uint32_t idx : other.indices) {
        indices.push_back(baseIdx + idx);
    }
}

void MeshData::computeTangents() {
    std::vector<glm::vec3> tan1(vertices.size(), glm::vec3(0.0f));
    std::vector<glm::vec3> tan2(vertices.size(), glm::vec3(0.0f));

    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        uint32_t i0 = indices[i];
        uint32_t i1 = indices[i + 1];
        uint32_t i2 = indices[i + 2];
        if (i0 >= vertices.size() || i1 >= vertices.size() || i2 >= vertices.size()) continue;

        const glm::vec3& p0 = vertices[i0].position;
        const glm::vec3& p1 = vertices[i1].position;
        const glm::vec3& p2 = vertices[i2].position;
        const glm::vec2& w0 = vertices[i0].uv;
        const glm::vec2& w1 = vertices[i1].uv;
        const glm::vec2& w2 = vertices[i2].uv;

        glm::vec3 e1 = p1 - p0;
        glm::vec3 e2 = p2 - p0;
        float x1 = w1.x - w0.x, x2 = w2.x - w0.x;
        float y1 = w1.y - w0.y, y2 = w2.y - w0.y;
        float denom = x1 * y2 - x2 * y1;
        if (std::abs(denom) < 1e-8f) continue;
        float r = 1.0f / denom;
        glm::vec3 sdir = (e1 * y2 - e2 * y1) * r;
        glm::vec3 tdir = (e2 * x1 - e1 * x2) * r;

        tan1[i0] += sdir; tan1[i1] += sdir; tan1[i2] += sdir;
        tan2[i0] += tdir; tan2[i1] += tdir; tan2[i2] += tdir;
    }

    for (size_t i = 0; i < vertices.size(); ++i) {
        const glm::vec3& n = vertices[i].normal;
        const glm::vec3& t = tan1[i];
        glm::vec3 ortho = t - n * glm::dot(n, t);
        if (glm::dot(ortho, ortho) < 1e-8f) {
            glm::vec3 up = (std::abs(n.y) < 0.9f) ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
            ortho = safeNormalize(glm::cross(up, n), glm::vec3(1.0f, 0.0f, 0.0f));
            vertices[i].tangent = glm::vec4(ortho, 1.0f);
        } else {
            ortho = glm::normalize(ortho);
            float w = (glm::dot(glm::cross(n, t), tan2[i]) < 0.0f) ? -1.0f : 1.0f;
            vertices[i].tangent = glm::vec4(ortho, w);
        }
    }
}

namespace MeshBuilder {

static void pushQuad(MeshData& m, const glm::vec3& p0, const glm::vec3& p1, const glm::vec3& p2, const glm::vec3& p3,
                     const glm::vec3& n, const glm::vec2& uv0, const glm::vec2& uv1, const glm::vec2& uv2, const glm::vec2& uv3,
                     const glm::vec3& color) {
    uint32_t base = static_cast<uint32_t>(m.vertices.size());
    m.vertices.push_back({p0, n, uv0, glm::vec4(1, 0, 0, 1), color});
    m.vertices.push_back({p1, n, uv1, glm::vec4(1, 0, 0, 1), color});
    m.vertices.push_back({p2, n, uv2, glm::vec4(1, 0, 0, 1), color});
    m.vertices.push_back({p3, n, uv3, glm::vec4(1, 0, 0, 1), color});
    m.indices.push_back(base + 0); m.indices.push_back(base + 1); m.indices.push_back(base + 2);
    m.indices.push_back(base + 0); m.indices.push_back(base + 2); m.indices.push_back(base + 3);
}

MeshData createBox(const glm::vec3& size, const glm::vec3& color, float uvScale) {
    MeshData m;
    glm::vec3 h = size * 0.5f;
    float ux = size.x * uvScale;
    float uy = size.y * uvScale;
    float uz = size.z * uvScale;

    // +Z front
    pushQuad(m, {-h.x, -h.y, h.z}, {h.x, -h.y, h.z}, {h.x, h.y, h.z}, {-h.x, h.y, h.z},
             {0, 0, 1}, {0, 0}, {ux, 0}, {ux, uy}, {0, uy}, color);
    // -Z back
    pushQuad(m, {h.x, -h.y, -h.z}, {-h.x, -h.y, -h.z}, {-h.x, h.y, -h.z}, {h.x, h.y, -h.z},
             {0, 0, -1}, {0, 0}, {ux, 0}, {ux, uy}, {0, uy}, color);
    // +X right
    pushQuad(m, {h.x, -h.y, h.z}, {h.x, -h.y, -h.z}, {h.x, h.y, -h.z}, {h.x, h.y, h.z},
             {1, 0, 0}, {0, 0}, {uz, 0}, {uz, uy}, {0, uy}, color);
    // -X left
    pushQuad(m, {-h.x, -h.y, -h.z}, {-h.x, -h.y, h.z}, {-h.x, h.y, h.z}, {-h.x, h.y, -h.z},
             {-1, 0, 0}, {0, 0}, {uz, 0}, {uz, uy}, {0, uy}, color);
    // +Y top
    pushQuad(m, {-h.x, h.y, h.z}, {h.x, h.y, h.z}, {h.x, h.y, -h.z}, {-h.x, h.y, -h.z},
             {0, 1, 0}, {0, 0}, {ux, 0}, {ux, uz}, {0, uz}, color);
    // -Y bottom
    pushQuad(m, {-h.x, -h.y, -h.z}, {h.x, -h.y, -h.z}, {h.x, -h.y, h.z}, {-h.x, -h.y, h.z},
             {0, -1, 0}, {0, 0}, {ux, 0}, {ux, uz}, {0, uz}, color);

    m.computeTangents();
    return m;
}

MeshData createCylinder(float radiusBottom, float radiusTop, float height, int segments, const glm::vec3& color) {
    MeshData m;
    segments = std::max(segments, 3);
    float halfH = height * 0.5f;

    for (int i = 0; i <= segments; ++i) {
        float u = static_cast<float>(i) / static_cast<float>(segments);
        float a = u * TWO_PI;
        float ca = std::cos(a);
        float sa = std::sin(a);
        glm::vec3 n = safeNormalize(glm::vec3(ca, (radiusBottom - radiusTop) / std::max(height, 0.001f), sa));

        m.vertices.push_back({{ca * radiusBottom, -halfH, sa * radiusBottom}, n, {u, 0.0f}, {1, 0, 0, 1}, color});
        m.vertices.push_back({{ca * radiusTop, halfH, sa * radiusTop}, n, {u, 1.0f}, {1, 0, 0, 1}, color});
    }
    for (int i = 0; i < segments; ++i) {
        uint32_t i0 = i * 2;
        m.indices.push_back(i0); m.indices.push_back(i0 + 1); m.indices.push_back(i0 + 3);
        m.indices.push_back(i0); m.indices.push_back(i0 + 3); m.indices.push_back(i0 + 2);
    }

    // Top cap
    if (radiusTop > 1e-4f) {
        uint32_t centerIdx = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({{0, halfH, 0}, {0, 1, 0}, {0.5f, 0.5f}, {1, 0, 0, 1}, color});
        for (int i = 0; i <= segments; ++i) {
            float a = (static_cast<float>(i) / static_cast<float>(segments)) * TWO_PI;
            float ca = std::cos(a), sa = std::sin(a);
            m.vertices.push_back({{ca * radiusTop, halfH, sa * radiusTop}, {0, 1, 0}, {ca * 0.5f + 0.5f, sa * 0.5f + 0.5f}, {1, 0, 0, 1}, color});
        }
        for (int i = 0; i < segments; ++i) {
            m.indices.push_back(centerIdx);
            m.indices.push_back(centerIdx + 1 + i + 1);
            m.indices.push_back(centerIdx + 1 + i);
        }
    }

    // Bottom cap
    if (radiusBottom > 1e-4f) {
        uint32_t centerIdx = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({{0, -halfH, 0}, {0, -1, 0}, {0.5f, 0.5f}, {1, 0, 0, 1}, color});
        for (int i = 0; i <= segments; ++i) {
            float a = (static_cast<float>(i) / static_cast<float>(segments)) * TWO_PI;
            float ca = std::cos(a), sa = std::sin(a);
            m.vertices.push_back({{ca * radiusBottom, -halfH, sa * radiusBottom}, {0, -1, 0}, {ca * 0.5f + 0.5f, sa * 0.5f + 0.5f}, {1, 0, 0, 1}, color});
        }
        for (int i = 0; i < segments; ++i) {
            m.indices.push_back(centerIdx);
            m.indices.push_back(centerIdx + 1 + i);
            m.indices.push_back(centerIdx + 1 + i + 1);
        }
    }

    m.computeTangents();
    return m;
}

MeshData createSphere(float radius, int stacks, int slices, const glm::vec3& color) {
    MeshData m;
    stacks = std::max(stacks, 2);
    slices = std::max(slices, 3);
    for (int i = 0; i <= stacks; ++i) {
        float v = static_cast<float>(i) / static_cast<float>(stacks);
        float phi = v * PI;
        float sp = std::sin(phi), cp = std::cos(phi);
        for (int j = 0; j <= slices; ++j) {
            float u = static_cast<float>(j) / static_cast<float>(slices);
            float theta = u * TWO_PI;
            glm::vec3 n(sp * std::cos(theta), cp, sp * std::sin(theta));
            m.vertices.push_back({n * radius, n, {u, v}, {1, 0, 0, 1}, color});
        }
    }
    int stride = slices + 1;
    for (int i = 0; i < stacks; ++i) {
        for (int j = 0; j < slices; ++j) {
            uint32_t a = i * stride + j;
            uint32_t b = (i + 1) * stride + j;
            m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(a + 1);
            m.indices.push_back(a + 1); m.indices.push_back(b); m.indices.push_back(b + 1);
        }
    }
    m.computeTangents();
    return m;
}

MeshData createCapsule(float radius, float height, int segments, const glm::vec3& color) {
    MeshData m;
    segments = std::max(segments, 4);
    float cylH = std::max(0.01f, height - 2.0f * radius);
    int hemiStacks = 6;
    float halfCyl = cylH * 0.5f;

    auto addRing = [&](float y, float r, float ny, float nr, float vCoord) {
        for (int j = 0; j <= segments; ++j) {
            float u = static_cast<float>(j) / static_cast<float>(segments);
            float a = u * TWO_PI;
            float ca = std::cos(a), sa = std::sin(a);
            glm::vec3 n = safeNormalize(glm::vec3(ca * nr, ny, sa * nr));
            m.vertices.push_back({{ca * r, y, sa * r}, n, {u, vCoord}, {1, 0, 0, 1}, color});
        }
    };

    int ringCount = 0;
    // Top hemisphere
    for (int i = 0; i <= hemiStacks; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(hemiStacks);
        float phi = t * HALF_PI;
        addRing(halfCyl + std::cos(phi) * radius, std::sin(phi) * radius, std::cos(phi), std::sin(phi), t * 0.3f);
        ringCount++;
    }
    // Bottom hemisphere
    for (int i = 0; i <= hemiStacks; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(hemiStacks);
        float phi = HALF_PI + t * HALF_PI;
        addRing(-halfCyl + std::cos(phi) * radius, std::sin(phi) * radius, std::cos(phi), std::sin(phi), 0.7f + t * 0.3f);
        ringCount++;
    }

    int stride = segments + 1;
    for (int r = 0; r < ringCount - 1; ++r) {
        for (int j = 0; j < segments; ++j) {
            uint32_t a = r * stride + j;
            uint32_t b = (r + 1) * stride + j;
            m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(a + 1);
            m.indices.push_back(a + 1); m.indices.push_back(b); m.indices.push_back(b + 1);
        }
    }
    m.computeTangents();
    return m;
}

MeshData createQuarterPipe(float width, float height, float depth, int curveSegments, float deckDepth, const glm::vec3& color) {
    MeshData m;
    curveSegments = std::max(curveSegments, 2);
    float hw = width * 0.5f;
    float uvScale = 0.25f;

    // Curved transition profile from (z = +depth, y = 0) smoothly curving up to (z = 0, y = height)
    std::vector<glm::vec2> profile; // (z, y)
    std::vector<glm::vec2> normals; // (nz, ny)
    for (int i = 0; i <= curveSegments; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(curveSegments);
        float angle = t * HALF_PI; // 0 at bottom, PI/2 at lip
        float z = depth * (1.0f - std::sin(angle));
        float y = height * (1.0f - std::cos(angle));
        // Tangent along curve: dz = -depth*cos(a), dy = height*sin(a)
        glm::vec2 n = glm::normalize(glm::vec2(height * std::sin(angle), depth * std::cos(angle)));
        profile.push_back({z, y});
        normals.push_back(n);
    }

    // Riding surface
    float arcLen = 0.0f;
    for (int i = 0; i < curveSegments; ++i) {
        float segLen = glm::length(profile[i + 1] - profile[i]);
        glm::vec3 p0(-hw, profile[i].y, profile[i].x);
        glm::vec3 p1(hw, profile[i].y, profile[i].x);
        glm::vec3 p2(hw, profile[i + 1].y, profile[i + 1].x);
        glm::vec3 p3(-hw, profile[i + 1].y, profile[i + 1].x);

        glm::vec3 n0(0.0f, normals[i].y, normals[i].x);
        glm::vec3 n1(0.0f, normals[i + 1].y, normals[i + 1].x);

        uint32_t base = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({p0, n0, {0, arcLen * uvScale}, {1, 0, 0, 1}, color});
        m.vertices.push_back({p1, n0, {width * uvScale, arcLen * uvScale}, {1, 0, 0, 1}, color});
        m.vertices.push_back({p2, n1, {width * uvScale, (arcLen + segLen) * uvScale}, {1, 0, 0, 1}, color});
        m.vertices.push_back({p3, n1, {0, (arcLen + segLen) * uvScale}, {1, 0, 0, 1}, color});
        m.indices.push_back(base + 0); m.indices.push_back(base + 1); m.indices.push_back(base + 2);
        m.indices.push_back(base + 0); m.indices.push_back(base + 2); m.indices.push_back(base + 3);
        arcLen += segLen;
    }

    // Top deck
    pushQuad(m, {-hw, height, 0}, {hw, height, 0}, {hw, height, -deckDepth}, {-hw, height, -deckDepth},
             {0, 1, 0}, {0, 0}, {width * uvScale, 0}, {width * uvScale, deckDepth * uvScale}, {0, deckDepth * uvScale}, color);

    // Back wall
    pushQuad(m, {hw, 0, -deckDepth}, {-hw, 0, -deckDepth}, {-hw, height, -deckDepth}, {hw, height, -deckDepth},
             {0, 0, -1}, {0, 0}, {width * uvScale, 0}, {width * uvScale, height * uvScale}, {0, height * uvScale}, color);

    // Side walls (right +X and left -X) with world-scaled UVs
    for (int i = 0; i < curveSegments; ++i) {
        float u0 = profile[i].x * uvScale;
        float u1 = profile[i + 1].x * uvScale;
        float v0 = profile[i].y * uvScale;
        float v1 = profile[i + 1].y * uvScale;
        // Right side (+X)
        pushQuad(m, {hw, 0, profile[i].x}, {hw, 0, profile[i + 1].x}, {hw, profile[i + 1].y, profile[i + 1].x}, {hw, profile[i].y, profile[i].x},
                 {1, 0, 0}, {u0, 0}, {u1, 0}, {u1, v1}, {u0, v0}, color);
        // Left side (-X)
        pushQuad(m, {-hw, 0, profile[i + 1].x}, {-hw, 0, profile[i].x}, {-hw, profile[i].y, profile[i].x}, {-hw, profile[i + 1].y, profile[i + 1].x},
                 {-1, 0, 0}, {u1, 0}, {u0, 0}, {u0, v0}, {u1, v1}, color);
    }
    // Side walls under top deck
    pushQuad(m, {hw, 0, 0}, {hw, 0, -deckDepth}, {hw, height, -deckDepth}, {hw, height, 0},
             {1, 0, 0}, {0, 0}, {deckDepth * uvScale, 0}, {deckDepth * uvScale, height * uvScale}, {0, height * uvScale}, color);
    pushQuad(m, {-hw, 0, -deckDepth}, {-hw, 0, 0}, {-hw, height, 0}, {-hw, height, -deckDepth},
             {-1, 0, 0}, {0, 0}, {deckDepth * uvScale, 0}, {deckDepth * uvScale, height * uvScale}, {0, height * uvScale}, color);

    m.computeTangents();
    return m;
}

MeshData createRamp(float width, float height, float depth, const glm::vec3& color) {
    MeshData m;
    float hw = width * 0.5f;
    float hd = depth * 0.5f;
    float uvScale = 0.25f;

    glm::vec3 slopeN = safeNormalize(glm::vec3(0.0f, depth, height));
    float slopeLen = std::hypot(depth, height);

    // Sloped top
    pushQuad(m, {-hw, 0, hd}, {hw, 0, hd}, {hw, height, -hd}, {-hw, height, -hd},
             slopeN, {0, 0}, {width * uvScale, 0}, {width * uvScale, slopeLen * uvScale}, {0, slopeLen * uvScale}, color);
    // Back vertical face
    pushQuad(m, {hw, 0, -hd}, {-hw, 0, -hd}, {-hw, height, -hd}, {hw, height, -hd},
             {0, 0, -1}, {0, 0}, {width * uvScale, 0}, {width * uvScale, height * uvScale}, {0, height * uvScale}, color);

    // Right triangle
    uint32_t base = static_cast<uint32_t>(m.vertices.size());
    m.vertices.push_back({{hw, 0, hd}, {1, 0, 0}, {0, 0}, {0, 0, -1, 1}, color});
    m.vertices.push_back({{hw, 0, -hd}, {1, 0, 0}, {depth * uvScale, 0}, {0, 0, -1, 1}, color});
    m.vertices.push_back({{hw, height, -hd}, {1, 0, 0}, {depth * uvScale, height * uvScale}, {0, 0, -1, 1}, color});
    m.indices.push_back(base); m.indices.push_back(base + 1); m.indices.push_back(base + 2);

    // Left triangle
    base = static_cast<uint32_t>(m.vertices.size());
    m.vertices.push_back({{-hw, 0, -hd}, {-1, 0, 0}, {0, 0}, {0, 0, 1, 1}, color});
    m.vertices.push_back({{-hw, 0, hd}, {-1, 0, 0}, {depth * uvScale, 0}, {0, 0, 1, 1}, color});
    m.vertices.push_back({{-hw, height, -hd}, {-1, 0, 0}, {0, height * uvScale}, {0, 0, 1, 1}, color});
    m.indices.push_back(base); m.indices.push_back(base + 1); m.indices.push_back(base + 2);

    m.computeTangents();
    return m;
}

MeshData createBowl(float radiusX, float radiusZ, float depth, float lipRadius, int radialSegs, int profileSegs, const glm::vec3& color) {
    MeshData m;
    radialSegs = std::max(radialSegs, 6);
    profileSegs = std::max(profileSegs, 2);
    float uvScale = 0.2f;
    float flatRX = std::max(1.0f, radiusX - lipRadius);
    float flatRZ = std::max(1.0f, radiusZ - lipRadius);

    // Profile from flat bottom edge -> curved wall -> lip -> outer deck apron
    std::vector<std::vector<Vertex>> rings;
    auto addRing = [&](float rScaleX, float rScaleZ, float y, float nRad, float nY, float vCoord) {
        std::vector<Vertex> ring;
        for (int j = 0; j <= radialSegs; ++j) {
            float u = static_cast<float>(j) / static_cast<float>(radialSegs);
            float a = u * TWO_PI;
            float ca = std::cos(a), sa = std::sin(a);
            glm::vec3 pos(ca * rScaleX, y, sa * rScaleZ);
            // Inward-pointing normal
            glm::vec3 n = safeNormalize(glm::vec3(-ca * nRad, nY, -sa * nRad));
            ring.push_back({pos, n, {u * radiusX * 0.8f, vCoord * uvScale}, {1, 0, 0, 1}, color});
        }
        rings.push_back(std::move(ring));
    };

    // Center point ring (collapsed)
    addRing(0.01f, 0.01f, -depth, 0.0f, 1.0f, 0.0f);
    // Flat bottom edge
    addRing(flatRX, flatRZ, -depth, 0.0f, 1.0f, flatRX);

    // Curved transition up to y=0
    for (int i = 1; i <= profileSegs; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(profileSegs);
        float a = t * HALF_PI;
        float rx = flatRX + std::sin(a) * lipRadius;
        float rz = flatRZ + std::sin(a) * lipRadius;
        float y = -depth + (1.0f - std::cos(a)) * depth;
        float nRad = std::sin(a) * (depth / std::max(lipRadius, 0.1f));
        float nY = std::cos(a);
        addRing(rx, rz, y, nRad, nY, flatRX + t * lipRadius * 1.57f);
    }

    // Outer deck rim apron (flat at y=0.02)
    addRing(radiusX + 3.0f, radiusZ + 3.0f, 0.02f, 0.0f, 1.0f, flatRX + lipRadius * 1.57f + 3.0f);

    int stride = radialSegs + 1;
    for (const auto& ring : rings) {
        for (const auto& v : ring) m.vertices.push_back(v);
    }
    for (size_t r = 0; r + 1 < rings.size(); ++r) {
        for (int j = 0; j < radialSegs; ++j) {
            uint32_t a = static_cast<uint32_t>(r * stride + j);
            uint32_t b = static_cast<uint32_t>((r + 1) * stride + j);
            // Winding so normals face upward/inward
            m.indices.push_back(a); m.indices.push_back(a + 1); m.indices.push_back(b);
            m.indices.push_back(a + 1); m.indices.push_back(b + 1); m.indices.push_back(b);
        }
    }

    m.computeTangents();
    return m;
}

MeshData createStairs(float width, float totalHeight, float totalDepth, int numSteps, const glm::vec3& color) {
    MeshData m;
    numSteps = std::max(1, numSteps);
    float stepH = totalHeight / static_cast<float>(numSteps);
    float stepD = totalDepth / static_cast<float>(numSteps);
    float startZ = totalDepth * 0.5f;

    for (int i = 0; i < numSteps; ++i) {
        float h = stepH * static_cast<float>(i + 1);
        float zCenter = startZ - stepD * (static_cast<float>(i) + 0.5f);
        MeshData step = createBox({width, h, stepD}, color, 0.35f);
        glm::mat4 xf = glm::translate(glm::mat4(1.0f), {0.0f, h * 0.5f, zCenter});
        m.append(step, xf);
    }
    return m;
}

MeshData createTubeRail(const std::vector<glm::vec3>& points, float radius, bool addPosts, float groundY, const glm::vec3& color) {
    MeshData m;
    if (points.size() < 2) return m;

    const int segs = 10;
    for (size_t i = 0; i + 1 < points.size(); ++i) {
        glm::vec3 a = points[i];
        glm::vec3 b = points[i + 1];
        glm::vec3 diff = b - a;
        float len = glm::length(diff);
        if (len < 1e-4f) continue;

        glm::vec3 dir = diff / len;
        glm::vec3 up = (std::abs(dir.y) < 0.95f) ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0);
        glm::vec3 right = safeNormalize(glm::cross(dir, up));
        glm::vec3 orthoUp = safeNormalize(glm::cross(right, dir));

        uint32_t base = static_cast<uint32_t>(m.vertices.size());
        for (int s = 0; s <= segs; ++s) {
            float u = static_cast<float>(s) / static_cast<float>(segs);
            float ang = u * TWO_PI;
            glm::vec3 n = right * std::cos(ang) + orthoUp * std::sin(ang);
            m.vertices.push_back({a + n * radius, n, {u, 0.0f}, {1, 0, 0, 1}, color});
            m.vertices.push_back({b + n * radius, n, {u, len}, {1, 0, 0, 1}, color});
        }
        for (int s = 0; s < segs; ++s) {
            uint32_t i0 = base + s * 2;
            m.indices.push_back(i0); m.indices.push_back(i0 + 1); m.indices.push_back(i0 + 3);
            m.indices.push_back(i0); m.indices.push_back(i0 + 3); m.indices.push_back(i0 + 2);
        }
    }

    if (addPosts) {
        for (size_t i = 0; i < points.size(); ++i) {
            float postH = points[i].y - groundY;
            if (postH > 0.08f) {
                MeshData post = createCylinder(radius * 0.78f, radius * 0.78f, postH, 8, color * 0.9f);
                glm::mat4 xf = glm::translate(glm::mat4(1.0f), {points[i].x, groundY + postH * 0.5f, points[i].z});
                m.append(post, xf);
            }
        }
    }

    m.computeTangents();
    return m;
}

MeshData createSkateDeck(float length, float width, float thickness) {
    MeshData m;
    const int lenSegs = 18;
    const int widSegs = 6;
    float halfL = length * 0.5f;
    float halfW = width * 0.5f;
    float halfT = thickness * 0.5f;

    auto evalDeck = [&](float u, float v, bool top) -> glm::vec3 {
        // u in [-1, 1] along Z (tail to nose), v in [-1, 1] across X
        float z = u * halfL;
        // Rounded nose & tail taper
        float absU = std::abs(u);
        float widthFactor = 1.0f;
        if (absU > 0.68f) {
            float t = (absU - 0.68f) / 0.32f;
            widthFactor = std::sqrt(std::max(0.02f, 1.0f - t * t));
        }
        float x = v * halfW * widthFactor;

        // Concave across width
        float concave = (v * v) * 0.011f * (1.0f - smoothstepf(0.65f, 0.95f, absU));
        // Nose & tail kick upward
        float kick = 0.0f;
        if (absU > 0.62f) {
            float kt = (absU - 0.62f) / 0.38f;
            kick = kt * kt * 0.052f;
        }
        float y = concave + kick + (top ? halfT : -halfT);
        return {x, y, z};
    };

    // Top surface (grip tape) and bottom surface (deck graphic) with smooth normals
    int stride = widSegs + 1;
    uint32_t topBase = 0;
    uint32_t botBase = 0;
    const float eps = 0.02f;

    for (int side = 0; side < 2; ++side) {
        bool top = (side == 0);
        uint32_t base = static_cast<uint32_t>(m.vertices.size());
        if (top) topBase = base; else botBase = base;
        glm::vec3 col = top ? glm::vec3(0.11f, 0.11f, 0.12f) : glm::vec3(1.0f, 1.0f, 1.0f);

        for (int i = 0; i <= lenSegs; ++i) {
            float iu = static_cast<float>(i) / static_cast<float>(lenSegs);
            float u = iu * 2.0f - 1.0f;
            for (int j = 0; j <= widSegs; ++j) {
                float jv = static_cast<float>(j) / static_cast<float>(widSegs);
                float v = jv * 2.0f - 1.0f;
                glm::vec3 p = evalDeck(u, v, top);
                glm::vec3 du = evalDeck(clampf(u + eps, -1.0f, 1.0f), v, top) - evalDeck(clampf(u - eps, -1.0f, 1.0f), v, top);
                glm::vec3 dv = evalDeck(u, clampf(v + eps, -1.0f, 1.0f), top) - evalDeck(u, clampf(v - eps, -1.0f, 1.0f), top);
                glm::vec3 n = safeNormalize(glm::cross(du, dv), glm::vec3(0, 1, 0));
                if (top && n.y < 0.0f) n = -n;
                if (!top && n.y > 0.0f) n = -n;
                m.vertices.push_back({p, n, {jv, iu}, {1, 0, 0, 1}, col});
            }
        }
        for (int i = 0; i < lenSegs; ++i) {
            for (int j = 0; j < widSegs; ++j) {
                uint32_t a = base + i * stride + j;
                uint32_t b = base + (i + 1) * stride + j;
                if (top) {
                    m.indices.push_back(a); m.indices.push_back(a + 1); m.indices.push_back(b);
                    m.indices.push_back(a + 1); m.indices.push_back(b + 1); m.indices.push_back(b);
                } else {
                    m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(a + 1);
                    m.indices.push_back(a + 1); m.indices.push_back(b); m.indices.push_back(b + 1);
                }
            }
        }
    }

    // Stitch 3D maple-ply perimeter rail edge between top and bottom surfaces!
    const glm::vec3 plyColor(0.80f, 0.64f, 0.42f);
    auto stitchEdge = [&](uint32_t t0, uint32_t t1, uint32_t b0, uint32_t b1, const glm::vec3& edgeN) {
        pushQuad(m, m.vertices[b0].position, m.vertices[b1].position, m.vertices[t1].position, m.vertices[t0].position,
                 edgeN, {0, 0}, {1, 0}, {1, 1}, {0, 1}, plyColor);
    };
    for (int i = 0; i < lenSegs; ++i) {
        // Left edge (j = 0)
        stitchEdge(topBase + i * stride, topBase + (i + 1) * stride,
                   botBase + i * stride, botBase + (i + 1) * stride, {-1, 0, 0});
        // Right edge (j = widSegs)
        stitchEdge(topBase + (i + 1) * stride + widSegs, topBase + i * stride + widSegs,
                   botBase + (i + 1) * stride + widSegs, botBase + i * stride + widSegs, {1, 0, 0});
    }
    for (int j = 0; j < widSegs; ++j) {
        // Tail edge (i = 0)
        stitchEdge(topBase + j + 1, topBase + j, botBase + j + 1, botBase + j, {0, 0, -1});
        // Nose edge (i = lenSegs)
        stitchEdge(topBase + lenSegs * stride + j, topBase + lenSegs * stride + j + 1,
                   botBase + lenSegs * stride + j, botBase + lenSegs * stride + j + 1, {0, 0, 1});
    }

    m.computeTangents();
    return m;
}

MeshData createGroundPlane(float sizeX, float sizeZ, float uvTileSize, const glm::vec3& color) {
    MeshData m;
    float hx = sizeX * 0.5f;
    float hz = sizeZ * 0.5f;
    float ux = sizeX / uvTileSize;
    float uz = sizeZ / uvTileSize;
    pushQuad(m, {-hx, 0, hz}, {hx, 0, hz}, {hx, 0, -hz}, {-hx, 0, -hz},
             {0, 1, 0}, {0, 0}, {ux, 0}, {ux, uz}, {0, uz}, color);
    m.computeTangents();
    return m;
}

MeshData createVolcano(float baseWidth, float baseDepth, float topWidth, float topDepth, float height, const glm::vec3& color) {
    MeshData m;
    float bw = baseWidth * 0.5f, bd = baseDepth * 0.5f;
    float tw = topWidth * 0.5f, td = topDepth * 0.5f;
    float uvScale = 0.25f;

    glm::vec3 b0(-bw, 0,  bd), b1( bw, 0,  bd), b2( bw, 0, -bd), b3(-bw, 0, -bd);
    glm::vec3 t0(-tw, height,  td), t1( tw, height,  td), t2( tw, height, -td), t3(-tw, height, -td);

    // Top flat deck
    pushQuad(m, t0, t1, t2, t3, {0, 1, 0}, {0, 0}, {topWidth * uvScale, 0}, {topWidth * uvScale, topDepth * uvScale}, {0, topDepth * uvScale}, color);

    // 4 sloped banks
    auto addSlope = [&](const glm::vec3& p0, const glm::vec3& p1, const glm::vec3& p2, const glm::vec3& p3) {
        glm::vec3 n = safeNormalize(glm::cross(p1 - p0, p3 - p0));
        float w = glm::length(p1 - p0) * uvScale;
        float h = glm::length(p3 - p0) * uvScale;
        pushQuad(m, p0, p1, p2, p3, n, {0, 0}, {w, 0}, {w, h}, {0, h}, color);
    };
    addSlope(b0, b1, t1, t0); // +Z
    addSlope(b1, b2, t2, t1); // +X
    addSlope(b2, b3, t3, t2); // -Z
    addSlope(b3, b0, t0, t3); // -X

    m.computeTangents();
    return m;
}

MeshData createDiamond(float radius, float height, const glm::vec3& color) {
    MeshData m;
    float hh = height * 0.5f;
    glm::vec3 top(0, hh, 0);
    glm::vec3 bot(0, -hh, 0);
    glm::vec3 eq[4] = {{radius, 0, 0}, {0, 0, radius}, {-radius, 0, 0}, {0, 0, -radius}};

    auto pushTri = [&](const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) {
        glm::vec3 n = safeNormalize(glm::cross(b - a, c - a));
        uint32_t base = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({a, n, {0.5f, 1.0f}, {1, 0, 0, 1}, color});
        m.vertices.push_back({b, n, {0.0f, 0.0f}, {1, 0, 0, 1}, color});
        m.vertices.push_back({c, n, {1.0f, 0.0f}, {1, 0, 0, 1}, color});
        m.indices.push_back(base);
        m.indices.push_back(base + 1);
        m.indices.push_back(base + 2);
    };

    for (int i = 0; i < 4; ++i) {
        int next = (i + 1) % 4;
        pushTri(top, eq[next], eq[i]);
        pushTri(bot, eq[i], eq[next]);
    }
    m.computeTangents();
    return m;
}

} // namespace MeshBuilder

} // namespace apex
