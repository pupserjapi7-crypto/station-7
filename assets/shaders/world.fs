#version 330

// Per-Pixel-Beleuchtung: Taschenlampe als weicher Spotlight + Ambient + Nebel.
// Alles laeuft in Weltkoordinaten, dadurch braucht die Szene keine Light-Entities.

in vec2 fragTexCoord;
in vec3 fragPosition;
in vec3 fragNormal;

uniform sampler2D texture0;     // Oberflaechen-Textur
uniform vec4  colDiffuse;       // Tint (raylib)

uniform vec3  viewPos;          // KameraPosition (raylib setzt das automatisch)

// --- Taschenlampe -----------------------------------------------------------
uniform vec3  flashPos;         // Position der Lampe (Kamera)
uniform vec3  flashDir;         // Blickrichtung (normalisiert)
uniform vec3  flashColor;       // Farbe des Kegels
uniform float flashRange;       // Reichweite in Metern
uniform float flashInner;       // cos(innerer Winkel) - voller Kern
uniform float flashOuter;       // cos(aeusserer Winkel) - weiche Kante
uniform float flashIntensity;   // 0 = aus, 1 = volle Leistung (Akku!)
uniform float flashOn;          // 0/1 Schalter (harter Aus-Zustand)

// --- Umgebung ---------------------------------------------------------------
uniform vec3  ambientColor;     // Grundhelligkeit (sehr dunkel)
uniform float dangerLevel;      // 0..1: Monster nah -> rotes Flackern im Raum
uniform vec3  fogColor;
uniform float fogDensity;
uniform float timeSec;

out vec4 finalColor;

// Kleiner, billiger Hash fuer das Flackern der Lampe
float hash11(float p)
{
    p = fract(p * 0.1031);
    p *= p + 33.33;
    p *= p + p;
    return fract(p);
}

void main()
{
    vec4 albedo = texture(texture0, fragTexCoord) * colDiffuse;
    vec3 N = normalize(fragNormal);

    vec3 toFrag = fragPosition - viewPos;
    float viewDist = length(toFrag);

    // ------------------------------------------------------------------
    //  Taschenlampe
    // ------------------------------------------------------------------
    vec3  toLight = flashPos - fragPosition;
    float lightDist = length(toLight);
    vec3  L = toLight / max(lightDist, 0.0001);

    // Kegel: Winkel zwischen Strahlrichtung und Richtung zum Fragment
    float cosAngle = dot(-L, normalize(flashDir));
    float cone = smoothstep(flashOuter, flashInner, cosAngle);

    // Weiche, quadratisch abfallende Distanzdaempfung
    float att = clamp(1.0 - lightDist / flashRange, 0.0, 1.0);
    att *= att;

    // Lambert + etwas gerichteter Glanz (feuchte Fliesen)
    float ndl = max(dot(N, L), 0.0);
    vec3  H   = normalize(L + normalize(viewPos - fragPosition));
    float spec = pow(max(dot(N, H), 0.0), 48.0) * 0.35;

    // Flackern: bei niedrigem Akku und bei Gefahr zittert die Lampe
    float flicker = 0.90 + 0.10 * sin(timeSec * 37.0) * sin(timeSec * 11.3);
    flicker = mix(flicker, 1.0, 0.55);
    flicker *= 0.92 + 0.14 * hash11(floor(timeSec * 24.0));

    float beam = cone * att * (ndl + spec) * flashIntensity * flashOn * flicker;

    // ------------------------------------------------------------------
    //  Ambient (kalte Nacht, leicht hemisphaerisch)
    // ------------------------------------------------------------------
    float hemi = 0.72 + 0.28 * (N.y * 0.5 + 0.5);
    vec3 ambient = ambientColor * hemi * (0.85 + 0.15 * sin(timeSec * 0.7));

    // Rotes Pulsieren, wenn das Monster in der Naehe ist
    vec3 dangerTint = vec3(0.35, 0.02, 0.02) * dangerLevel
                      * (0.35 + 0.65 * abs(sin(timeSec * 3.1)));

    vec3 lit = albedo.rgb * (ambient + flashColor * beam + dangerTint);

    // ------------------------------------------------------------------
    //  Nebel: exponentiell, dicht und kalt
    // ------------------------------------------------------------------
    float fogAmount = 1.0 - exp(-fogDensity * viewDist * viewDist * 0.35
                                - fogDensity * viewDist * 0.6);
    fogAmount = clamp(fogAmount, 0.0, 1.0);
    // Die Lampe durchleuchtet ein paar Meter Nebel -> leichter Halo
    fogAmount *= 1.0 - 0.25 * beam * cone;

    vec3 color = mix(lit, fogColor, fogAmount);

    // Sanfte Ausbelichtung, damit der Spot nicht ausbrennt
    color = color / (color + vec3(0.9));
    color = pow(color, vec3(1.0 / 2.2));

    finalColor = vec4(color, 1.0);
}
