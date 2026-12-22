#include "scene/mesh.h"

#include <cstddef>

#include <glm/gtc/constants.hpp>

namespace scene {

void Model::destroy() {
    for (auto& p : primitives) {
        glDeleteBuffers(1, &p.vbo);
        glDeleteBuffers(1, &p.ebo);
        glDeleteVertexArrays(1, &p.vao);
    }
    if (!textures.empty()) glDeleteTextures(GLsizei(textures.size()), textures.data());
    primitives.clear();
    textures.clear();
    triangleCount = 0;
}

Primitive uploadPrimitive(const std::vector<Vertex>& verts, const std::vector<uint32_t>& indices) {
    Primitive p;
    glGenVertexArrays(1, &p.vao);
    glGenBuffers(1, &p.vbo);
    glGenBuffers(1, &p.ebo);
    glBindVertexArray(p.vao);
    glBindBuffer(GL_ARRAY_BUFFER, p.vbo);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(verts.size() * sizeof(Vertex)), verts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, p.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(indices.size() * sizeof(uint32_t)), indices.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, position));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, uv));
    glBindVertexArray(0);
    p.indexCount = GLsizei(indices.size());
    return p;
}

namespace {

Model finish(const char* name, const std::vector<Vertex>& v, const std::vector<uint32_t>& idx) {
    Model m;
    m.name = name;
    m.primitives.push_back(uploadPrimitive(v, idx));
    m.boundsMin = glm::vec3(1e30f);
    m.boundsMax = glm::vec3(-1e30f);
    for (const auto& vert : v) {
        m.boundsMin = glm::min(m.boundsMin, vert.position);
        m.boundsMax = glm::max(m.boundsMax, vert.position);
    }
    m.triangleCount = idx.size() / 3;
    return m;
}

// Indices for a (cols+1) x (rows+1) vertex grid.
void gridIndices(int cols, int rows, std::vector<uint32_t>& idx) {
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c) {
            uint32_t a = uint32_t(r * (cols + 1) + c), b = a + uint32_t(cols + 1);
            idx.insert(idx.end(), {a, a + 1, b, a + 1, b + 1, b});  // counter-clockwise from outside
        }
}

}  // namespace

Model makeSphere(int segments, int rings) {
    std::vector<Vertex> v;
    std::vector<uint32_t> idx;
    for (int r = 0; r <= rings; ++r) {
        float phi = glm::pi<float>() * float(r) / float(rings);
        for (int s = 0; s <= segments; ++s) {
            float theta = glm::two_pi<float>() * float(s) / float(segments);
            glm::vec3 n(std::sin(phi) * std::cos(theta), std::cos(phi), std::sin(phi) * std::sin(theta));
            v.push_back({n, n, {float(s) / float(segments), float(r) / float(rings)}});
        }
    }
    gridIndices(segments, rings, idx);
    return finish("Sphere", v, idx);
}

Model makeTorus(float major, float minor, int segments, int sides) {
    std::vector<Vertex> v;
    std::vector<uint32_t> idx;
    for (int s = 0; s <= segments; ++s) {
        float u = glm::two_pi<float>() * float(s) / float(segments);
        glm::vec3 ring(std::cos(u), 0.0f, std::sin(u));
        for (int t = 0; t <= sides; ++t) {
            float w = glm::two_pi<float>() * float(t) / float(sides);
            glm::vec3 n = std::cos(w) * ring + glm::vec3(0.0f, std::sin(w), 0.0f);
            v.push_back({ring * major + n * minor, n, {float(s) / float(segments), float(t) / float(sides)}});
        }
    }
    gridIndices(sides, segments, idx);
    return finish("Torus", v, idx);
}

Model makeCube() {
    std::vector<Vertex> v;
    std::vector<uint32_t> idx;
    const glm::vec3 normals[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    for (const auto& n : normals) {
        glm::vec3 up = std::abs(n.y) > 0.5f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
        glm::vec3 right = glm::cross(up, n);
        uint32_t base = uint32_t(v.size());
        const glm::vec2 corners[4] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
        for (const auto& c : corners)
            v.push_back({n + right * c.x + up * c.y, n, c * 0.5f + 0.5f});
        idx.insert(idx.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    }
    return finish("Cube", v, idx);
}

}  // namespace scene
