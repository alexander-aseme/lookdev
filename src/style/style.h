#pragma once
// A rendering style is plain data: a stack of layers (bands, pattern, highlights,
// glow, outline, post) whose parameters are uniforms of one shader pair. Every
// look in the app is a preset of this struct, so new looks need no new code,
// and styles can be saved, loaded, diffed and undone like any other document.
//
// No OpenGL in here, so it is unit tested without a GPU.

#include <array>
#include <string>
#include <vector>

#include <glm/glm.hpp>

namespace style {

enum class Pattern : int { None, Dots, Lines, Crosshatch, Dither, Count };
// Where the pattern lives. Screen: fixed to pixels (slides over a moving model).
// Anchored: follows the model's projected position and size (stable under
// zoom and pan). Object: fixed to the surface (stable always, but stretches).
enum class PatternSpace : int { Screen, Anchored, Object, Count };
enum class ColorSource : int { Palette, Texture, Count };

inline constexpr int kMaxBands = 4;

struct Style {
    std::string name = "Untitled";

    // --- Bands: lighting snapped into hard tones, darkest first.
    int bands = 3;
    std::array<glm::vec3, kMaxBands> bandColors{
        glm::vec3(0.10f, 0.10f, 0.14f), glm::vec3(0.45f, 0.45f, 0.52f),
        glm::vec3(0.85f, 0.85f, 0.88f), glm::vec3(1.0f, 1.0f, 1.0f)};
    float bandSoftness = 0.0f;     // 0 = hard edge
    float bandOffset = 0.0f;       // shifts every threshold (more light / more shadow)
    float wrapLighting = 0.2f;     // half-Lambert-style wrap: softens the terminator
    ColorSource colorSource = ColorSource::Palette;  // Texture: model color x band brightness

    // --- Pattern: ink marks whose coverage follows the lighting.
    Pattern pattern = Pattern::None;
    PatternSpace patternSpace = PatternSpace::Anchored;
    float patternScale = 8.0f;     // cell size in pixels (screen/anchored) or 1/100 model units (object)
    float patternAngle = 45.0f;    // degrees
    float patternContrast = 1.5f;  // how fast coverage grows into the shadows
    float patternBias = 0.1f;      // coverage removed everywhere (keeps lights clean)
    bool patternInLights = false;  // draw marks in the lit areas instead of the shadows
    glm::vec3 inkColor{0.05f, 0.05f, 0.08f};

    // --- Highlights.
    float specular = 0.0f;         // 0 = off, else strength of the hard highlight
    float specSize = 0.15f;        // 0..1, bigger = larger blob
    glm::vec3 specColor{1.0f};
    float rim = 0.0f;              // 0 = off
    float rimWidth = 0.3f;
    glm::vec3 rimColor{1.0f};

    // --- Glow: soft fresnel emission, plus overall opacity (holograms, ghosts).
    float glow = 0.0f;
    float glowPower = 2.5f;
    glm::vec3 glowColor{0.3f, 0.8f, 1.0f};
    float opacity = 1.0f;

    // --- Outline: ink lines from depth and normal edges (post pass).
    bool outline = true;
    float outlineWidth = 1.5f;     // pixels
    glm::vec3 outlineColor{0.02f, 0.02f, 0.03f};
    float depthSensitivity = 1.0f;
    float normalSensitivity = 1.0f;
    glm::vec2 outlineOffset{0.0f}; // pixels; misregistered ink when non-zero

    // --- Post.
    glm::vec3 background{0.92f, 0.90f, 0.84f};
    float paperGrain = 0.0f;
    float colorShift = 0.0f;       // red/blue channel offset towards the edges, in pixels
    float scanlines = 0.0f;        // strength, on the model only
    float scanlineSpacing = 4.0f;  // pixels
    float vignette = 0.0f;

    bool operator==(const Style&) const = default;
};

// The built-in looks, in display order.
const std::vector<Style>& presets();

// Lookup by name (case-sensitive); nullptr if there is none.
const Style* findPreset(const std::string& name);

const char* toString(Pattern p);
const char* toString(PatternSpace s);
const char* toString(ColorSource c);

}  // namespace style
