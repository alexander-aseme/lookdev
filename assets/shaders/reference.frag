// Reference shading to compare styles against: Blinn-Phong, physically based
// (GGX), and debug views. Writes color + view-space normal for the post pass.

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in vec3 vObjPos;
in vec3 vObjNormal;

uniform vec4 uBaseColor;
uniform sampler2D uBaseColorTex;
uniform int uHasTexture;
uniform float uMetallic;
uniform float uRoughness;
uniform sampler2D uMetalRoughTex;   // glTF: G = roughness, B = metallic
uniform int uHasMetalRough;

uniform mat4 uView;
uniform vec3 uCameraPos;
uniform vec3 uLightDir;     // towards the light
uniform vec3 uLightColor;   // color x intensity
uniform vec3 uSkyColor;
uniform vec3 uGroundColor;
uniform float uShininess;
uniform float uSpecular;
uniform float uExposure;
uniform int uMode;          // 0 Blinn-Phong, 1 PBR, 2 base color, 3 normals, 4 UVs

layout(location = 0) out vec4 fragColor;
layout(location = 1) out vec4 fragNormal;

const float PI = 3.14159265;

vec3 toSrgb(vec3 c) { return pow(clamp(c, 0.0, 1.0), vec3(1.0 / 2.2)); }

// ACES filmic curve (Narkowicz 2015 fit).
vec3 tonemap(vec3 x) {
    x *= uExposure;
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

float distributionGGX(float NoH, float a) {
    float a2 = a * a;
    float d = NoH * NoH * (a2 - 1.0) + 1.0;
    return a2 / (PI * d * d);
}
float visibilitySmith(float NoV, float NoL, float a) {  // height-correlated approximation
    float k = a * 0.5;
    return 0.25 / ((NoV * (1.0 - k) + k) * (NoL * (1.0 - k) + k));
}
vec3 fresnelSchlick(float VoH, vec3 f0) { return f0 + (1.0 - f0) * pow(1.0 - VoH, 5.0); }

void main() {
    vec3 n = normalize(vNormal);
    if (!gl_FrontFacing) n = -n;
    fragNormal = vec4(normalize(mat3(uView) * n) * 0.5 + 0.5, 1.0);

    vec4 albedo = uBaseColor;
    if (uHasTexture != 0) albedo *= texture(uBaseColorTex, vUV);

    vec3 color;
    if (uMode == 2) { fragColor = vec4(toSrgb(albedo.rgb), 1.0); return; }
    if (uMode == 3) { fragColor = vec4(n * 0.5 + 0.5, 1.0); return; }
    if (uMode == 4) { fragColor = vec4(fract(vUV), 0.0, 1.0); return; }

    vec3 v = normalize(uCameraPos - vWorldPos);
    vec3 l = uLightDir;
    vec3 h = normalize(l + v);
    float NoL = max(dot(n, l), 0.0);
    vec3 hemi = mix(uGroundColor, uSkyColor, n.y * 0.5 + 0.5);

    if (uMode == 1) {
        float metallic = uMetallic, roughness = uRoughness;
        if (uHasMetalRough != 0) {
            vec4 mr = texture(uMetalRoughTex, vUV);
            roughness *= mr.g;
            metallic *= mr.b;
        }
        float a = max(roughness * roughness, 0.002);
        float NoV = max(dot(n, v), 1e-4), NoH = max(dot(n, h), 0.0), VoH = max(dot(v, h), 0.0);
        vec3 f0 = mix(vec3(0.04), albedo.rgb, metallic);
        vec3 F = fresnelSchlick(VoH, f0);
        vec3 specular = distributionGGX(NoH, a) * visibilitySmith(NoV, NoL, a) * F;
        vec3 diffuse = (1.0 - F) * (1.0 - metallic) * albedo.rgb / PI;
        // Light intensity is in "Blinn-Phong units"; x PI keeps both modes equally bright.
        color = (diffuse + specular) * uLightColor * PI * NoL;
        // Cheap ambient: hemisphere for diffuse, a rough-dependent share for specular.
        color += hemi * albedo.rgb * (1.0 - metallic) + hemi * f0 * (1.0 - roughness) * 0.6;
    } else {
        float spec = NoL > 0.0 ? pow(max(dot(n, h), 0.0), uShininess) * uSpecular : 0.0;
        color = albedo.rgb * (hemi + uLightColor * NoL) + uLightColor * spec;
    }
    fragColor = vec4(toSrgb(tonemap(color)), 1.0);
}
