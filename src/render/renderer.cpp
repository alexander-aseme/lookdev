#include "render/renderer.h"

#include <glm/gtc/matrix_inverse.hpp>

namespace render {

const char* toString(ReferenceMode m) {
    switch (m) {
        case ReferenceMode::BlinnPhong: return "Blinn-Phong";
        case ReferenceMode::Pbr: return "Physically based";
        case ReferenceMode::BaseColor: return "Base color";
        case ReferenceMode::Normals: return "Normals";
        case ReferenceMode::UVs: return "UVs";
        default: return "?";
    }
}

bool Renderer::init(std::string& error) {
    glGenVertexArrays(1, &emptyVao_);  // the post pass draws without buffers, but core GL needs a VAO
    return reloadShaders(error);
}

bool Renderer::reloadShaders(std::string& error) {
    const std::string dir = "assets/shaders/";
    // Each load keeps the old program if the new one fails, so a typo during
    // hot reload leaves the last working look on screen.
    bool ok = true;
    error.clear();
    auto load = [&](Shader& s, const char* vert, const char* frag) {
        if (!s.load(dir + vert, dir + frag)) {
            ok = false;
            error += s.error() + "\n";
        }
    };
    load(reference_, "model.vert", "reference.frag");
    load(stylize_, "model.vert", "stylize.frag");
    load(post_, "post.vert", "post.frag");
    return ok;
}

void Renderer::shutdown() {
    reference_.destroy();
    stylize_.destroy();
    post_.destroy();
    targets_.destroy();
    if (emptyVao_) glDeleteVertexArrays(1, &emptyVao_);
    emptyVao_ = 0;
}

void Renderer::render(const scene::Model& model, const FrameInputs& in, int fbW, int fbH) {
    targets_.resize(fbW, fbH);

    // --- Scene pass, into the offscreen targets.
    targets_.bindForDrawing();
    glDisable(GL_SCISSOR_TEST);
    const float clearColor[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    glClearBufferfv(GL_COLOR, 0, clearColor);
    glClearBufferfv(GL_COLOR, 1, clearColor);  // normal alpha 0 marks "background" for outlines
    glClear(GL_DEPTH_BUFFER_BIT);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);  // premultiplied alpha (see-through styles)
    if (in.cullBackFaces) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);

    if (in.split) {
        glEnable(GL_SCISSOR_TEST);
        glScissor(0, 0, in.splitPx, fbH);
        drawScene(model, in, in.left);
        glScissor(in.splitPx, 0, fbW - in.splitPx, fbH);
        drawScene(model, in, in.right);
        glDisable(GL_SCISSOR_TEST);
    } else {
        drawScene(model, in, in.left);
    }
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    targets_.resolve();

    // --- Post pass, into the window.
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, fbW, fbH);
    if (in.split) {
        glEnable(GL_SCISSOR_TEST);
        glScissor(0, 0, in.splitPx, fbH);
        drawPost(in, in.left);
        glScissor(in.splitPx, 0, fbW - in.splitPx, fbH);
        drawPost(in, in.right);
        glDisable(GL_SCISSOR_TEST);
    } else {
        drawPost(in, in.left);
    }
}

