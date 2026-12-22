#include "style/style.h"

namespace style {
namespace {

using glm::vec2;
using glm::vec3;

std::vector<Style> makePresets() {
    std::vector<Style> out;

    {   // Comic print: three hard tones, halftone dots in the midtones, offset ink.
        Style s;
        s.name = "Ink & Dots";
        s.bands = 3;
        s.bandColors = {vec3(0.20f, 0.07f, 0.32f), vec3(0.86f, 0.24f, 0.52f), vec3(1.0f, 0.84f, 0.36f), vec3(1.0f)};
        s.wrapLighting = 0.15f;
        s.pattern = Pattern::Dots;
        s.patternSpace = PatternSpace::Anchored;
        s.patternScale = 7.0f;
        s.patternContrast = 1.7f;
        s.patternBias = 0.2f;
        s.inkColor = vec3(0.16f, 0.04f, 0.26f);
        s.specular = 1.0f;
        s.specSize = 0.08f;
        s.specColor = vec3(1.0f, 0.98f, 0.9f);
        s.outlineWidth = 1.6f;
        s.outlineColor = vec3(0.08f, 0.02f, 0.12f);
        s.background = vec3(0.96f, 0.93f, 0.85f);
        s.paperGrain = 0.08f;
        s.colorShift = 2.0f;
        out.push_back(s);
    }
    {   // Pencil on paper: pale tones, crosshatching that thickens into the shadows.
        Style s;
        s.name = "Graphite";
        s.bands = 3;
        s.bandColors = {vec3(0.70f, 0.70f, 0.72f), vec3(0.86f, 0.86f, 0.85f), vec3(0.97f, 0.96f, 0.93f), vec3(1.0f)};
        s.bandSoftness = 0.3f;
        s.wrapLighting = 0.3f;
        s.pattern = Pattern::Crosshatch;
        s.patternSpace = PatternSpace::Anchored;
        s.patternScale = 5.0f;
        s.patternAngle = 30.0f;
        s.patternContrast = 1.8f;
        s.patternBias = 0.05f;
        s.inkColor = vec3(0.22f, 0.24f, 0.32f);
        s.outlineWidth = 1.2f;
        s.outlineColor = vec3(0.22f, 0.22f, 0.28f);
        s.background = vec3(0.97f, 0.96f, 0.93f);
        s.paperGrain = 0.12f;
        out.push_back(s);
    }
    {   // Black and white: near-black body, hard white highlights and rim.
        Style s;
        s.name = "Noir";
        s.bands = 2;
        s.bandColors = {vec3(0.015f), vec3(0.09f), vec3(1.0f), vec3(1.0f)};
        s.bandOffset = -0.15f;
        s.specular = 1.0f;
        s.specSize = 0.22f;
        s.rim = 1.0f;
        s.rimWidth = 0.22f;
        s.outlineWidth = 2.0f;
        s.outlineColor = vec3(0.0f);
        s.background = vec3(0.86f, 0.85f, 0.82f);
        s.paperGrain = 0.06f;
        s.vignette = 0.3f;
        out.push_back(s);
    }
    {   // Screen-printed poster: four flat inks with the line plate out of register.
        Style s;
        s.name = "Misprint";
        s.bands = 4;
        s.bandColors = {vec3(0.10f, 0.16f, 0.30f), vec3(0.84f, 0.19f, 0.17f), vec3(0.93f, 0.79f, 0.58f), vec3(0.98f, 0.95f, 0.86f)};
        s.wrapLighting = 0.25f;
        s.pattern = Pattern::Lines;
        s.patternSpace = PatternSpace::Screen;
        s.patternScale = 4.0f;
        s.patternAngle = 0.0f;
        s.patternContrast = 1.2f;
        s.patternBias = 0.45f;
        s.inkColor = vec3(0.10f, 0.16f, 0.30f);
        s.outlineWidth = 2.2f;
        s.outlineColor = vec3(0.10f, 0.16f, 0.30f);
        s.outlineOffset = vec2(4.0f, -3.0f);
        s.background = vec3(0.95f, 0.92f, 0.84f);
        s.paperGrain = 0.1f;
        s.colorShift = 1.5f;
        out.push_back(s);
    }
    {   // Projected light: see-through body, fresnel glow and scanlines.
        Style s;
        s.name = "Hologram";
        s.bands = 2;
        s.bandColors = {vec3(0.02f, 0.10f, 0.14f), vec3(0.06f, 0.32f, 0.42f), vec3(1.0f), vec3(1.0f)};
        s.glow = 1.6f;
        s.glowPower = 2.0f;
        s.glowColor = vec3(0.35f, 0.9f, 1.0f);
        s.opacity = 0.35f;
        s.outline = false;
        s.background = vec3(0.02f, 0.03f, 0.05f);
        s.colorShift = 1.0f;
        s.scanlines = 0.6f;
        s.scanlineSpacing = 4.0f;
        s.vignette = 0.5f;
        out.push_back(s);
    }
    {   // Big light dots over cool flat tones.
        Style s;
        s.name = "Pop Dots";
        s.bands = 3;
        s.bandColors = {vec3(0.10f, 0.40f, 0.46f), vec3(0.40f, 0.80f, 0.68f), vec3(0.93f, 0.95f, 0.58f), vec3(1.0f)};
        s.pattern = Pattern::Dots;
        s.patternSpace = PatternSpace::Anchored;
        s.patternScale = 12.0f;
        s.patternContrast = 1.3f;
        s.patternBias = 0.25f;
        s.patternInLights = true;
        s.inkColor = vec3(1.0f, 1.0f, 0.82f);
        s.outlineWidth = 1.5f;
        s.outlineColor = vec3(0.04f, 0.16f, 0.18f);
        s.background = vec3(0.13f, 0.13f, 0.15f);
        out.push_back(s);
    }
    {   // One-bit ordered dithering.
        Style s;
        s.name = "Bitmap";
        s.bands = 1;
        s.bandColors = {vec3(0.96f), vec3(1.0f), vec3(1.0f), vec3(1.0f)};
        s.wrapLighting = 0.1f;
        s.pattern = Pattern::Dither;
        s.patternSpace = PatternSpace::Screen;
        s.patternScale = 3.0f;
        s.patternContrast = 1.2f;
        s.patternBias = 0.0f;
        s.inkColor = vec3(0.02f);
        s.outlineWidth = 1.0f;
        s.outlineColor = vec3(0.02f);
        s.background = vec3(0.13f, 0.13f, 0.15f);
        out.push_back(s);
    }
    {   // Technical drawing: light hatching on blue paper.
        Style s;
        s.name = "Drafting";
        s.bands = 2;
        s.bandColors = {vec3(0.17f, 0.29f, 0.56f), vec3(0.24f, 0.39f, 0.70f), vec3(1.0f), vec3(1.0f)};
        s.pattern = Pattern::Lines;
        s.patternSpace = PatternSpace::Anchored;
        s.patternScale = 4.0f;
        s.patternAngle = 45.0f;
        s.patternContrast = 1.4f;
        s.patternBias = 0.15f;
        s.inkColor = vec3(0.72f, 0.83f, 1.0f);
        s.outlineWidth = 1.2f;
        s.outlineColor = vec3(0.86f, 0.93f, 1.0f);
        s.background = vec3(0.12f, 0.21f, 0.44f);
        s.paperGrain = 0.05f;
        out.push_back(s);
    }
    {   // Classic two-tone cel shading that keeps the model's own colors.
        Style s;
        s.name = "Cel";
        s.bands = 2;
        s.bandColors = {vec3(0.45f, 0.45f, 0.55f), vec3(1.0f), vec3(1.0f), vec3(1.0f)};
        s.colorSource = ColorSource::Texture;
        s.specular = 0.8f;
        s.specSize = 0.1f;
        s.rim = 0.5f;
        s.rimWidth = 0.25f;
        s.outlineWidth = 1.5f;
        s.outlineColor = vec3(0.05f, 0.04f, 0.06f);
        s.background = vec3(0.20f, 0.22f, 0.26f);
        out.push_back(s);
    }
    {   // Icy tones with a bright rim.
        Style s;
        s.name = "Frost";
        s.bands = 3;
        s.bandColors = {vec3(0.09f, 0.32f, 0.42f), vec3(0.30f, 0.74f, 0.80f), vec3(0.82f, 0.98f, 0.98f), vec3(1.0f)};
        s.bandSoftness = 0.08f;
        s.specular = 0.8f;
        s.specSize = 0.12f;
        s.rim = 1.0f;
        s.rimWidth = 0.35f;
        s.rimColor = vec3(0.95f, 1.0f, 1.0f);
        s.outlineWidth = 1.0f;
        s.outlineColor = vec3(0.04f, 0.18f, 0.24f);
        s.background = vec3(0.12f, 0.13f, 0.15f);
        out.push_back(s);
    }
    return out;
}

}  // namespace

const std::vector<Style>& presets() {
    static const std::vector<Style> list = makePresets();
    return list;
}

const Style* findPreset(const std::string& name) {
    for (const auto& s : presets())
        if (s.name == name) return &s;
    return nullptr;
}

const char* toString(Pattern p) {
    switch (p) {
        case Pattern::None: return "None";
        case Pattern::Dots: return "Dots";
        case Pattern::Lines: return "Lines";
        case Pattern::Crosshatch: return "Crosshatch";
        case Pattern::Dither: return "Dither";
        default: return "?";
    }
}

const char* toString(PatternSpace s) {
    switch (s) {
        case PatternSpace::Screen: return "Screen";
        case PatternSpace::Anchored: return "Anchored";
        case PatternSpace::Object: return "Object";
        default: return "?";
    }
}

const char* toString(ColorSource c) {
    switch (c) {
        case ColorSource::Palette: return "Palette";
        case ColorSource::Texture: return "Model color";
        default: return "?";
    }
}

}  // namespace style
