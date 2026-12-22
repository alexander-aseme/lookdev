#include "render/framebuffer.h"

#include <algorithm>
#include <cstdio>

namespace render {
namespace {

GLuint makeTexture(GLenum internalFormat, GLenum format, GLenum type, int w, int h) {
    GLuint t = 0;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, GLint(internalFormat), w, h, 0, format, type, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    return t;
}

GLuint makeRenderbuffer(int samples, GLenum format, int w, int h) {
    GLuint rb = 0;
    glGenRenderbuffers(1, &rb);
    glBindRenderbuffer(GL_RENDERBUFFER, rb);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, format, w, h);
    return rb;
}

bool complete(const char* which) {
    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE) std::fprintf(stderr, "%s framebuffer incomplete: 0x%x\n", which, status);
    return status == GL_FRAMEBUFFER_COMPLETE;
}

const GLenum kBothOutputs[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};

}  // namespace

bool SceneTargets::resize(int w, int h) {
    w = std::max(w, 1), h = std::max(h, 1);
    if (w == width_ && h == height_ && msaaFbo_) return true;
    destroy();
    width_ = w, height_ = h;

    GLint maxSamples = 0;
    glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
    samples_ = std::min(4, int(maxSamples));

    // Normals need more than 8 bits for clean edge detection on curved surfaces;
    // RGBA8 is the one format WebGL 2 guarantees to render into, and is enough
    // here because only differences between neighbors matter.
    msaaColor_ = makeRenderbuffer(samples_, GL_RGBA8, w, h);
    msaaNormal_ = makeRenderbuffer(samples_, GL_RGBA8, w, h);
    msaaDepth_ = makeRenderbuffer(samples_, GL_DEPTH_COMPONENT24, w, h);
    glGenFramebuffers(1, &msaaFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, msaaFbo_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msaaColor_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_RENDERBUFFER, msaaNormal_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, msaaDepth_);
    glDrawBuffers(2, kBothOutputs);
    bool ok = complete("Scene (MSAA)");

    resolveColor_ = makeTexture(GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, w, h);
    resolveNormal_ = makeTexture(GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, w, h);
    resolveDepth_ = makeTexture(GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, w, h);
    glGenFramebuffers(1, &resolveFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, resolveFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, resolveColor_, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, resolveNormal_, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, resolveDepth_, 0);
    glDrawBuffers(2, kBothOutputs);
    ok = complete("Scene (resolve)") && ok;

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return ok;
}

void SceneTargets::bindForDrawing() const {
    glBindFramebuffer(GL_FRAMEBUFFER, msaaFbo_);
    glDrawBuffers(2, kBothOutputs);
    glViewport(0, 0, width_, height_);
}

void SceneTargets::resolve() const {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, msaaFbo_);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, resolveFbo_);
    // A blit copies one color buffer at a time: read buffer i into draw buffer i.
    for (int i = 0; i < 2; ++i) {
        GLenum draw[2] = {GL_NONE, GL_NONE};
        draw[i] = GL_COLOR_ATTACHMENT0 + GLenum(i);
        glReadBuffer(GL_COLOR_ATTACHMENT0 + GLenum(i));
        glDrawBuffers(2, draw);
        glBlitFramebuffer(0, 0, width_, height_, 0, 0, width_, height_, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    glBlitFramebuffer(0, 0, width_, height_, 0, 0, width_, height_, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    glDrawBuffers(2, kBothOutputs);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void SceneTargets::destroy() {
    GLuint fbos[2] = {msaaFbo_, resolveFbo_};
    GLuint rbs[3] = {msaaColor_, msaaNormal_, msaaDepth_};
    GLuint texs[3] = {resolveColor_, resolveNormal_, resolveDepth_};
    if (msaaFbo_) {
        glDeleteFramebuffers(2, fbos);
        glDeleteRenderbuffers(3, rbs);
        glDeleteTextures(3, texs);
    }
    msaaFbo_ = msaaColor_ = msaaNormal_ = msaaDepth_ = 0;
    resolveFbo_ = resolveColor_ = resolveNormal_ = resolveDepth_ = 0;
    width_ = height_ = 0;
}

}  // namespace render
