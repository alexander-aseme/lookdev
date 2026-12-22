// Post pass: composites the scene over the background and adds the screen-space
// layers: ink outlines (from depth + normal edges), red/blue color shift,
// paper grain, scanlines and vignette.

in vec2 vUV;

uniform sampler2D uColor;     // premultiplied scene color
uniform sampler2D uNormal;    // view-space normal * 0.5 + 0.5; alpha 0 = background
uniform sampler2D uDepth;
uniform vec2 uTexel;          // 1 / target size
uniform float uNear;
uniform float uFar;

uniform vec3 uBackground;
uniform float uPaperGrain;
uniform int uOutline;
uniform float uOutlineWidth;
uniform vec3 uOutlineColor;
uniform float uDepthSensitivity;
uniform float uNormalSensitivity;
uniform vec2 uOutlineOffset;  // pixels
uniform float uColorShift;    // pixels at the screen edge
uniform float uScanlines;
uniform float uScanlineSpacing;
uniform float uVignette;

out vec4 fragColor;

float linearDepth(vec2 uv) {
    float z = texture(uDepth, uv).r * 2.0 - 1.0;
    return 2.0 * uNear * uFar / (uFar + uNear - z * (uFar - uNear));
}

// Roberts cross over four diagonal samples, `width` pixels apart.
float edgeAt(vec2 uv) {
    vec2 o = uTexel * uOutlineWidth * 0.5;
    vec2 a = uv + vec2(-o.x, -o.y), b = uv + vec2(o.x, o.y), c = uv + vec2(o.x, -o.y), d = uv + vec2(-o.x, o.y);

    float da = linearDepth(a), db = linearDepth(b), dc = linearDepth(c), dd = linearDepth(d);
    float nearest = min(min(da, db), min(dc, dd));
    // Relative depth difference, so lines look the same at any distance.
    float depthEdge = length(vec2(da - db, dc - dd)) / nearest;

    vec4 na = texture(uNormal, a), nb = texture(uNormal, b), nc = texture(uNormal, c), nd = texture(uNormal, d);
    float normalEdge = length(vec2(length(na.xyz - nb.xyz), length(nc.xyz - nd.xyz)));
    float silhouette = max(abs(na.a - nb.a), abs(nc.a - nd.a));

    float e = max(smoothstep(0.06, 0.12, depthEdge * uDepthSensitivity),
                  smoothstep(0.35, 0.6, normalEdge * uNormalSensitivity));
    return max(e, silhouette);
}

float hash(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main() {
    vec2 fromCenter = vUV - 0.5;

    // Color shift: red and blue plates sampled slightly apart, growing towards the edges.
    vec2 shift = fromCenter * 2.0 * uColorShift * uTexel;
    vec4 cr = texture(uColor, vUV + shift);
    vec4 cg = texture(uColor, vUV);
    vec4 cb = texture(uColor, vUV - shift);
    vec3 col = vec3(cr.r + uBackground.r * (1.0 - cr.a),
                    cg.g + uBackground.g * (1.0 - cg.a),
                    cb.b + uBackground.b * (1.0 - cb.a));
    float coverage = cg.a;

    if (uScanlines > 0.0) {
        float s = 0.5 + 0.5 * sin(gl_FragCoord.y * 6.28318 / uScanlineSpacing);
        col *= 1.0 - uScanlines * coverage * (1.0 - s);
    }

    if (uOutline != 0) col = mix(col, uOutlineColor, edgeAt(vUV - uOutlineOffset * uTexel));

    col *= 1.0 + (hash(gl_FragCoord.xy) - 0.5) * uPaperGrain;
    col *= 1.0 - uVignette * smoothstep(0.35, 0.95, length(fromCenter) * 1.41);

    fragColor = vec4(col, 1.0);
}
