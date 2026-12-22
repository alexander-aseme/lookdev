#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "render/gl.h"

namespace scene {

struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 uv;
};

// One draw call: a GPU vertex/index buffer plus its material and node transform.
struct Primitive {
    GLuint vao = 0, vbo = 0, ebo = 0;
    GLsizei indexCount = 0;
    glm::mat4 transform{1.0f};      // node's world transform inside the model
    glm::vec4 baseColor{1.0f};      // glTF baseColorFactor (linear)
    GLuint baseColorTexture = 0;    // 0 = none
    float metallic = 0.0f;          // glTF metallicFactor (defaults suit non-glTF shapes)
    float roughness = 0.5f;         // glTF roughnessFactor
    GLuint metalRoughTexture = 0;   // G = roughness, B = metallic; 0 = none
};

// Everything needed to draw one imported (or built-in) model.
struct Model {
    std::string name;
    std::vector<Primitive> primitives;
    std::vector<GLuint> textures;   // owned; primitives refer into these
    glm::vec3 boundsMin{0.0f}, boundsMax{0.0f};
    size_t triangleCount = 0;

    void destroy();
    bool empty() const { return primitives.empty(); }
    glm::vec3 center() const { return 0.5f * (boundsMin + boundsMax); }
    float radius() const { return 0.5f * glm::length(boundsMax - boundsMin); }
};

// Uploads vertices/indices to a new Primitive. Bounds are not touched.
Primitive uploadPrimitive(const std::vector<Vertex>& verts, const std::vector<uint32_t>& indices);

// Built-in shapes, handy for judging a shading style without any model file.
Model makeSphere(int segments = 64, int rings = 32);
Model makeTorus(float major = 1.0f, float minor = 0.4f, int segments = 96, int sides = 48);
Model makeCube();

}  // namespace scene
