#include "style/style_io.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

#include <nlohmann/json.hpp>

namespace style {
namespace {

using nlohmann::json;

// Four decimals: readable files (0.2, not 0.20000000298), plenty for colors and sliders.
double r(float v) { return std::round(double(v) * 10000.0) / 10000.0; }
json vec(const glm::vec3& v) { return json::array({r(v.x), r(v.y), r(v.z)}); }
json vec(const glm::vec2& v) { return json::array({r(v.x), r(v.y)}); }

// Reads `key` into `v` only if present and well-formed, so defaults survive.
void read(const json& j, const char* key, float& v) {
    if (auto it = j.find(key); it != j.end() && it->is_number()) v = it->get<float>();
}
void read(const json& j, const char* key, int& v) {
    if (auto it = j.find(key); it != j.end() && it->is_number_integer()) v = it->get<int>();
}
void read(const json& j, const char* key, bool& v) {
    if (auto it = j.find(key); it != j.end() && it->is_boolean()) v = it->get<bool>();
}
void read(const json& j, const char* key, std::string& v) {
    if (auto it = j.find(key); it != j.end() && it->is_string()) v = it->get<std::string>();
}
template <int N>
void read(const json& j, const char* key, glm::vec<N, float>& v) {
    auto it = j.find(key);
    if (it == j.end() || !it->is_array() || it->size() != N) return;
    for (int i = 0; i < N; ++i)
        if ((*it)[size_t(i)].is_number()) v[i] = (*it)[size_t(i)].get<float>();
}
// Enums are stored by name, so reordering the enum never breaks files.
template <typename E>
void readEnum(const json& j, const char* key, E& v) {
    auto it = j.find(key);
    if (it == j.end() || !it->is_string()) return;
    for (int i = 0; i < int(E::Count); ++i)
        if (*it == toString(E(i))) { v = E(i); return; }
}

}  // namespace

std::string toJson(const Style& s) {
    json bands = json::array();
    for (int i = 0; i < kMaxBands; ++i) bands.push_back(vec(s.bandColors[size_t(i)]));
    json j = {
        {"format", "lookdev-style"},
        {"version", kFormatVersion},
        {"name", s.name},
        {"bands", {{"count", s.bands}, {"colors", bands}, {"softness", r(s.bandSoftness)},
                   {"offset", r(s.bandOffset)}, {"wrap", r(s.wrapLighting)}, {"colorSource", toString(s.colorSource)}}},
        {"pattern", {{"type", toString(s.pattern)}, {"space", toString(s.patternSpace)}, {"scale", r(s.patternScale)},
                     {"angle", r(s.patternAngle)}, {"contrast", r(s.patternContrast)}, {"bias", r(s.patternBias)},
                     {"inLights", s.patternInLights}, {"ink", vec(s.inkColor)}}},
        {"highlights", {{"specular", r(s.specular)}, {"specSize", r(s.specSize)}, {"specColor", vec(s.specColor)},
                        {"rim", r(s.rim)}, {"rimWidth", r(s.rimWidth)}, {"rimColor", vec(s.rimColor)}}},
        {"glow", {{"strength", r(s.glow)}, {"power", r(s.glowPower)}, {"color", vec(s.glowColor)}, {"opacity", r(s.opacity)}}},
        {"outline", {{"enabled", s.outline}, {"width", r(s.outlineWidth)}, {"color", vec(s.outlineColor)},
                     {"depth", r(s.depthSensitivity)}, {"normal", r(s.normalSensitivity)}, {"offset", vec(s.outlineOffset)}}},
        {"post", {{"background", vec(s.background)}, {"paperGrain", r(s.paperGrain)}, {"colorShift", r(s.colorShift)},
                  {"scanlines", r(s.scanlines)}, {"scanlineSpacing", r(s.scanlineSpacing)}, {"vignette", r(s.vignette)}}},
    };
    return j.dump(2);
}

bool fromJson(const std::string& text, Style& out, std::string& error) {
    json j = json::parse(text, nullptr, /*allow_exceptions=*/false);
    if (j.is_discarded() || !j.is_object()) { error = "Not valid JSON"; return false; }
    if (j.value("format", "") != "lookdev-style") { error = "Not a lookdev style file"; return false; }
    if (int v = j.value("version", 0); v < 1 || v > kFormatVersion) {
        error = "Unsupported style file version " + std::to_string(v);
        return false;
    }

    Style s;  // start from defaults: absent fields keep them
    read(j, "name", s.name);
    const json empty = json::object();
    auto section = [&](const char* k) -> const json& {
        auto it = j.find(k);
        return it != j.end() && it->is_object() ? *it : empty;
    };

    const json& b = section("bands");
    read(b, "count", s.bands);
    s.bands = std::clamp(s.bands, 1, kMaxBands);
    if (auto it = b.find("colors"); it != b.end() && it->is_array())
        for (size_t i = 0; i < it->size() && i < size_t(kMaxBands); ++i) {
            json wrap = {{"c", (*it)[i]}};
            read(wrap, "c", s.bandColors[i]);
        }
    read(b, "softness", s.bandSoftness);
    read(b, "offset", s.bandOffset);
    read(b, "wrap", s.wrapLighting);
    readEnum(b, "colorSource", s.colorSource);

    const json& p = section("pattern");
    readEnum(p, "type", s.pattern);
    readEnum(p, "space", s.patternSpace);
    read(p, "scale", s.patternScale);
    read(p, "angle", s.patternAngle);
    read(p, "contrast", s.patternContrast);
    read(p, "bias", s.patternBias);
    read(p, "inLights", s.patternInLights);
    read(p, "ink", s.inkColor);

    const json& h = section("highlights");
    read(h, "specular", s.specular);
    read(h, "specSize", s.specSize);
    read(h, "specColor", s.specColor);
    read(h, "rim", s.rim);
    read(h, "rimWidth", s.rimWidth);
    read(h, "rimColor", s.rimColor);

    const json& g = section("glow");
    read(g, "strength", s.glow);
    read(g, "power", s.glowPower);
    read(g, "color", s.glowColor);
    read(g, "opacity", s.opacity);

    const json& o = section("outline");
    read(o, "enabled", s.outline);
    read(o, "width", s.outlineWidth);
    read(o, "color", s.outlineColor);
    read(o, "depth", s.depthSensitivity);
    read(o, "normal", s.normalSensitivity);
    read(o, "offset", s.outlineOffset);

    const json& q = section("post");
    read(q, "background", s.background);
    read(q, "paperGrain", s.paperGrain);
    read(q, "colorShift", s.colorShift);
    read(q, "scanlines", s.scanlines);
    read(q, "scanlineSpacing", s.scanlineSpacing);
    read(q, "vignette", s.vignette);

    out = std::move(s);
    return true;
}

bool saveFile(const Style& s, const std::string& path, std::string& error) {
    std::ofstream f(path, std::ios::binary);
    if (!f) { error = "Cannot write " + path; return false; }
    f << toJson(s) << '\n';
    return bool(f);
}

bool loadFile(const std::string& path, Style& out, std::string& error) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { error = "Cannot read " + path; return false; }
    std::stringstream ss;
    ss << f.rdbuf();
    return fromJson(ss.str(), out, error);
}

}  // namespace style
