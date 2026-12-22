#pragma once
#include "render/gl.h"

namespace render {

// The scene is drawn into this instead of the window, so the post pass can read
// its color, normals and depth (for outlines, color shift, scanlines).
//
// Drawing happens into multisampled renderbuffers (smooth edges); resolve()
// copies them into plain textures the post shader samples.
class SceneTargets {
public:
    bool resize(int width, int height);  // no-op if the size is unchanged
    void destroy();

    void bindForDrawing() const;         // MSAA framebuffer, both color outputs on
    void resolve() const;                // MSAA -> textures

    GLuint colorTexture() const { return resolveColor_; }
    GLuint normalTexture() const { return resolveNormal_; }
    GLuint depthTexture() const { return resolveDepth_; }
    int width() const { return width_; }
    int height() const { return height_; }

private:
    int width_ = 0, height_ = 0, samples_ = 0;
    GLuint msaaFbo_ = 0, msaaColor_ = 0, msaaNormal_ = 0, msaaDepth_ = 0;
    GLuint resolveFbo_ = 0, resolveColor_ = 0, resolveNormal_ = 0, resolveDepth_ = 0;
};

}  // namespace render
