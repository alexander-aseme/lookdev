// The style shader: every look is a combination of these layers, driven by
// uniforms (see src/style/style.h). Order: bands -> pattern -> highlights -> glow.
// Colors are authored in display space, so there is no tone mapping here.

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in vec3 vObjPos;
in vec3 vObjNormal;

uniform vec4 uBaseColor;
uniform sampler2D uBaseColorTex;
uniform int uHasTexture;

uniform mat4 uView;
uniform vec3 uCameraPos;
uniform vec3 uLightDir;

// Bands
uniform int uBands;
uniform vec3 uBandColors[4];
uniform float uBandSoftness;
uniform float uBandOffset;
uniform float uWrap;
uniform int uColorSource;       // 0 palette, 1 model color x band

// Pattern
uniform int uPattern;           // 0 none, 1 dots, 2 lines, 3 crosshatch, 4 dither
uniform int uPatternSpace;      // 0 screen, 1 anchored, 2 object
uniform float uPatternScale;
uniform float uPatternAngle;    // radians
uniform float uPatternContrast;
uniform float uPatternBias;
uniform int uPatternInLights;
uniform vec3 uInkColor;
uniform vec2 uAnchorPx;         // model center on screen, in pixels
uniform float uAnchorZoom;      // model's on-screen size relative to the default framing

// Highlights
uniform float uSpecular;
uniform float uSpecSize;
uniform vec3 uSpecColor;
uniform float uRim;
uniform float uRimWidth;
uniform vec3 uRimColor;

// Glow and opacity
uniform float uGlow;
uniform float uGlowPower;
uniform vec3 uGlowColor;
uniform float uOpacity;

layout(location = 0) out vec4 fragColor;   // premultiplied alpha
layout(location = 1) out vec4 fragNormal;

// Antialiased step: about one pixel wide whatever the pattern scale.
float aastep(float edge, float x) {
    float w = max(fwidth(x), 1e-5) * 0.75;
    return smoothstep(edge - w, edge + w, x);
}

mat2 rotation(float a) {
    float c = cos(a), s = sin(a);
    return mat2(c, s, -s, c);
}

// Where pattern cells live. This choice decides whether marks slide over the
// surface when things move (screen), follow the model as a whole (anchored),
// or stick to the surface at the cost of stretching (object).
vec2 patternCoord() {
    if (uPatternSpace == 0) return gl_FragCoord.xy / uPatternScale;
    if (uPatternSpace == 1) return (gl_FragCoord.xy - uAnchorPx) / (uPatternScale * uAnchorZoom);
    // Object: project onto the plane facing the dominant normal axis.
    vec3 an = abs(normalize(vObjNormal));
    vec3 p = vObjPos * (100.0 / uPatternScale);
    if (an.x > an.y && an.x > an.z) return p.yz;
    if (an.y > an.z) return p.xz;
    return p.xy;
}

float dots(vec2 q, float coverage) {
    vec2 cell = fract(q) - 0.5;
    float radius = sqrt(coverage / 3.14159);   // dot area == coverage
    return 1.0 - aastep(radius, length(cell));
}

float lines(float coord, float coverage) {
    float d = abs(fract(coord) - 0.5) * 2.0;   // 0 on the line's center, 1 between lines
    return 1.0 - aastep(coverage, d);
}

float bayer4(vec2 p) {
    ivec2 c = ivec2(mod(floor(p), 4.0));
    int i = c.y * 4 + c.x;
    const float m[16] = float[16](0.0, 8.0, 2.0, 10.0, 12.0, 4.0, 14.0, 6.0,
                                  3.0, 11.0, 1.0, 9.0, 15.0, 7.0, 13.0, 5.0);
    return (m[i] + 0.5) / 16.0;
}

float patternInk(float coverage) {
    // Derivatives (fwidth) must run on every pixel, so no early-outs on per-pixel values.
    if (uPattern == 0) return 0.0;
    float present = step(0.001, coverage);
    vec2 p = patternCoord();
    if (uPattern == 4) return step(bayer4(p), coverage) * present;  // dither ignores the angle
    vec2 q = rotation(uPatternAngle) * p;
    if (uPattern == 1) return dots(q, coverage) * present;
    if (uPattern == 2) return lines(q.y, coverage) * present;
    // Crosshatch: one set of lines, then a second set across it in darker areas.
    float first = lines(q.y, min(coverage * 1.6, 1.0) * 0.5);
    float second = lines(q.x, max(coverage - 0.45, 0.0) * 0.9) * step(0.45, coverage);
    return max(first, second) * present;
}

void main() {
    vec3 n = normalize(vNormal);
    if (!gl_FrontFacing) n = -n;
    fragNormal = vec4(normalize(mat3(uView) * n) * 0.5 + 0.5, 1.0);

    vec3 v = normalize(uCameraPos - vWorldPos);
    vec3 l = uLightDir;
    float NoL = dot(n, l);
    float light = clamp((NoL + uWrap) / (1.0 + uWrap) + uBandOffset, 0.0, 1.0);

    // --- Bands: quantize the light, antialias (or soften) each boundary.
    float t = min(light, 0.9999) * float(uBands);
    int band = int(floor(t));
    int below = max(band - 1, 0);
    float soft = max(uBandSoftness, fwidth(t));
    float blend = band == 0 ? 1.0 : smoothstep(0.0, soft, fract(t));
    vec3 color = mix(uBandColors[below], uBandColors[band], blend);
    if (uColorSource == 1) {
        vec4 albedo = uBaseColor;
        if (uHasTexture != 0) albedo *= texture(uBaseColorTex, vUV);
        color *= pow(albedo.rgb, vec3(1.0 / 2.2));   // texture is linear; palette is display space
    }

    // --- Pattern: ink coverage follows the light, so marks grow into the shadows.
    float coverage = uPatternInLights != 0 ? light : 1.0 - light;
    coverage = clamp(coverage * uPatternContrast - uPatternBias, 0.0, 1.0);
    color = mix(color, uInkColor, patternInk(coverage));

    // --- Highlights: hard specular blob and rim.
    float facing = 1.0 - max(dot(n, v), 0.0);
    if (uSpecular > 0.0) {
        float NoH = dot(n, normalize(l + v));
        float edge = mix(0.998, 0.90, uSpecSize);
        color = mix(color, uSpecColor, aastep(edge, NoH) * step(0.0, NoL) * uSpecular);
    }
    if (uRim > 0.0) color = mix(color, uRimColor, aastep(1.0 - uRimWidth, facing) * uRim);

    // --- Glow: soft fresnel emission; also makes thin edges more opaque.
    float glow = pow(facing, uGlowPower) * uGlow;
    color += uGlowColor * glow;
    float alpha = clamp(uOpacity + glow * 0.6, 0.0, 1.0);

    fragColor = vec4(color * alpha, alpha);
}
