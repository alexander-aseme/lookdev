#include "ui/panel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <system_error>
#include <vector>

#include <imgui.h>

namespace ui {
namespace {

template <typename E>
bool enumCombo(const char* label, E& value) {
    int v = int(value);
    bool changed = false;
    if (ImGui::BeginCombo(label, toString(value))) {
        for (int i = 0; i < int(E::Count); ++i) {
            if (ImGui::Selectable(toString(E(i)), i == v)) { value = E(i); changed = true; }
        }
        ImGui::EndCombo();
    }
    return changed;
}

void help(const char* text) {
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::BeginItemTooltip()) {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 22.0f);
        ImGui::TextUnformatted(text);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

std::vector<std::string> styleFiles() {
    namespace fs = std::filesystem;
    std::vector<std::string> out;
    std::error_code ec;
    for (const auto& e : fs::directory_iterator("presets", ec))
        if (e.path().extension() == ".json") out.push_back(e.path().generic_string());
    std::sort(out.begin(), out.end());
    return out;
}

void styleEditor(App& app) {
    style::Style& s = app.doc.style;
    const auto& list = style::presets();

    // Preset picker.
    int current = -1;
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i] == s) current = int(i);
    const char* label = current >= 0 ? list[size_t(current)].name.c_str() : s.name.c_str();
    if (ImGui::BeginCombo("Preset", label)) {
        for (size_t i = 0; i < list.size(); ++i) {
            char item[96];
            std::snprintf(item, sizeof item, "%zu  %s", i + 1, list[i].name.c_str());
            if (ImGui::Selectable(item, int(i) == current)) applyPreset(app, int(i));
        }
        ImGui::EndCombo();
    }
    help("Number keys 1-9 and 0 switch presets. Every preset is the same shader with different settings.");

    char name[96];
    std::snprintf(name, sizeof name, "%s", s.name.c_str());
    if (ImGui::InputText("Name", name, sizeof name)) s.name = name;

    ImGui::InputText("##stylepath", app.stylePath, sizeof app.stylePath);
    ImGui::SameLine();
    if (ImGui::Button("Save")) saveStyle(app, app.stylePath);
    ImGui::SameLine();
    if (ImGui::Button("Load")) loadStyle(app, app.stylePath);
    auto files = styleFiles();
    if (!files.empty() && ImGui::BeginCombo("Saved", "Open a saved style...")) {
        for (const auto& f : files)
            if (ImGui::Selectable(f.c_str())) {
                std::snprintf(app.stylePath, sizeof app.stylePath, "%s", f.c_str());
                loadStyle(app, f);
            }
        ImGui::EndCombo();
    }

