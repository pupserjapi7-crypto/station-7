#include "textures.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "raymath.h"

namespace
{
Texture2D gWall{};
Texture2D gFloor{};
Texture2D gCeiling{};
Texture2D gMetal{};
Texture2D gGlow{};
Texture2D gCard{};
Texture2D gDoor{};
Texture2D gBlood{};

// Deterministischer Wert-Hash: gleiche Textur bei jedem Start.
float Hash(int x, int y, unsigned seed)
{
    uint32_t h = static_cast<uint32_t>(x) * 374761393u
               + static_cast<uint32_t>(y) * 668265263u
               + seed * 362437u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<float>(h & 0xFFFFFFu) / static_cast<float>(0xFFFFFF);
}

// Weiches Fleckenmuster (mehrere Oktaven), reicht fuer Dreck/Feuchtigkeit.
float Blobs(float x, float y, unsigned seed)
{
    float value = 0.0f;
    float amplitude = 1.0f;
    float frequency = 1.0f;
    float total = 0.0f;
    for (int octave = 0; octave < 4; ++octave)
    {
        const int ix = static_cast<int>(x * frequency);
        const int iy = static_cast<int>(y * frequency);
        value += Hash(ix, iy, seed + octave * 71u) * amplitude;
        total += amplitude;
        amplitude *= 0.5f;
        frequency *= 2.13f;
    }
    return value / total;
}

Color Mix(Color a, Color b, float t)
{
    t = Clamp(t, 0.0f, 1.0f);
    return Color{
        static_cast<unsigned char>(a.r + (b.r - a.r) * t),
        static_cast<unsigned char>(a.g + (b.g - a.g) * t),
        static_cast<unsigned char>(a.b + (b.b - a.b) * t),
        255
    };
}

Color Scale(Color c, float factor)
{
    return Color{
        static_cast<unsigned char>(Clamp(c.r * factor, 0.0f, 255.0f)),
        static_cast<unsigned char>(Clamp(c.g * factor, 0.0f, 255.0f)),
        static_cast<unsigned char>(Clamp(c.b * factor, 0.0f, 255.0f)),
        255
    };
}

Texture2D Finish(Image image, bool repeat)
{
    Texture2D texture = LoadTextureFromImage(image);
    UnloadImage(image);
    GenTextureMipmaps(&texture);
    SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);
    if (repeat) SetTextureWrap(texture, TEXTURE_WRAP_REPEAT);
    return texture;
}

// ---------------------------------------------------------------------------
//  Wand: unterer Bereich gekachelt, oberer Bereich Putz, Ecken dunkel.
// ---------------------------------------------------------------------------
Image MakeWallImage()
{
    const int size = 256;
    Image image = GenImageColor(size, size, Color{90, 94, 88, 255});

    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            const float stains = Blobs(x * 0.02f, y * 0.02f, 11u);
            const float grain = Hash(x, y, 3u);

            Color color;
            if (y > 150)
            {
                // Fliesenbereich: 64 px breit, 48 px hoch, mit Fugen
                const int tx = x % 64;
                const int ty = (y - 150) % 48;
                const bool grout = (tx < 3) || (ty < 3);
                const float tileShade = 0.93f + 0.14f * Hash(x / 64, (y - 150) / 48, 7u);
                color = Color{146, 150, 140, 255};
                color = Scale(color, tileShade);
                if (grout) color = Color{52, 54, 50, 255};
                // Dreck sammelt sich in den Fugen
                color = Mix(color, Color{70, 66, 54, 255}, stains * 0.35f);
            }
            else
            {
                color = Color{104, 108, 98, 255};
                color = Mix(color, Color{78, 82, 74, 255}, stains * 0.55f);
                // Feine Risse
                const float crack = std::fabs(std::sin(x * 0.09f + stains * 6.0f) * 6.0f - (y % 48));
                if (crack < 0.6f && stains > 0.55f) color = Scale(color, 0.55f);
            }

            color = Scale(color, 0.90f + 0.20f * grain);
            // unten schmutziger (aufsteigende Feuchtigkeit)
            const float bottomGrime = Clamp((y / static_cast<float>(size) - 0.72f) * 2.6f, 0.0f, 1.0f);
            color = Mix(color, Color{38, 36, 30, 255}, bottomGrime * 0.55f);

            ImageDrawPixel(&image, x, y, color);
        }
    }
    return image;
}

// ---------------------------------------------------------------------------
//  Boden: 64-px-Kacheln, Fugen, einzelne kaputte/verschmutzte Kacheln.
// ---------------------------------------------------------------------------
Image MakeFloorImage()
{
    const int size = 256;
    Image image = GenImageColor(size, size, Color{68, 70, 66, 255});

    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            const int tileX = x / 64;
            const int tileY = y / 64;
            const bool grout = (x % 64 < 2) || (y % 64 < 2);

            const float shade = 0.82f + 0.30f * Hash(tileX, tileY, 21u);
            const float stains = Blobs(x * 0.015f, y * 0.015f, 31u);
            const float grain = Hash(x, y, 5u);

            Color color = Color{86, 90, 84, 255};
            color = Scale(color, shade);
            if (grout) color = Color{34, 35, 32, 255};
            color = Mix(color, Color{44, 40, 32, 255}, stains * 0.55f);
            color = Scale(color, 0.92f + 0.16f * grain);

            ImageDrawPixel(&image, x, y, color);
        }
    }
    return image;
}

