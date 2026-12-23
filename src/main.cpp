// Lookdev: a stylized look-development viewer.
// Load a glTF model, place it with gizmos, and render it in a range of styles
// (comic halftone, pencil, noir, hologram, ...) built from shared shader layers.
// The same code builds natively and for the browser (Emscripten + WebGL 2).

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <ImGuizmo.h>
#include <stb_image_write.h>

#include "app.h"
#include "scene/gltf_loader.h"
#include "style/style_io.h"
#include "ui/panel.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#include <emscripten/html5.h>
#endif

// ---------------------------------------------------------------------------
// Transform and actions (declared in app.h).
// ---------------------------------------------------------------------------

// Built with ImGuizmo's own convention so gizmo edits and slider edits agree.
glm::mat4 Transform::matrix() const {
    glm::mat4 m;
    ImGuizmo::RecomposeMatrixFromComponents(&translate.x, &rotateDeg.x, &scale.x, glm::value_ptr(m));
    return m;
}

namespace {

App* g_app = nullptr;

// The default framing distance for a unit-radius model (see OrbitCamera::frame).
// Anchored patterns are authored at this distance.
float referenceDistance(const scene::OrbitCamera& cam) { return 1.3f / std::sin(cam.fovY * 0.5f); }

// Centers the model at the origin and scales it to radius 1, so lights,
// camera and pattern sizes behave the same for any file.
glm::mat4 normalizeTransform(const scene::Model& m) {
    float r = m.radius() > 0.0f ? m.radius() : 1.0f;
    return glm::scale(glm::mat4(1.0f), glm::vec3(1.0f / r)) * glm::translate(glm::mat4(1.0f), -m.center());
}

void setStatus(App& app, const std::string& s) {
    app.status = s;
    std::printf("%s\n", s.c_str());
}

}  // namespace

void frameModel(App& app) {
    const glm::vec3& s = app.doc.transform.scale;
    app.camera.frame(app.doc.transform.translate, std::max({std::abs(s.x), std::abs(s.y), std::abs(s.z)}));
}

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
        setStatus(app, "Loaded " + app.model.name);
    } else {
        setStatus(app, err);
    }
}

void reloadShaders(App& app) {
    std::string err;
    setStatus(app, app.renderer.reloadShaders(err) ? "Shaders reloaded" : err);
}

void applyPreset(App& app, int index) {
    const auto& list = style::presets();
    if (index < 0 || index >= int(list.size())) return;
    app.doc.style = list[size_t(index)];
    app.doc.stylized = true;
}

void undo(App& app) {
    if (app.history.undo(app.doc)) app.committed = app.doc;
}

void redo(App& app) {
    if (app.history.redo(app.doc)) app.committed = app.doc;
}

void saveStyle(App& app, const std::string& path) {
    std::error_code ec;
    auto parent = std::filesystem::path(path).parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent, ec);
    std::string target = path;
    if (target.empty() || target.back() == '/' || target.back() == '\\') {
        // A folder was given: name the file after the style.
        std::string file;
        for (char c : app.doc.style.name) {
            if (std::isalnum(static_cast<unsigned char>(c))) file += char(std::tolower(static_cast<unsigned char>(c)));
            else if (!file.empty() && file.back() != '_') file += '_';  // "Ink & Dots" -> "ink_dots"
        }
        while (!file.empty() && file.back() == '_') file.pop_back();
        target += (file.empty() ? "style" : file) + ".json";
    }
    std::string err;
    if (style::saveFile(app.doc.style, target, err)) {
        std::snprintf(app.stylePath, sizeof app.stylePath, "%s", target.c_str());
        setStatus(app, "Saved " + target);
    } else {
        setStatus(app, err);
    }
}

void loadStyle(App& app, const std::string& path) {
    std::string err;
    style::Style s;
    if (style::loadFile(path, s, err)) {
        app.doc.style = std::move(s);
        app.doc.stylized = true;
        setStatus(app, "Loaded style " + app.doc.style.name);
    } else {
        setStatus(app, err);
    }
}

namespace {

// ---------------------------------------------------------------------------
// Input.
// ---------------------------------------------------------------------------

void onDrop(GLFWwindow*, int count, const char** paths) {
    // A dropped .gltf may come with its .bin and textures: pick the model file.
    // A dropped style .json is loaded as a style.
    for (int i = 0; i < count; ++i) {
        std::string ext = std::filesystem::path(paths[i]).extension().string();
        for (auto& c : ext) c = char(std::tolower(static_cast<unsigned char>(c)));
        if (ext == ".gltf" || ext == ".glb") { g_app->pendingLoad = paths[i]; return; }
        if (ext == ".json") { loadStyle(*g_app, paths[i]); return; }
    }
    g_app->status = "Drop a .glb / .gltf model or a style .json";
}

void handleKeys(App& app) {
    const ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput) return;
    auto pressed = [](ImGuiKey k) { return ImGui::IsKeyPressed(k, false); };