    ImGui::BeginDisabled(!app.history.canUndo());
    if (ImGui::Button("Undo")) undo(app);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!app.history.canRedo());
    if (ImGui::Button("Redo")) redo(app);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextDisabled("Ctrl+Z / Ctrl+Y");

    ImGui::PushID("layers");
    if (ImGui::CollapsingHeader("Bands", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::SliderInt("Tones", &s.bands, 1, style::kMaxBands);
        for (int i = 0; i < s.bands; ++i) {
            char lbl[32];
            std::snprintf(lbl, sizeof lbl, i == 0 ? "Tone %d (dark)" : i == s.bands - 1 ? "Tone %d (light)" : "Tone %d", i + 1);
            ImGui::ColorEdit3(lbl, &s.bandColors[size_t(i)].x, ImGuiColorEditFlags_NoInputs);
            if (i % 2 == 0 && i + 1 < s.bands) ImGui::SameLine(ImGui::GetContentRegionAvail().x * 0.5f + 8.0f);
        }
        ImGui::SliderFloat("Softness", &s.bandSoftness, 0.0f, 0.5f);
        ImGui::SliderFloat("Light offset", &s.bandOffset, -0.5f, 0.5f);
        ImGui::SliderFloat("Wrap", &s.wrapLighting, 0.0f, 1.0f);
        help("Lets light reach past the shadow line, softening the dark side.");
        enumCombo("Color", s.colorSource);
        help("Palette: the tone colors. Model color: the model's own color or texture, darkened per tone.");
    }
    if (ImGui::CollapsingHeader("Pattern", ImGuiTreeNodeFlags_DefaultOpen)) {
        enumCombo("Type", s.pattern);
        if (s.pattern != style::Pattern::None) {
            enumCombo("Space", s.patternSpace);
            help("Screen: marks fixed to pixels; they slide over the model as it moves.\n"
                 "Anchored: marks follow the model's position and size on screen, so zooming and panning keep "
                 "them in place.\nObject: marks stick to the surface, at the cost of stretching where it curves.");
            ImGui::SliderFloat("Scale", &s.patternScale, 1.0f, 40.0f, "%.1f", ImGuiSliderFlags_Logarithmic);
            if (s.pattern != style::Pattern::Dither) ImGui::SliderFloat("Angle", &s.patternAngle, -90.0f, 90.0f, "%.0f deg");
            ImGui::SliderFloat("Contrast", &s.patternContrast, 0.1f, 4.0f);
            ImGui::SliderFloat("Bias", &s.patternBias, -0.5f, 1.0f);
            ImGui::Checkbox("In the lights", &s.patternInLights);
            ImGui::SameLine();
            ImGui::ColorEdit3("Ink", &s.inkColor.x, ImGuiColorEditFlags_NoInputs);
        }
    }
    if (ImGui::CollapsingHeader("Highlights")) {
        ImGui::SliderFloat("Specular", &s.specular, 0.0f, 1.0f);
        ImGui::SliderFloat("Spec size", &s.specSize, 0.0f, 1.0f);
        ImGui::ColorEdit3("Spec color", &s.specColor.x, ImGuiColorEditFlags_NoInputs);
        ImGui::SliderFloat("Rim", &s.rim, 0.0f, 1.0f);
        ImGui::SliderFloat("Rim width", &s.rimWidth, 0.0f, 1.0f);
        ImGui::ColorEdit3("Rim color", &s.rimColor.x, ImGuiColorEditFlags_NoInputs);
    }
    if (ImGui::CollapsingHeader("Glow")) {
        ImGui::SliderFloat("Glow", &s.glow, 0.0f, 4.0f);
        ImGui::SliderFloat("Falloff", &s.glowPower, 0.5f, 8.0f);
        ImGui::ColorEdit3("Glow color", &s.glowColor.x, ImGuiColorEditFlags_NoInputs);
        ImGui::SliderFloat("Opacity", &s.opacity, 0.0f, 1.0f);
    }
    if (ImGui::CollapsingHeader("Outline")) {
        ImGui::Checkbox("Enabled", &s.outline);
        ImGui::SameLine();
        ImGui::ColorEdit3("Line color", &s.outlineColor.x, ImGuiColorEditFlags_NoInputs);
        ImGui::SliderFloat("Width", &s.outlineWidth, 0.5f, 6.0f, "%.1f px");
        ImGui::SliderFloat("Depth edges", &s.depthSensitivity, 0.0f, 4.0f);
        ImGui::SliderFloat("Crease edges", &s.normalSensitivity, 0.0f, 4.0f);
        ImGui::DragFloat2("Offset", &s.outlineOffset.x, 0.1f, -20.0f, 20.0f, "%.1f px");
        help("Shifts the line plate, like a print that's out of register.");
    }
    if (ImGui::CollapsingHeader("Post")) {
        ImGui::ColorEdit3("Background", &s.background.x, ImGuiColorEditFlags_NoInputs);
        ImGui::SliderFloat("Paper grain", &s.paperGrain, 0.0f, 0.5f);
        ImGui::SliderFloat("Color shift", &s.colorShift, 0.0f, 8.0f, "%.1f px");
        ImGui::SliderFloat("Scanlines", &s.scanlines, 0.0f, 1.0f);
        ImGui::SliderFloat("Line spacing", &s.scanlineSpacing, 2.0f, 12.0f, "%.0f px");
        ImGui::SliderFloat("Vignette", &s.vignette, 0.0f, 1.0f);
    }
    ImGui::PopID();
}