// ---------------------------------------------------------------------------
//  Decke: Platten mit Wasserflecken.
// ---------------------------------------------------------------------------
Image MakeCeilingImage()
{
    const int size = 256;
    Image image = GenImageColor(size, size, Color{96, 96, 90, 255});

    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            const bool grid = (x % 128 < 2) || (y % 64 < 2);
            const float stains = Blobs(x * 0.012f, y * 0.012f, 41u);
            const float grain = Hash(x, y, 9u);

            Color color = Color{110, 110, 102, 255};
            if (grid) color = Color{58, 58, 54, 255};
            color = Mix(color, Color{72, 62, 44, 255}, stains * 0.65f);
            color = Scale(color, 0.90f + 0.18f * grain);

            ImageDrawPixel(&image, x, y, color);
        }
    }
    return image;
}

// ---------------------------------------------------------------------------
//  Metall: gebuerstet, mit Nieten und Rost.
// ---------------------------------------------------------------------------
Image MakeMetalImage()
{
    const int size = 128;
    Image image = GenImageColor(size, size, Color{64, 70, 74, 255});

    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            const float brushed = Hash(x, 0, 51u) * 0.35f + Hash(x, y, 52u) * 0.15f;
            Color color = Scale(Color{58, 64, 68, 255}, 0.75f + brushed);
            const float rust = Blobs(x * 0.04f, y * 0.04f, 61u);
            color = Mix(color, Color{84, 52, 34, 255}, Clamp(rust - 0.55f, 0.0f, 1.0f) * 1.6f);
            ImageDrawPixel(&image, x, y, color);
        }
    }

    // Nieten
    for (int i = 8; i < size; i += 18)
    {
        for (int pass = 0; pass < 2; ++pass)
        {
            const int nx = pass == 0 ? 6 : size - 7;
            ImageDrawCircle(&image, nx, i, 2, Color{96, 100, 104, 255});
            ImageDrawCircle(&image, nx, i, 1, Color{40, 44, 48, 255});
        }
    }
    return image;
}

// ---------------------------------------------------------------------------
//  Weicher Lichtfleck (weiss -> transparent)
// ---------------------------------------------------------------------------
Image MakeGlowImage()
{
    const int size = 64;
    Image image = GenImageColor(size, size, Color{0, 0, 0, 0});
    const float center = size * 0.5f;
    const float maxRadius = center;

    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            const float dx = (x + 0.5f) - center;
            const float dy = (y + 0.5f) - center;
            const float r = std::sqrt(dx * dx + dy * dy) / maxRadius;
            const float a = Clamp(1.0f - r, 0.0f, 1.0f);
            const float alpha = a * a * a;
            ImageDrawPixel(&image, x, y, Color{255, 255, 255,
                                               static_cast<unsigned char>(alpha * 255.0f)});
        }
    }
    return image;
}

// ---------------------------------------------------------------------------
//  Schluesselkarte: weiss, roter Magnetstreifen, ein paar Textzeilen.
// ---------------------------------------------------------------------------
Image MakeCardImage()
{
    const int w = 64;
    const int h = 96;
    Image image = GenImageColor(w, h, Color{206, 208, 200, 255});

    for (int y = 0; y < h; ++y)
    {
        for (int x = 0; x < w; ++x)
        {
            const float grain = Hash(x, y, 71u);
            Color color = Scale(Color{206, 208, 200, 255}, 0.94f + 0.10f * grain);
            if (y > 10 && y < 22) color = Color{132, 38, 40, 255};      // Streifen
            if (y > 30 && y < 34 && x > 8 && x < 52) color = Color{70, 76, 82, 255};
            if (y > 40 && y < 44 && x > 8 && x < 40) color = Color{96, 100, 104, 255};
            if (y > 50 && y < 54 && x > 8 && x < 48) color = Color{96, 100, 104, 255};
            ImageDrawPixel(&image, x, y, color);
        }
    }
    return image;
}

// ---------------------------------------------------------------------------
//  Notausgang: dunkles Blech mit gelb-schwarzen Warnstreifen.
// ---------------------------------------------------------------------------
Image MakeDoorImage()
{
    const int size = 128;
    Image image = GenImageColor(size, size, Color{52, 58, 60, 255});

    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            const float grain = Hash(x, y, 81u);
            Color color = Scale(Color{52, 58, 60, 255}, 0.88f + 0.18f * grain);
            // Diagonalen Warnstreifen im unteren Drittel
            if (y > 84)
            {
                const bool stripe = ((x + y) / 12) % 2 == 0;
                color = stripe ? Color{186, 156, 40, 255} : Color{34, 32, 28, 255};
            }
            ImageDrawPixel(&image, x, y, color);
        }
    }
    ImageDrawRectangleLines(&image, Rectangle{4, 4, 120, 120}, 3, Color{28, 30, 30, 255});
    return image;
}