    if (io.KeyCtrl) {
        if (pressed(ImGuiKey_Z)) io.KeyShift ? redo(app) : undo(app);
        if (pressed(ImGuiKey_Y)) redo(app);
        return;
    }
    if (pressed(ImGuiKey_Tab)) app.doc.stylized = !app.doc.stylized;
    if (pressed(ImGuiKey_F)) frameModel(app);
    if (pressed(ImGuiKey_F5)) reloadShaders(app);
    if (pressed(ImGuiKey_Space)) app.scene.turntable = !app.scene.turntable;
    if (pressed(ImGuiKey_C)) app.scene.compare = !app.scene.compare;
    if (pressed(ImGuiKey_W)) app.scene.gizmoOperation = 0;
    if (pressed(ImGuiKey_E)) app.scene.gizmoOperation = 1;
    if (pressed(ImGuiKey_R)) app.scene.gizmoOperation = 2;
    for (int i = 0; i < 10; ++i)  // 1..9, then 0 for the tenth preset
        if (pressed(ImGuiKey(int(ImGuiKey_0) + (i + 1) % 10))) applyPreset(app, i);
}

void handleMouse(App& app, float windowHeight) {
    ImGuiIO& io = ImGui::GetIO();
    float splitX = app.scene.split * io.DisplaySize.x;

    if (app.draggingSplit) {
        if (io.MouseDown[0]) app.scene.split = std::clamp(io.MousePos.x / io.DisplaySize.x, 0.05f, 0.95f);
        else app.draggingSplit = false;
        return;
    }
    if (io.WantCaptureMouse || ImGuizmo::IsOver() || ImGuizmo::IsUsing()) return;
    if (app.scene.compare && ImGui::IsMouseClicked(0) && std::abs(io.MousePos.x - splitX) < 6.0f) {
        app.draggingSplit = true;
        return;
    }
    if (io.MouseDown[0]) app.camera.orbit(io.MouseDelta.x, io.MouseDelta.y);
    if (io.MouseDown[1] || io.MouseDown[2]) app.camera.pan(io.MouseDelta.x, io.MouseDelta.y, windowHeight);
    if (io.MouseWheel != 0.0f) app.camera.zoom(io.MouseWheel);
}

void handleGizmo(App& app, const glm::mat4& view, const glm::mat4& proj) {
    if (!app.scene.showGizmo) return;
    const ImGuiIO& io = ImGui::GetIO();
    ImGuizmo::SetOrthographic(false);
    ImGuizmo::SetDrawlist(ImGui::GetBackgroundDrawList());
    ImGuizmo::SetRect(0, 0, io.DisplaySize.x, io.DisplaySize.y);

    const ImGuizmo::OPERATION ops[3] = {ImGuizmo::TRANSLATE, ImGuizmo::ROTATE, ImGuizmo::SCALE};
    Transform& xf = app.doc.transform;
    glm::mat4 m = xf.matrix();
    // Scaling always happens along the model's own axes.
    ImGuizmo::MODE mode = app.scene.gizmoOperation == 2 ? ImGuizmo::LOCAL : ImGuizmo::WORLD;
    if (ImGuizmo::Manipulate(glm::value_ptr(view), glm::value_ptr(proj), ops[app.scene.gizmoOperation], mode,
                             glm::value_ptr(m)))
        ImGuizmo::DecomposeMatrixToComponents(glm::value_ptr(m), &xf.translate.x, &xf.rotateDeg.x, &xf.scale.x);
}

// ---------------------------------------------------------------------------
// Frame.
// ---------------------------------------------------------------------------

