#version 330

// Post-Processing fuer die komplette 3D-Szene:
//   * Filmkorn (animiert)
//   * Vignette
//   * chromatische Aberration (zum Rand hin staerker)
//   * Flackern / Rot-Stroboskop bei Gefahr
//   * dezente Scanlines + Kalibrierung auf "Kamera-Nachtbild"

in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;
uniform vec4  colDiffuse;
uniform vec2  resolution;
uniform float timeSec;
uniform float dangerLevel;   // 0..1 Monster-Naehe
uniform float hurtFlash;     // 0..1 kurzer roter Blitz beim Game Over
uniform float grainAmount;
uniform float aberration;
uniform float vignetteStrength;

out vec4 finalColor;

float hash(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main()
{
    vec2 uv = fragTexCoord;
    vec2 centered = uv - 0.5;
    float radius = length(centered);

    // --- chromatische Aberration -------------------------------------
    vec2 dir = centered / max(radius, 0.0001);
    float ab = (aberration + dangerLevel * 0.0022) * (0.25 + radius * 2.2);
    // Bei Gefahr zittert das Bild minimal
    vec2 jitter = dangerLevel * 0.0016
                  * vec2(sin(timeSec * 51.0), cos(timeSec * 43.7));
    uv += jitter;

    vec3 color;
    color.r = texture(texture0, uv + dir * ab).r;
    color.g = texture(texture0, uv).g;
    color.b = texture(texture0, uv - dir * ab).b;

    // --- Vignette ----------------------------------------------------
    float vig = smoothstep(0.92, 0.18, radius * 1.12);
    color *= mix(1.0 - vignetteStrength, 1.0, vig);

    // --- Gefahr: roter Puls + Helligkeitszucken -----------------------
    float pulse = 0.5 + 0.5 * sin(timeSec * 7.0);
    color.r += dangerLevel * 0.055 * pulse;
    color *= 1.0 - dangerLevel * 0.12 * pulse;
    color.g *= 1.0 - dangerLevel * 0.10;

    // --- kurzer roter Blitz (Tod / Treffer) ---------------------------
    color = mix(color, vec3(0.35, 0.02, 0.02), hurtFlash * 0.85);

    // --- Filmkorn -----------------------------------------------------
    vec2 grainUV = uv * resolution;
    float grain = hash(grainUV + vec2(timeSec * 91.7, timeSec * 57.3));
    float grain2 = hash(grainUV * 0.5 + vec2(timeSec * 13.1, timeSec * 27.7));
    grain = (grain + grain2) * 0.5;
    color += (grain - 0.5) * (grainAmount + dangerLevel * 0.09);

    // --- Scanlines / alter Videorekorder -------------------------------
    color *= 0.985 + 0.015 * sin(uv.y * resolution.y * 1.7 + timeSec * 2.0);

    // --- Vignette-Rand zusaetzlich abdunkeln --------------------------
    color *= 1.0 - smoothstep(0.55, 0.95, radius) * 0.35;

    finalColor = vec4(clamp(color, 0.0, 1.0), 1.0);
}
