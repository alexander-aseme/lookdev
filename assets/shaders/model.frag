// Day 1 reference shading: Lambert diffuse + Blinn-Phong specular + sky/ground
// ambient, plus debug views. Stylized styles will be built on top of this.

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;

uniform vec4 uBaseColor;
uniform sampler2D uBaseColorTex;
uniform int uHasTexture;

uniform vec3 uCameraPos;
uniform vec3 uLightDir;     // direction *towards* the light, normalized
uniform vec3 uLightColor;   // color * intensity
uniform vec3 uSkyColor;
uniform vec3 uGroundColor;
uniform float uShininess;
uniform float uSpecular;

uniform int uMode;          // 0 lit, 1 base color, 2 normals, 3 UVs

out vec4 fragColor;

uniform float uExposure;

vec3 toSrgb(vec3 c) { return pow(clamp(c, 0.0, 1.0), vec3(1.0 / 2.2)); }

// ACES filmic curve (Narkowicz 2015 fit): rolls off highlights instead of clipping.
vec3 tonemap(vec3 x) {
    x *= uExposure;
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

void main() {
    vec3 n = normalize(vNormal);
    if (!gl_FrontFacing) n = -n;  // two-sided, so open meshes still shade sensibly

    vec4 albedo = uBaseColor;
    if (uHasTexture != 0) albedo *= texture(uBaseColorTex, vUV);  // sRGB texture -> linear

    if (uMode == 1) { fragColor = vec4(toSrgb(albedo.rgb), 1.0); return; }
    if (uMode == 2) { fragColor = vec4(n * 0.5 + 0.5, 1.0); return; }
    if (uMode == 3) { fragColor = vec4(fract(vUV), 0.0, 1.0); return; }

    vec3 v = normalize(uCameraPos - vWorldPos);
    vec3 h = normalize(uLightDir + v);
    float ndl = max(dot(n, uLightDir), 0.0);
    float spec = ndl > 0.0 ? pow(max(dot(n, h), 0.0), uShininess) * uSpecular : 0.0;
    vec3 ambient = mix(uGroundColor, uSkyColor, n.y * 0.5 + 0.5);

    vec3 color = albedo.rgb * (ambient + uLightColor * ndl) + uLightColor * spec;
    fragColor = vec4(toSrgb(tonemap(color)), 1.0);
}