// Writes the window's pixels to a PNG and quits (docs, comparisons, checks).
void saveScreenshot(App& app, int w, int h) {
    std::vector<unsigned char> px(size_t(w) * size_t(h) * 4);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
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
#ifdef __EMSCRIPTEN__
    // The page sizes the canvas with CSS (full window); match the GL drawing size to it.
    double cssW = 0.0, cssH = 0.0;
    emscripten_get_element_css_size("#canvas", &cssW, &cssH);
    int curW = 0, curH = 0;
    glfwGetWindowSize(app.window, &curW, &curH);
    if (cssW >= 1.0 && cssH >= 1.0 && (int(cssW) != curW || int(cssH) != curH))
        glfwSetWindowSize(app.window, int(cssW), int(cssH));
#endif
    if (!app.pendingLoad.empty()) {
        loadModelFile(app, app.pendingLoad);
        app.pendingLoad.clear();
    }

    double now = glfwGetTime();
    float dt = app.time > 0.0 ? float(now - app.time) : 0.0f;
    app.time = now;
    if (app.scene.turntable) app.turntableAngle = std::fmod(app.turntableAngle + app.scene.turntableSpeed * dt, 360.0f);

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    ImGuizmo::BeginFrame();

    int fbW, fbH, winW, winH;
    glfwGetFramebufferSize(app.window, &fbW, &fbH);
    glfwGetWindowSize(app.window, &winW, &winH);
    const float aspect = float(fbW) / float(std::max(fbH, 1));
    const glm::mat4 view = app.camera.view();
    const glm::mat4 proj = app.camera.projection(aspect);

    if (!app.hideUi) {
        ui::drawPanel(app);
        handleGizmo(app, view, proj);
    }
    handleKeys(app);
    handleMouse(app, float(winH));
    ui::drawOverlay(app);

    // An edit is finished once no widget or gizmo is being dragged: record it for undo.
    if (!ImGui::IsAnyItemActive() && !ImGuizmo::IsUsing() && !(app.doc == app.committed)) {
        app.history.push(app.committed);
        app.committed = app.doc;
    }

    // The turntable spins the model about its own position. Stepping the angle
    // (e.g. 12 fps) gives the held-frame feel of hand-drawn animation.
    float spin = app.turntableAngle;
    if (app.scene.turntableFps >= 0.5f) {
        float stepDeg = std::abs(app.scene.turntableSpeed) / app.scene.turntableFps;
        if (stepDeg > 0.0f) spin = std::floor(spin / stepDeg) * stepDeg;
    }
    const Transform& xf = app.doc.transform;
    glm::mat4 user = glm::translate(glm::mat4(1.0f), xf.translate) *
                     glm::rotate(glm::mat4(1.0f), glm::radians(spin), glm::vec3(0, 1, 0)) *
                     glm::translate(glm::mat4(1.0f), -xf.translate) * xf.matrix();
    const glm::mat4 normalize = normalizeTransform(app.model);

    render::FrameInputs in;
    in.view = view;
    in.projection = proj;
    in.cameraPos = app.camera.position();
    in.nearPlane = app.camera.distance * 0.01f;
    in.farPlane = app.camera.distance * 100.0f;
    in.modelMatrix = user * normalize;
    in.objectMatrix = normalize;

    // Anchor for "anchored" patterns: the model's center on screen, and how big
    // the model appears relative to the default framing.
    glm::vec4 centerWorld = user * glm::vec4(0, 0, 0, 1);
    glm::vec4 clip = proj * view * centerWorld;
    glm::vec2 ndc = clip.w > 0.0f ? glm::vec2(clip) / clip.w : glm::vec2(0.0f);
    in.anchorPx = (ndc * 0.5f + 0.5f) * glm::vec2(float(fbW), float(fbH));
    float meanScale = (std::abs(xf.scale.x) + std::abs(xf.scale.y) + std::abs(xf.scale.z)) / 3.0f;
    float depth = std::max(glm::length(glm::vec3(centerWorld) - in.cameraPos), 1e-3f);
    // Also scale with resolution, so a pattern looks the same on a high-DPI screen.
    float dpi = float(fbH) / float(std::max(winH, 1));
    in.anchorZoom = referenceDistance(app.camera) * meanScale / depth * dpi;

    const SceneSettings& sc = app.scene;
    float az = glm::radians(sc.lightAzimuth), el = glm::radians(sc.lightElevation);
    in.lightDir = glm::normalize(glm::vec3(std::cos(el) * std::sin(az), std::sin(el), std::cos(el) * std::cos(az)));
    in.lightColor = sc.lightColor * sc.lightIntensity;
    in.skyColor = sc.skyColor;
    in.groundColor = sc.groundColor;
    in.exposure = sc.exposure;
    in.shininess = sc.shininess;
    in.specular = sc.specular;
    in.referenceBackground = sc.referenceBackground;
    in.cullBackFaces = sc.cullBackFaces;

    in.left = {app.doc.stylized, &app.doc.style, app.doc.referenceMode};
    in.split = sc.compare;
    in.splitPx = int(sc.split * float(fbW));
    const auto& list = style::presets();
    if (sc.compareWith >= 0 && sc.compareWith < int(list.size()))
        in.right = {true, &list[size_t(sc.compareWith)], app.doc.referenceMode};
    else
        in.right = {false, nullptr, render::ReferenceMode::Pbr};

    app.renderer.render(app.model, in, fbW, fbH);

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    // A few frames in, so ImGui has laid out its windows.
    if (!app.screenshotPath.empty() && ++app.frameIndex == app.captureFrame) saveScreenshot(app, fbW, fbH);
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

int presetIndex(const std::string& name) {
    const auto& list = style::presets();
    for (size_t i = 0; i < list.size(); ++i) {
        std::string a = list[i].name, b = name;
        for (auto& c : a) c = char(std::tolower(static_cast<unsigned char>(c)));
        for (auto& c : b) c = char(std::tolower(static_cast<unsigned char>(c)));
        if (a == b) return int(i);
    }
    return -1;
}

void printUsage() {
    std::printf(
        "Usage: lookdev [model.glb | sphere | torus | cube] [options]\n"
        "  --style <name|file.json>   start with a preset or saved style\n"
        "  --reference <mode>         reference shading: phong, pbr, basecolor, normals, uvs\n"
        "  --compare <name|reference> split screen against a preset or reference shading\n"
        "  --yaw <deg> --pitch <deg>  camera angle; --zoom <factor> moves closer (>1) or away\n"
        "  --screenshot <out.png>     render a few frames, save, quit\n"
        "  --clean                    hide the panel and gizmo\n"
        "  --export-presets <folder>  write the built-in styles as JSON and quit\n"
        "  --size <W>x<H>             window size\n");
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

    static App app;  // static: must outlive main() on the web
    g_app = &app;
    app.window = glfwCreateWindow(1440, 900, "Lookdev", nullptr, nullptr);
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
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::StyleColorsDark();
    ImGui::GetStyle().WindowRounding = 6.0f;
    ImGui::GetStyle().FrameRounding = 3.0f;
    ImGui_ImplGlfw_InitForOpenGL(app.window, true);
    ImGui_ImplOpenGL3_Init(LOOKDEV_GLSL_VERSION);

    std::string err;
    if (!app.renderer.init(err)) setStatus(app, err);

    float yaw = NAN, pitch = NAN, zoom = 1.0f;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--help" || a == "-h") { printUsage(); return 0; }
        else if (a == "--export-presets") {  // writes every built-in look as an example file
            std::string dir = next();
            for (const auto& s : style::presets()) {
                app.doc.style = s;
                saveStyle(app, dir + "/");
            }
            return 0;
        }
        else if (a == "--screenshot") app.screenshotPath = next();
        else if (a == "--clean") app.hideUi = true;
        else if (a == "--capture-frame") app.captureFrame = std::max(1, std::stoi(next()));
        else if (a == "--size") {
            int w = 0, h = 0;
            if (std::sscanf(next().c_str(), "%dx%d", &w, &h) == 2 && w > 0 && h > 0) glfwSetWindowSize(app.window, w, h);
        }
        else if (a == "--yaw") yaw = std::stof(next());
        else if (a == "--pitch") pitch = std::stof(next());
        else if (a == "--zoom") zoom = std::stof(next());
        else if (a == "--style") {
            std::string s = next();
            int idx = presetIndex(s);
            if (idx >= 0) applyPreset(app, idx); else loadStyle(app, s);
        } else if (a == "--reference") {
            std::string m = next();
            app.doc.stylized = false;
            app.doc.referenceMode = m == "phong" ? render::ReferenceMode::BlinnPhong
                                  : m == "basecolor" ? render::ReferenceMode::BaseColor
                                  : m == "normals" ? render::ReferenceMode::Normals
                                  : m == "uvs" ? render::ReferenceMode::UVs
                                  : render::ReferenceMode::Pbr;
        } else if (a == "--compare") {
            app.scene.compare = true;
            app.scene.compareWith = presetIndex(next());
        } else if (a == "sphere") setModel(app, scene::makeSphere());
        else if (a == "torus") setModel(app, scene::makeTorus());
        else if (a == "cube") setModel(app, scene::makeCube());
        else loadModelFile(app, a);
    }
    if (app.model.empty()) setModel(app, scene::makeTorus());
    if (!std::isnan(yaw)) app.camera.yaw = glm::radians(yaw);
    if (!std::isnan(pitch)) app.camera.pitch = glm::radians(pitch);
    app.camera.distance /= zoom;
    app.committed = app.doc;

#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop_arg(frame, &app, 0, true);
#else
    while (!glfwWindowShouldClose(app.window)) frame(&app);
    app.model.destroy();
    app.renderer.shutdown();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(app.window);
    glfwTerminate();
#endif
    return 0;
}