// ---------------------------------------------------------------------------
//  Blut: transparente Spritzer, Tropfen und Rinnsale fuer den Bildschirm.
//  Die Mitte bleibt freier, damit man beim Jumpscare noch etwas sieht; zu den
//  Raendern hin wird es dicht.
// ---------------------------------------------------------------------------
Image MakeBloodImage()
{
    const int w = 1024;
    const int h = 576;
    Image image = GenImageColor(w, h, Color{0, 0, 0, 0});

    // Weicher Spritzer: gleiche Farbe, nach innen zunehmende Deckkraft -
    // so entstehen weiche Raender ohne helle Ringe.
    auto splat = [&image](int cx, int cy, float radius, unsigned char alpha)
    {
        ImageDrawCircle(&image, cx, cy, static_cast<int>(radius),
                        Color{150, 8, 10, static_cast<unsigned char>(alpha * 0.55f)});
        ImageDrawCircle(&image, cx, cy, static_cast<int>(radius * 0.78f),
                        Color{158, 9, 11, static_cast<unsigned char>(alpha * 0.75f)});
        ImageDrawCircle(&image, cx, cy, static_cast<int>(radius * 0.55f),
                        Color{166, 10, 12, alpha});
    };

    // Grosse Spritzer - zur Bildmitte hin duenner, damit man noch etwas sieht
    for (int i = 0; i < 80; ++i)
    {
        const float fx = Hash(i, 1, 191u);
        const float fy = Hash(i, 2, 192u);
        const float dx = std::fabs(fx - 0.5f) * 2.0f;
        const float dy = std::fabs(fy - 0.5f) * 2.0f;
        const float edge = std::max(dx, dy);
        if (Hash(i, 3, 193u) > edge * edge + 0.10f) continue;

        const int cx = static_cast<int>(fx * w);
        const int cy = static_cast<int>(fy * h);
        const float radius = 14.0f + 46.0f * Hash(i, 4, 194u) * Hash(i, 5, 195u);
        splat(cx, cy, radius, static_cast<unsigned char>(170 + 60 * Hash(i, 6, 196u)));

        // Feine Tropfen ringsherum
        const int drops = 6 + static_cast<int>(Hash(i, 7, 197u) * 14.0f);
        for (int d = 0; d < drops; ++d)
        {
            const float angle = Hash(i * 31 + d, 8, 198u) * 2.0f * PI;
            const float reach = radius * (0.7f + 1.6f * Hash(i * 17 + d, 9, 199u));
            const int px = cx + static_cast<int>(std::cos(angle) * reach);
            const int py = cy + static_cast<int>(std::sin(angle) * reach);
            if (px < 0 || py < 0 || px >= w || py >= h) continue;

            const float dropRadius = 1.5f + 5.0f * Hash(i * 7 + d, 10, 200u);
            ImageDrawCircle(&image, px, py, static_cast<int>(dropRadius), Color{164, 10, 12, 210});
        }
    }

    // Rinnsale nach unten
    for (int i = 0; i < 40; ++i)
    {
        const int x = static_cast<int>(Hash(i, 11, 201u) * w);
        const int len = 40 + static_cast<int>(Hash(i, 12, 202u) * 260.0f);
        const int startY = static_cast<int>(Hash(i, 13, 203u) * (h * 0.5f));

        for (int y = startY; y < startY + len && y < h; ++y)
        {
            const float taper = 1.0f - static_cast<float>(y - startY) / static_cast<float>(len);
            const int radius = std::max(1, static_cast<int>(6.0f * taper));
            const unsigned char alpha = static_cast<unsigned char>(220.0f * taper);
            ImageDrawCircle(&image, x, y, radius, Color{152, 8, 10, alpha});
            if (radius > 2) ImageDrawCircle(&image, x, y, radius - 1, Color{172, 10, 12, alpha});
        }
    }

    return image;
}
} // namespace

namespace textures
{
void Load()
{
    gWall = Finish(MakeWallImage(), true);
    gFloor = Finish(MakeFloorImage(), true);
    gCeiling = Finish(MakeCeilingImage(), true);
    gMetal = Finish(MakeMetalImage(), true);
    gGlow = Finish(MakeGlowImage(), false);
    gCard = Finish(MakeCardImage(), false);
    gDoor = Finish(MakeDoorImage(), false);
    gBlood = Finish(MakeBloodImage(), false);
}

void Unload()
{
    UnloadTexture(gWall);
    UnloadTexture(gFloor);
    UnloadTexture(gCeiling);
    UnloadTexture(gMetal);
    UnloadTexture(gGlow);
    UnloadTexture(gCard);
    UnloadTexture(gDoor);
    UnloadTexture(gBlood);
}

Texture2D Wall() { return gWall; }
Texture2D Floor() { return gFloor; }
Texture2D Ceiling() { return gCeiling; }
Texture2D Metal() { return gMetal; }
Texture2D Glow() { return gGlow; }
Texture2D Card() { return gCard; }
Texture2D Door() { return gDoor; }
Texture2D Blood() { return gBlood; }
} // namespace textures
