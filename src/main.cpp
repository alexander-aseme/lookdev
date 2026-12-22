// Lookdev: a stylized look-development viewer.
// Day 1: load a glTF model, orbit around it, light it, and tweak it in an ImGui panel.
// The same code builds natively and for the browser (Emscripten + WebGL 2).

#include <cctype>
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/euler_angles.hpp>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <stb_image_write.h>

#include "render/gl.h"
#include "render/shader.h"
#include "scene/camera.h"
#include "scene/gltf_loader.h"
#include "scene/mesh.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

namespace {

enum class ViewMode : int { Lit, BaseColor, Normals, UVs };

struct Settings {
    ViewMode mode = ViewMode::Lit;
    glm::vec3 background{0.11f, 0.11f, 0.13f};
    // Light: spherical angles in degrees so the sliders read naturally.
    float lightAzimuth = -50.0f, lightElevation = 35.0f, lightIntensity = 2.2f;
    float exposure = 1.0f;
    glm::vec3 lightColor{1.0f, 0.96f, 0.9f};
    glm::vec3 skyColor{0.20f, 0.22f, 0.27f}, groundColor{0.08f, 0.07f, 0.06f};
    float shininess = 48.0f, specular = 0.35f;
    bool cullBackFaces = false;
    // Model transform (gizmos replace these sliders on day 2).
    glm::vec3 translate{0.0f}, rotateDeg{0.0f};
    float scale = 1.0f;
};

struct App {
    GLFWwindow* window = nullptr;
    render::Shader shader;
    scene::Model model;
    scene::OrbitCamera camera;
    Settings s;
    std::string status;            // last load or shader error, shown in the panel
    std::string pendingLoad;       // set by drag-and-drop, loaded at the start of the next frame
    char pathInput[512] = "assets/models/";
    std::string screenshotPath;    // --screenshot <file.png>: save one frame and quit
    int frameIndex = 0;
};

App* g_app = nullptr;

// Model matrix that normalizes the model to the origin and unit-ish size, then
// applies the user's transform. Keeps lights and camera sensible for any file.
glm::mat4 userTransform(const App& app) {
    glm::vec3 r = glm::radians(app.s.rotateDeg);
    return glm::translate(glm::mat4(1.0f), app.s.translate) *
           glm::eulerAngleYXZ(r.y, r.x, r.z) *
           glm::scale(glm::mat4(1.0f), glm::vec3(app.s.scale));
}

glm::mat4 normalizeTransform(const scene::Model& m) {
    float r = m.radius() > 0.0f ? m.radius() : 1.0f;
    return glm::scale(glm::mat4(1.0f), glm::vec3(1.0f / r)) * glm::translate(glm::mat4(1.0f), -m.center());
}

void frameModel(App& app) { app.camera.frame(app.s.translate, 1.0f * app.s.scale); }

void setModel(App& app, scene::Model&& m) {
    app.model.destroy();
    app.model = std::move(m);
    frameModel(app);
}

void loadModelFile(App& app, const std::string& path) {
    scene::Model m;
    std::string err;
    if (scene::loadGltf(path, m, err)) {
        setModel(app, std::move(m));
        app.status = "Loaded " + app.model.name;
    } else {
        app.status = err;
    }
    std::printf("%s\n", app.status.c_str());
}

void reloadShaders(App& app) {
    if (app.shader.load("assets/shaders/model.vert", "assets/shaders/model.frag")) app.status = "Shaders reloaded";
    else app.status = app.shader.error();
    std::printf("%s\n", app.status.c_str());
}

void onDrop(GLFWwindow*, int count, const char** paths) {
    // A dropped .gltf may come with its .bin and textures; pick the model file.
    for (int i = 0; i < count; ++i) {
        std::string ext = std::filesystem::path(paths[i]).extension().string();
        for (auto& c : ext) c = char(std::tolower(static_cast<unsigned char>(c)));
        if (ext == ".gltf" || ext == ".glb") { g_app->pendingLoad = paths[i]; return; }
    }
    g_app->status = "Drop a .glb or .gltf file";
}

void handleCameraInput(App& app, float viewportHeight) {
    ImGuiIO& io = ImGui::GetIO();
    if (!io.WantCaptureMouse) {
        if (io.MouseDown[0]) app.camera.orbit(io.MouseDelta.x, io.MouseDelta.y);
        if (io.MouseDown[1] || io.MouseDown[2]) app.camera.pan(io.MouseDelta.x, io.MouseDelta.y, viewportHeight);
        if (io.MouseWheel != 0.0f) app.camera.zoom(io.MouseWheel);
    }
    if (!io.WantCaptureKeyboard) {
        if (ImGui::IsKeyPressed(ImGuiKey_F)) frameModel(app);
        if (ImGui::IsKeyPressed(ImGuiKey_R)) reloadShaders(app);
    }
}

void drawPanel(App& app) {
    Settings& s = app.s;
    ImGui::SetNextWindowPos(ImVec2(12, 12), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(320, 0), ImGuiCond_FirstUseEver);
    ImGui::Begin("Lookdev");

    if (ImGui::CollapsingHeader("Model", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Text("%s  (%zu triangles, %zu draws)", app.model.name.c_str(), app.model.triangleCount,
                    app.model.primitives.size());
        if (ImGui::Button("Sphere")) setModel(app, scene::makeSphere());
        ImGui::SameLine();
        if (ImGui::Button("Torus")) setModel(app, scene::makeTorus());
        ImGui::SameLine();
        if (ImGui::Button("Cube")) setModel(app, scene::makeCube());
        ImGui::InputText("##path", app.pathInput, sizeof app.pathInput);
        ImGui::SameLine();
        if (ImGui::Button("Load")) loadModelFile(app, app.pathInput);
        ImGui::TextDisabled("Or drag a .glb / .gltf onto the window.");
    }

    if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::DragFloat3("Translate", &s.translate.x, 0.01f);
        ImGui::DragFloat3("Rotate", &s.rotateDeg.x, 0.5f, -360.0f, 360.0f, "%.1f deg");
        ImGui::DragFloat("Scale", &s.scale, 0.01f, 0.01f, 100.0f, "%.2f", ImGuiSliderFlags_Logarithmic);
        if (ImGui::Button("Reset transform")) { s.translate = {}; s.rotateDeg = {}; s.scale = 1.0f; }
        ImGui::SameLine();
        if (ImGui::Button("Frame (F)")) frameModel(app);
    }

    if (ImGui::CollapsingHeader("Shading", ImGuiTreeNodeFlags_DefaultOpen)) {
        const char* modes[] = {"Lit", "Base color", "Normals", "UVs"};
        int mode = int(s.mode);
        if (ImGui::Combo("View", &mode, modes, IM_ARRAYSIZE(modes))) s.mode = ViewMode(mode);
        ImGui::SliderFloat("Shininess", &s.shininess, 1.0f, 256.0f, "%.0f", ImGuiSliderFlags_Logarithmic);
        ImGui::SliderFloat("Specular", &s.specular, 0.0f, 1.0f);
        ImGui::Checkbox("Cull back faces", &s.cullBackFaces);
        if (ImGui::Button("Reload shaders (R)")) reloadShaders(app);
    }

    if (ImGui::CollapsingHeader("Lighting", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::SliderFloat("Azimuth", &s.lightAzimuth, -180.0f, 180.0f, "%.0f deg");
        ImGui::SliderFloat("Elevation", &s.lightElevation, -89.0f, 89.0f, "%.0f deg");
        ImGui::SliderFloat("Intensity", &s.lightIntensity, 0.0f, 10.0f);
        ImGui::SliderFloat("Exposure", &s.exposure, 0.1f, 4.0f, "%.2f", ImGuiSliderFlags_Logarithmic);
        ImGui::ColorEdit3("Light color", &s.lightColor.x);
        ImGui::ColorEdit3("Sky ambient", &s.skyColor.x);
        ImGui::ColorEdit3("Ground ambient", &s.groundColor.x);
        ImGui::ColorEdit3("Background", &s.background.x);
    }

    ImGui::Separator();
    ImGui::Text("%.1f fps  (%.2f ms)", ImGui::GetIO().Framerate, 1000.0f / ImGui::GetIO().Framerate);
    ImGui::TextDisabled("LMB orbit · RMB/MMB pan · wheel zoom");
    if (!app.status.empty()) ImGui::TextWrapped("%s", app.status.c_str());
    ImGui::End();
}

void drawModel(App& app, int fbW, int fbH) {
    if (!app.shader.valid() || app.model.empty()) return;
    const Settings& s = app.s;

    glEnable(GL_DEPTH_TEST);
    if (s.cullBackFaces) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);

    float az = glm::radians(s.lightAzimuth), el = glm::radians(s.lightElevation);
    glm::vec3 lightDir(std::cos(el) * std::sin(az), std::sin(el), std::cos(el) * std::cos(az));

    const render::Shader& sh = app.shader;
    sh.use();
    sh.set("uViewProj", app.camera.projection(float(fbW) / float(std::max(fbH, 1))) * app.camera.view());
    sh.set("uCameraPos", app.camera.position());
    sh.set("uLightDir", glm::normalize(lightDir));
    sh.set("uLightColor", s.lightColor * s.lightIntensity);
    sh.set("uSkyColor", s.skyColor);
    sh.set("uGroundColor", s.groundColor);
    sh.set("uShininess", s.shininess);
    sh.set("uSpecular", s.specular);
    sh.set("uExposure", s.exposure);
    sh.set("uMode", int(s.mode));
    sh.set("uBaseColorTex", 0);

    const glm::mat4 base = userTransform(app) * normalizeTransform(app.model);
    glActiveTexture(GL_TEXTURE0);
    for (const auto& p : app.model.primitives) {
        glm::mat4 m = base * p.transform;
        sh.set("uModel", m);
        sh.set("uNormalMatrix", glm::transpose(glm::inverse(glm::mat3(m))));
        sh.set("uBaseColor", p.baseColor);
        sh.set("uHasTexture", p.baseColorTexture ? 1 : 0);
        glBindTexture(GL_TEXTURE_2D, p.baseColorTexture);
        glBindVertexArray(p.vao);
        glDrawElements(GL_TRIANGLES, p.indexCount, GL_UNSIGNED_INT, nullptr);
    }
    glBindVertexArray(0);
}

// Writes the back buffer to a PNG (for docs and visual regression checks) and quits.
void saveScreenshot(App& app, int w, int h) {
    std::vector<unsigned char> px(size_t(w) * size_t(h) * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    stbi_flip_vertically_on_write(1);
    bool ok = stbi_write_png(app.screenshotPath.c_str(), w, h, 4, px.data(), w * 4) != 0;
    std::printf("%s %s\n", ok ? "Saved" : "Failed to save", app.screenshotPath.c_str());
    glfwSetWindowShouldClose(app.window, GLFW_TRUE);
}

void frame(void* userData) {
    App& app = *static_cast<App*>(userData);
    glfwPollEvents();
    if (!app.pendingLoad.empty()) {
        loadModelFile(app, app.pendingLoad);
        app.pendingLoad.clear();
    }

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    int fbW, fbH, winW, winH;
    glfwGetFramebufferSize(app.window, &fbW, &fbH);
    glfwGetWindowSize(app.window, &winW, &winH);
    handleCameraInput(app, float(winH));
    drawPanel(app);

    glViewport(0, 0, fbW, fbH);
    glClearColor(app.s.background.r, app.s.background.g, app.s.background.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    drawModel(app, fbW, fbH);

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    // A few frames in, so ImGui has laid out its window.
    if (!app.screenshotPath.empty() && ++app.frameIndex == 10) saveScreenshot(app, fbW, fbH);
    glfwSwapBuffers(app.window);
}

// Assets load by relative path; if started from elsewhere, move to the exe's folder.
void findAssets(const char* argv0) {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (!argv0 || fs::exists("assets", ec)) return;
    fs::path dir = fs::absolute(argv0, ec).parent_path();
    if (!ec && fs::exists(dir / "assets", ec)) fs::current_path(dir, ec);
}

}  // namespace

int main(int argc, char** argv) {
#ifndef __EMSCRIPTEN__
    findAssets(argc > 0 ? argv[0] : nullptr);
#endif
    glfwSetErrorCallback([](int code, const char* msg) { std::fprintf(stderr, "GLFW error %d: %s\n", code, msg); });
    if (!glfwInit()) return 1;

#ifdef __EMSCRIPTEN__
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#else
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif
    glfwWindowHint(GLFW_SAMPLES, 4);

    static App app;  // static: must outlive main() on the web
    g_app = &app;
    app.window = glfwCreateWindow(1280, 800, "Lookdev", nullptr, nullptr);
    if (!app.window) { glfwTerminate(); return 1; }
    glfwMakeContextCurrent(app.window);
#ifndef __EMSCRIPTEN__
    if (!gladLoadGL(glfwGetProcAddress)) {
        std::fprintf(stderr, "Failed to load OpenGL 3.3 functions\n");
        return 1;
    }
#endif
    glfwSwapInterval(1);
    glfwSetDropCallback(app.window, onDrop);
    std::printf("OpenGL: %s\n", reinterpret_cast<const char*>(glGetString(GL_VERSION)));

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;  // no imgui.ini next to the exe
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(app.window, true);
    ImGui_ImplOpenGL3_Init(LOOKDEV_GLSL_VERSION);

    reloadShaders(app);
    // Usage: lookdev [model.glb | torus | cube] [--mode lit|basecolor|normals|uvs] [--screenshot out.png]
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--screenshot" && i + 1 < argc) app.screenshotPath = argv[++i];
        else if (a == "--mode" && i + 1 < argc) {
            std::string m = argv[++i];
            app.s.mode = m == "basecolor" ? ViewMode::BaseColor
                       : m == "normals"   ? ViewMode::Normals
                       : m == "uvs"       ? ViewMode::UVs
                                          : ViewMode::Lit;
        } else if (a == "torus") setModel(app, scene::makeTorus());
        else if (a == "cube") setModel(app, scene::makeCube());
        else loadModelFile(app, a);
    }
    if (app.model.empty()) setModel(app, scene::makeSphere());

#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop_arg(frame, &app, 0, true);
#else
    while (!glfwWindowShouldClose(app.window)) frame(&app);
    app.model.destroy();
    app.shader.destroy();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(app.window);
    glfwTerminate();
#endif
    return 0;
}