void Renderer::drawScene(const scene::Model& model, const FrameInputs& in, const Look& look) {
    const bool stylized = look.stylized && look.style;
    const Shader& sh = stylized ? stylize_ : reference_;
    if (!sh.valid() || model.empty()) return;
    sh.use();

    sh.set("uViewProj", in.projection * in.view);
    sh.set("uView", in.view);
    sh.set("uCameraPos", in.cameraPos);
    sh.set("uLightDir", in.lightDir);
    sh.set("uBaseColorTex", 0);

    if (stylized) {
        const style::Style& s = *look.style;
        sh.set("uBands", s.bands);
        for (int i = 0; i < style::kMaxBands; ++i) {
            std::string name = "uBandColors[" + std::to_string(i) + "]";
            sh.set(name.c_str(), s.bandColors[size_t(i)]);
        }
        sh.set("uBandSoftness", s.bandSoftness);
        sh.set("uBandOffset", s.bandOffset);
        sh.set("uWrap", s.wrapLighting);
        sh.set("uColorSource", int(s.colorSource));
        sh.set("uPattern", int(s.pattern));
        sh.set("uPatternSpace", int(s.patternSpace));
        sh.set("uPatternScale", glm::max(s.patternScale, 0.5f));
        sh.set("uPatternAngle", glm::radians(s.patternAngle));
        sh.set("uPatternContrast", s.patternContrast);
        sh.set("uPatternBias", s.patternBias);
        sh.set("uPatternInLights", s.patternInLights ? 1 : 0);
        sh.set("uInkColor", s.inkColor);
        sh.set("uAnchorPx", in.anchorPx);
        sh.set("uAnchorZoom", in.anchorZoom);
        sh.set("uSpecular", s.specular);
        sh.set("uSpecSize", s.specSize);
        sh.set("uSpecColor", s.specColor);
        sh.set("uRim", s.rim);
        sh.set("uRimWidth", s.rimWidth);
        sh.set("uRimColor", s.rimColor);
        sh.set("uGlow", s.glow);
        sh.set("uGlowPower", s.glowPower);
        sh.set("uGlowColor", s.glowColor);
        sh.set("uOpacity", s.opacity);
    } else {
        sh.set("uLightColor", in.lightColor);
        sh.set("uSkyColor", in.skyColor);
        sh.set("uGroundColor", in.groundColor);
        sh.set("uShininess", in.shininess);
        sh.set("uSpecular", in.specular);
        sh.set("uExposure", in.exposure);
        sh.set("uMode", int(look.reference));
        sh.set("uMetalRoughTex", 1);
    }

    for (const auto& p : model.primitives) {
        glm::mat4 m = in.modelMatrix * p.transform;
        sh.set("uModel", m);
        sh.set("uObject", in.objectMatrix * p.transform);
        sh.set("uNormalMatrix", glm::inverseTranspose(glm::mat3(m)));
        sh.set("uBaseColor", p.baseColor);
        sh.set("uHasTexture", p.baseColorTexture ? 1 : 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, p.baseColorTexture);
        if (!stylized) {
            sh.set("uMetallic", p.metallic);
            sh.set("uRoughness", p.roughness);
            sh.set("uHasMetalRough", p.metalRoughTexture ? 1 : 0);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, p.metalRoughTexture);
        }
        glBindVertexArray(p.vao);
        glDrawElements(GL_TRIANGLES, p.indexCount, GL_UNSIGNED_INT, nullptr);
    }
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE0);
}

void Renderer::drawPost(const FrameInputs& in, const Look& look) {
    if (!post_.valid()) return;
    const Shader& sh = post_;
    sh.use();

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, targets_.colorTexture());
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, targets_.normalTexture());
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, targets_.depthTexture());
    sh.set("uColor", 0);
    sh.set("uNormal", 1);
    sh.set("uDepth", 2);
    sh.set("uTexel", glm::vec2(1.0f / float(targets_.width()), 1.0f / float(targets_.height())));
    sh.set("uNear", in.nearPlane);
    sh.set("uFar", in.farPlane);

    // Reference shading gets a plain composite; styles bring their own post settings.
    style::Style plain;
    plain.outline = false;
    plain.background = in.referenceBackground;
    const style::Style& s = (look.stylized && look.style) ? *look.style : plain;
    sh.set("uBackground", s.background);
    sh.set("uPaperGrain", s.paperGrain);
    sh.set("uOutline", s.outline ? 1 : 0);
    sh.set("uOutlineWidth", s.outlineWidth);
    sh.set("uOutlineColor", s.outlineColor);
    sh.set("uDepthSensitivity", s.depthSensitivity);
    sh.set("uNormalSensitivity", s.normalSensitivity);
    sh.set("uOutlineOffset", s.outlineOffset);
    sh.set("uColorShift", s.colorShift);
    sh.set("uScanlines", s.scanlines);
    sh.set("uScanlineSpacing", glm::max(s.scanlineSpacing, 1.0f));
    sh.set("uVignette", s.vignette);

    glBindVertexArray(emptyVao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE0);
}

}  // namespace render