void sceneEditor(App& app) {
    SceneSettings& sc = app.scene;
    Transform& xf = app.doc.transform;

    if (ImGui::CollapsingHeader("Model", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Text("%s  (%zu tris, %zu draws)", app.model.name.c_str(), app.model.triangleCount, app.model.primitives.size());
        if (ImGui::Button("Sphere")) setModel(app, scene::makeSphere());
        ImGui::SameLine();
        if (ImGui::Button("Torus")) setModel(app, scene::makeTorus());
        ImGui::SameLine();
        if (ImGui::Button("Cube")) setModel(app, scene::makeCube());
        ImGui::InputText("##modelpath", app.modelPath, sizeof app.modelPath);
        ImGui::SameLine();
        if (ImGui::Button("Open")) loadModelFile(app, app.modelPath);
        ImGui::TextDisabled("Or drag a .glb / .gltf onto the window.");
    }
    if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Gizmo", &sc.showGizmo);
        ImGui::SameLine();
        ImGui::RadioButton("Move (W)", &sc.gizmoOperation, 0);
        ImGui::SameLine();
        ImGui::RadioButton("Rotate (E)", &sc.gizmoOperation, 1);
        ImGui::SameLine();
        ImGui::RadioButton("Scale (R)", &sc.gizmoOperation, 2);
        ImGui::DragFloat3("Translate", &xf.translate.x, 0.01f);
        ImGui::DragFloat3("Rotate", &xf.rotateDeg.x, 0.5f, -360.0f, 360.0f, "%.1f");
        ImGui::DragFloat3("Scale", &xf.scale.x, 0.01f, 0.01f, 100.0f, "%.2f");
        if (ImGui::Button("Reset")) xf = Transform{};
        ImGui::SameLine();
        if (ImGui::Button("Frame (F)")) frameModel(app);
    }
    if (ImGui::CollapsingHeader("Light")) {
        ImGui::SliderFloat("Azimuth", &sc.lightAzimuth, -180.0f, 180.0f, "%.0f deg");
        ImGui::SliderFloat("Elevation", &sc.lightElevation, -89.0f, 89.0f, "%.0f deg");
        ImGui::SliderFloat("Intensity", &sc.lightIntensity, 0.0f, 10.0f);
        ImGui::ColorEdit3("Light color", &sc.lightColor.x, ImGuiColorEditFlags_NoInputs);
        ImGui::SameLine();
        ImGui::ColorEdit3("Sky", &sc.skyColor.x, ImGuiColorEditFlags_NoInputs);
        ImGui::SameLine();
        ImGui::ColorEdit3("Ground", &sc.groundColor.x, ImGuiColorEditFlags_NoInputs);
    }
    if (ImGui::CollapsingHeader("Turntable")) {
        ImGui::Checkbox("Spin (Space)", &sc.turntable);
        ImGui::SliderFloat("Speed", &sc.turntableSpeed, -180.0f, 180.0f, "%.0f deg/s");
        ImGui::SliderFloat("Step rate", &sc.turntableFps, 0.0f, 30.0f, sc.turntableFps < 0.5f ? "smooth" : "%.0f fps");
        help("12 fps steps the rotation like animation drawn 'on twos'.");
    }
    if (ImGui::CollapsingHeader("Compare")) {
        ImGui::Checkbox("Split screen (C)", &sc.compare);
        const auto& list = style::presets();
        const char* other = sc.compareWith < 0 ? "Reference shading" : list[size_t(sc.compareWith)].name.c_str();
        if (ImGui::BeginCombo("Right side", other)) {
            if (ImGui::Selectable("Reference shading", sc.compareWith < 0)) sc.compareWith = -1;
            for (size_t i = 0; i < list.size(); ++i)
                if (ImGui::Selectable(list[i].name.c_str(), sc.compareWith == int(i))) sc.compareWith = int(i);
            ImGui::EndCombo();
        }
        ImGui::SliderFloat("Divider", &sc.split, 0.05f, 0.95f);
    }
}

}  // namespace

