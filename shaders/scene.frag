#version 330 core

in vec3 worldPosition;
in vec3 surfaceNormal;
in vec2 surfaceUV;
in vec3 surfaceColor;
flat in int surfaceMaterial;

uniform vec3 viewPosition;
uniform vec3 lightPosition[6];
uniform vec3 lightPower[6];
out vec4 fragColor;

float hash(vec2 p) {
    vec3 q = fract(vec3(p.xyx) * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}

float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x),
               mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}

float gridLine(vec2 p, float width) {
    vec2 d = abs(fract(p + 0.5) - 0.5);
    float edge = min(d.x, d.y);
    return 1.0 - smoothstep(width, width + max(fwidth(p.x), fwidth(p.y)), edge);
}

float thinLine(float x, float spacing, float width) {
    float p = x / spacing;
    return 1.0 - smoothstep(width, width + fwidth(p), abs(fract(p + 0.5) - 0.5));
}

vec3 materialColor() {
    vec2 ground = worldPosition.xz;
    vec2 wall = vec2(dot(worldPosition.xz, abs(surfaceNormal.zx)), worldPosition.y);
    vec3 color = surfaceColor;
    if (surfaceMaterial == 0) {
        vec2 repeat = vec2(surfaceUV.x / 0.335, surfaceUV.y / 0.48);
        repeat.y += mod(floor(repeat.x), 2.0) * 0.5;
        vec2 p = abs(fract(repeat) - 0.5);
        float motif = abs(p.x * 0.72 + p.y * 0.82 - 0.23);
        float printInk = 1.0 - smoothstep(0.012, 0.055 + fwidth(motif), motif);
        float strips = thinLine(surfaceUV.x, 0.335, 0.017);
        float paper = noise(wall * vec2(3.0, 1.4));
        float stains = smoothstep(0.58, 0.82, noise(wall * vec2(2.2, 0.55)))
                     * (1.0 - smoothstep(0.15, 1.55, surfaceUV.y));
        float soot = noise(wall * vec2(2.4, 0.62))
                   * smoothstep(2.29, 2.78, surfaceUV.y);
        float grain = noise(wall * 98.0);
        float base = 0.90 + 0.14 * paper + 0.065 * (grain - 0.5);
        base -= 0.16 * stains + 0.20 * soot + 0.11 * printInk + 0.055 * strips;
        base *= mix(0.66, 1.0, smoothstep(0.0, 0.34, surfaceUV.y));
        color *= base;
    } else if (surfaceMaterial == 1) {
        float wool = noise(ground * vec2(91.0, 123.0));
        float worn = noise(ground * 1.2) * 0.16 + noise(ground * 5.1) * 0.08;
        color *= 0.63 + worn + 0.34 * wool - 0.18 * gridLine(ground / 0.67, 0.009);
    } else if (surfaceMaterial == 2) {
        vec2 tile = ground / 0.67;
        float cracks = gridLine(tile, 0.014);
        float pores = smoothstep(0.64, 0.97, noise(ground * 84.0));
        float seepage = smoothstep(0.63, 0.85, noise(ground * 0.76))
                      * (0.4 + 0.6 * noise(ground * 6.0));
        color *= (0.96 + 0.16 * hash(floor(tile))) * (1.0 - 0.58 * cracks)
               * (1.0 - 0.34 * pores) * (1.0 - 0.37 * seepage);
    } else if (surfaceMaterial == 3) {
        color *= 0.79 + 0.20 * noise(surfaceUV * vec2(17.0, 101.0));
    } else if (surfaceMaterial == 6) {
        color *= 0.78 + 0.24 * noise(ground * 6.0) + 0.10 * noise(ground * 78.0)
               - 0.18 * gridLine(ground / 1.675, 0.012);
    }
    return color;
}

void main() {
    vec3 color = materialColor();
    vec3 normal = normalize(surfaceNormal);
    vec3 irradiance = vec3(0.145, 0.128, 0.099);
    if (surfaceMaterial == 4) {
        vec2 rails = vec2(surfaceUV.x * 3.0, surfaceUV.y * 14.0);
        float wire = gridLine(rails, 0.045);
        float edge = smoothstep(0.0, 0.19, min(surfaceUV.x, 1.0 - surfaceUV.x));
        color *= (1.5 + 1.8 * edge) * (1.0 - wire * 0.51);
    } else {
        for (int i = 0; i < 6; ++i) {
            vec3 offset = lightPosition[i] - worldPosition;
            float r2 = dot(offset, offset);
            float cosine = max(0.0, dot(normal, offset) * inversesqrt(max(r2, 0.001)));
            float attenuation = 1.0 / (1.0 + 0.33 * sqrt(r2) + 0.41 * r2);
            float reach = 1.0 - smoothstep(72.0, 139.0, r2);
            irradiance += lightPower[i] * attenuation * reach * (0.26 + 0.74 * cosine);
        }
        color *= irradiance;
    }
    color = pow(vec3(1.0) - exp(-color * 1.42), vec3(0.78));
    float d = max(length(viewPosition - worldPosition) - 1.2, 0.0);
    float haze = 1.0 - exp(-0.0028 * d * d);
    vec3 fog = vec3(0.173, 0.150, 0.097);
    fragColor = vec4(mix(color, fog, haze), 1.0);
}
