#pragma once
// Draws a model in one or two "sides" (split-screen comparison), each with its
// own look, then runs the post pass per side.
//
//   scene pass  -> MSAA color + normal + depth -> resolve -> post pass -> window

#include <string>

#include <glm/glm.hpp>

#include "render/framebuffer.h"
#include "render/shader.h"
#include "scene/mesh.h"
#include "style/style.h"

namespace render {

enum class ReferenceMode : int { BlinnPhong, Pbr, BaseColor, Normals, UVs, Count };
const char* toString(ReferenceMode m);

struct Look {
    bool stylized = true;
    const style::Style* style = nullptr;       // used when stylized
    ReferenceMode reference = ReferenceMode::Pbr;
};

struct FrameInputs {
    glm::mat4 view{1.0f}, projection{1.0f};
    glm::vec3 cameraPos{0.0f};
    float nearPlane = 0.1f, farPlane = 100.0f;
    glm::mat4 modelMatrix{1.0f};               // user transform x normalization
    glm::mat4 objectMatrix{1.0f};              // normalization only (stable pattern space)
    glm::vec2 anchorPx{0.0f};                  // model center on screen, framebuffer pixels
    float anchorZoom = 1.0f;

    glm::vec3 lightDir{0.0f, 1.0f, 0.0f}, lightColor{1.0f};
    glm::vec3 skyColor{0.2f}, groundColor{0.1f};
    float exposure = 1.0f, shininess = 48.0f, specular = 0.35f;
    glm::vec3 referenceBackground{0.1f};
    bool cullBackFaces = false;

    Look left, right;
    bool split = false;                        // false: `left` fills the window
    int splitPx = 0;                           // divider, framebuffer pixels from the left
};

class Renderer {
public:
    bool init(std::string& error);
    bool reloadShaders(std::string& error);
    void shutdown();
    void render(const scene::Model& model, const FrameInputs& in, int fbWidth, int fbHeight);

private:
    void drawScene(const scene::Model& model, const FrameInputs& in, const Look& look);
    void drawPost(const FrameInputs& in, const Look& look);

    Shader reference_, stylize_, post_;
    SceneTargets targets_;
    GLuint emptyVao_ = 0;
};

}  // namespace render
