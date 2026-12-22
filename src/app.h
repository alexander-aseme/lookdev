#pragma once
// Application state shared by the frame loop (main.cpp) and the UI (ui/panel.cpp).

#include <string>

#include <glm/glm.hpp>

#include "render/gl.h"
#include "render/renderer.h"
#include "scene/camera.h"
#include "scene/mesh.h"
#include "style/style.h"
#include "style/undo.h"

struct Transform {
    glm::vec3 translate{0.0f};
    glm::vec3 rotateDeg{0.0f};
    glm::vec3 scale{1.0f};
    bool operator==(const Transform&) const = default;
    glm::mat4 matrix() const;
};

// Everything an undo step restores: what the user authors.
struct Document {
    bool stylized = true;
    style::Style style = style::presets().front();
    render::ReferenceMode referenceMode = render::ReferenceMode::Pbr;
    Transform transform;
    bool operator==(const Document&) const = default;
};

// View and scene settings that are not part of the authored look.
struct SceneSettings {
    float lightAzimuth = -50.0f, lightElevation = 35.0f, lightIntensity = 2.2f;
    glm::vec3 lightColor{1.0f, 0.96f, 0.9f};
    glm::vec3 skyColor{0.20f, 0.22f, 0.27f}, groundColor{0.08f, 0.07f, 0.06f};
    float exposure = 1.0f;
    float shininess = 48.0f, specular = 0.35f;     // Blinn-Phong reference
    glm::vec3 referenceBackground{0.11f, 0.11f, 0.13f};
    bool cullBackFaces = false;

    bool turntable = false;
    float turntableSpeed = 30.0f;   // degrees per second
    float turntableFps = 12.0f;     // 0 = smooth; 12 = "on twos", like hand-drawn animation

    int gizmoOperation = 0;         // 0 translate, 1 rotate, 2 scale (W/E/R)
    bool showGizmo = true;

    bool compare = false;
    int compareWith = -1;           // -1 = reference shading, else preset index
    float split = 0.5f;             // divider position, 0..1 of the window width
};

struct App {
    GLFWwindow* window = nullptr;
    render::Renderer renderer;
    scene::Model model;
    scene::OrbitCamera camera;
    SceneSettings scene;

    Document doc;
    Document committed;             // last state recorded in the undo history
    style::UndoStack<Document> history;

    float turntableAngle = 0.0f;    // degrees, added to the model's yaw
    double time = 0.0;
    bool draggingSplit = false;

    std::string status;             // last message shown in the panel
    std::string pendingLoad;        // set by drag-and-drop, handled next frame
    char modelPath[512] = "assets/models/";
    char stylePath[512] = "presets/";
    std::string screenshotPath;
    int frameIndex = 0;
    int captureFrame = 10;          // --capture-frame N: frame to save with --screenshot
    bool hideUi = false;            // --clean: no panel or gizmo (screenshots)
};

// Actions, implemented in main.cpp and used by the UI.
void setModel(App& app, scene::Model&& m);
void loadModelFile(App& app, const std::string& path);
void frameModel(App& app);
void reloadShaders(App& app);
void applyPreset(App& app, int index);
void undo(App& app);
void redo(App& app);
void saveStyle(App& app, const std::string& path);
void loadStyle(App& app, const std::string& path);