void drawPanel(App& app) {
    ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(380, 0), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(ImVec2(300, 200), ImVec2(600, ImGui::GetIO().DisplaySize.y - 20));
    ImGui::Begin("Lookdev");

    int view = app.doc.stylized ? 0 : 1;
    ImGui::RadioButton("Stylized", &view, 0);
    ImGui::SameLine();
    ImGui::RadioButton("Reference", &view, 1);
    ImGui::SameLine();
    ImGui::TextDisabled("(Tab)");
    app.doc.stylized = view == 0;

    if (ImGui::BeginTabBar("tabs")) {
        if (ImGui::BeginTabItem(app.doc.stylized ? "Style" : "Shading")) {
            if (app.doc.stylized) {
                styleEditor(app);
            } else {
                enumCombo("Mode", app.doc.referenceMode);
                ImGui::SliderFloat("Exposure", &app.scene.exposure, 0.1f, 4.0f, "%.2f", ImGuiSliderFlags_Logarithmic);
                if (app.doc.referenceMode == render::ReferenceMode::BlinnPhong) {
                    ImGui::SliderFloat("Shininess", &app.scene.shininess, 1.0f, 256.0f, "%.0f", ImGuiSliderFlags_Logarithmic);
                    ImGui::SliderFloat("Specular", &app.scene.specular, 0.0f, 1.0f);
                }
                ImGui::ColorEdit3("Background", &app.scene.referenceBackground.x, ImGuiColorEditFlags_NoInputs);
                ImGui::Checkbox("Cull back faces", &app.scene.cullBackFaces);
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Scene")) {
            sceneEditor(app);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::Separator();
    const ImGuiIO& io = ImGui::GetIO();
    ImGui::Text("%.0f fps  %.2f ms", io.Framerate, 1000.0f / io.Framerate);
    ImGui::SameLine();
    if (ImGui::SmallButton("Reload shaders (F5)")) reloadShaders(app);
    ImGui::TextDisabled("LMB orbit  RMB/MMB pan  wheel zoom");
    if (!app.status.empty()) ImGui::TextWrapped("%s", app.status.c_str());
    ImGui::End();
}

void drawOverlay(App& app) {
    if (!app.scene.compare) return;
    const ImGuiIO& io = ImGui::GetIO();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    float x = app.scene.split * io.DisplaySize.x;
    bool hot = app.draggingSplit || (std::abs(io.MousePos.x - x) < 6.0f && !io.WantCaptureMouse);
    dl->AddLine(ImVec2(x, 0), ImVec2(x, io.DisplaySize.y), hot ? IM_COL32(255, 255, 255, 255) : IM_COL32(255, 255, 255, 140),
                hot ? 3.0f : 1.5f);

    const auto& list = style::presets();
    const char* left = app.doc.stylized ? app.doc.style.name.c_str() : render::toString(app.doc.referenceMode);
    const char* right = app.scene.compareWith < 0 ? "Reference" : list[size_t(app.scene.compareWith)].name.c_str();
    auto tag = [&](float px, const char* text, bool alignRight) {
        ImVec2 size = ImGui::CalcTextSize(text);
        float tx = alignRight ? px - size.x - 14.0f : px + 14.0f;
        float ty = io.DisplaySize.y - size.y - 18.0f;
        dl->AddRectFilled(ImVec2(tx - 6, ty - 4), ImVec2(tx + size.x + 6, ty + size.y + 4), IM_COL32(0, 0, 0, 160), 4.0f);
        dl->AddText(ImVec2(tx, ty), IM_COL32(255, 255, 255, 230), text);
    };
    tag(x, left, true);
    tag(x, right, false);
}

}  // namespace ui
