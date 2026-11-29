#include "ui.h"

#include <algorithm>
#include <cmath>

#include "config.h"
#include "utils.h"

namespace
{
const char* kFontCandidates[] = {
    "assets/fonts/ui.ttf",
    "C:/Windows/Fonts/seguisb.ttf",   // Segoe UI Semibold
    "C:/Windows/Fonts/segoeui.ttf",
    "C:/Windows/Fonts/consola.ttf",
    "C:/Windows/Fonts/arial.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
    "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
    "/usr/share/fonts/TTF/DejaVuSans.ttf"
};

// Eigener Alpha-Helfer (raylib hat bereits ein Fade(Color,float) fuer
// Farbverlaeufe gegen Transparent - hier wird nur der Alphawert gesetzt).
Color WithAlpha(Color color, float alpha)
{
    color.a = static_cast<unsigned char>(Clamp(alpha, 0.0f, 1.0f) * 255.0f);
    return color;
}

void DrawBar(Rectangle rect, float fill, Color color, const char* label, Font font)
{
    DrawRectangleRec(rect, Color{10, 12, 12, 190});
    DrawRectangleLinesEx(rect, 1.0f, Color{70, 76, 74, 160});

    const float innerWidth = (rect.width - 4.0f) * Clamp(fill, 0.0f, 1.0f);
    if (innerWidth > 0.0f)
        DrawRectangle(static_cast<int>(rect.x + 2), static_cast<int>(rect.y + 2),
                      static_cast<int>(innerWidth), static_cast<int>(rect.height - 4), color);

    if (label)
        DrawTextEx(font, label, Vector2{rect.x + rect.width + 12.0f, rect.y - 4.0f}, 16.0f, 1.0f,
                   Color{150, 156, 152, 200});
}

void DrawKeycardIcon(float x, float y, bool filled)
{
    const Rectangle card = Rectangle{x, y, 22.0f, 30.0f};
    if (filled)
    {
        DrawRectangleRec(card, Color{188, 192, 186, 235});
        DrawRectangle(static_cast<int>(x + 3), static_cast<int>(y + 5), 16, 5,
                      Color{140, 40, 42, 255});
    }
    else
    {
        DrawRectangleLinesEx(card, 1.0f, Color{90, 96, 92, 140});
    }
}
} // namespace

namespace ui
{
Font LoadFont()
{
    for (const char* candidate : kFontCandidates)
    {
        if (FileExists(candidate))
        {
            Font loaded = LoadFontEx(candidate, 96, nullptr, 0);
            if (loaded.texture.id != 0)
            {
                SetTextureFilter(loaded.texture, TEXTURE_FILTER_BILINEAR);
                TraceLog(LOG_INFO, "UI-Schrift: %s", candidate);
                return loaded;
            }
        }
    }
    TraceLog(LOG_WARNING, "UI: keine Systemschrift gefunden, nutze Bitmap-Font");
    return GetFontDefault();
}

void UnloadFont(Font& font)
{
    // Der Default-Font darf nicht entladen werden.
    if (font.texture.id != GetFontDefault().texture.id)
        ::UnloadFont(font);
}

// ---------------------------------------------------------------------------
//  HUD
// ---------------------------------------------------------------------------
void DrawHUD(Font font, const HudData& data)
{
    const float screenWidth = static_cast<float>(GetScreenWidth());
    const float screenHeight = static_cast<float>(GetScreenHeight());
    const float baseY = 24.0f;

    // --- Schluesselkarten oben links --------------------------------------
    DrawTextEx(font, "SCHLUESSELKARTEN", Vector2{24.0f, baseY}, 15.0f, 2.0f,
               Color{140, 146, 142, 200});

    for (int i = 0; i < data.keysNeeded; ++i)
        DrawKeycardIcon(24.0f + i * 28.0f, baseY + 24.0f, i < data.keycards);

    DrawTextEx(font, TextFormat("%d/%d", data.keycards, data.keysNeeded),
               Vector2{24.0f + data.keysNeeded * 28.0f + 8.0f, baseY + 30.0f}, 18.0f, 1.0f,
               Color{170, 176, 172, 190});

    // --- Uhr oben rechts --------------------------------------------------
    const int minutes = static_cast<int>(data.timeSeconds) / 60;
    const int seconds = static_cast<int>(data.timeSeconds) % 60;
    DrawTextEx(font, TextFormat("%02d:%02d", minutes, seconds),
               Vector2{screenWidth - 92.0f, baseY}, 22.0f, 2.0f, Color{130, 136, 132, 190});

    // --- Akku unten links --------------------------------------------------
    const float bottomY = screenHeight - 52.0f;
    const Color batteryColor = data.flashlightOn
        ? (data.battery < cfg::BATTERY_LOW ? Color{190, 90, 50, 220} : Color{180, 186, 160, 220})
        : Color{80, 84, 80, 200};

    DrawBar(Rectangle{24.0f, bottomY, 150.0f, 10.0f}, data.battery, batteryColor,
            data.flashlightOn ? "AKKU" : "AKKU (AUS)", font);

    DrawTextEx(font, TextFormat("%d%%", static_cast<int>(data.battery * 100.0f)),
               Vector2{24.0f + 150.0f + 62.0f, bottomY - 6.0f}, 16.0f, 1.0f,
               Color{140, 146, 142, 190});

    // --- Ausdauer (nur wenn verbraucht) -----------------------------------
    if (data.stamina < 0.995f)
    {
        const Color staminaColor = data.stamina < 0.25f
            ? Color{170, 70, 50, 220}
            : Color{120, 150, 160, 220};
        DrawBar(Rectangle{24.0f, bottomY - 22.0f, 150.0f, 6.0f}, data.stamina, staminaColor,
                nullptr, font);
        DrawTextEx(font, "AUSDAUER", Vector2{24.0f + 162.0f, bottomY - 27.0f}, 13.0f, 1.0f,
                   Color{120, 126, 122, 170});
    }

    // --- Interaktionshinweis unten mittig ---------------------------------
    if (data.prompt)
    {
        const Vector2 size = MeasureTextEx(font, data.prompt, 22.0f, 1.0f);
        const float x = screenWidth * 0.5f - size.x * 0.5f;
        const float y = screenHeight - 130.0f;

        DrawRectangle(static_cast<int>(x - 18.0f), static_cast<int>(y - 10.0f),
                      static_cast<int>(size.x + 36.0f), static_cast<int>(size.y + 20.0f),
                      Color{8, 10, 10, 170});
        DrawTextEx(font, data.prompt, Vector2{x, y}, 22.0f, 1.0f, Color{210, 214, 208, 235});
    }

    // --- Meldung (z. B. Karte gefunden) ------------------------------------
    if (data.message && data.messageAlpha > 0.01f)
    {
        DrawCenterText(font, data.message, screenWidth * 0.5f, screenHeight * 0.28f, 24.0f,
                       WithAlpha(Color{196, 206, 200, 255}, data.messageAlpha));
    }

    // --- Dezenter Zielpunkt in der Mitte ----------------------------------
    if (data.prompt)
    {
        const int cx = GetScreenWidth() / 2;
        const int cy = GetScreenHeight() / 2;
        DrawCircle(cx, cy, 1.6f, Color{200, 205, 198, 110});
    }
}

// ---------------------------------------------------------------------------
//  Menue
// ---------------------------------------------------------------------------
void DrawMenu(Font font, const char* title, const char* subtitle,
              const std::vector<std::string>& items, int selected,
              const char* footer, float time)
{
    const float screenWidth = static_cast<float>(GetScreenWidth());
    const float screenHeight = static_cast<float>(GetScreenHeight());
    const float centerX = screenWidth * 0.5f;

    // Dunkler Schleier ueber der Szene
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Color{4, 5, 6, 225});

    // Titel mit leichtem Flackern
    const float flicker = 0.90f + 0.10f * std::sin(time * 11.0f) * std::sin(time * 3.3f);
    DrawCenterText(font, title, centerX, screenHeight * 0.16f, 62.0f,
                   WithAlpha(Color{206, 210, 202, 255}, flicker));

    DrawRectangle(static_cast<int>(centerX - 90.0f),
                  static_cast<int>(screenHeight * 0.16f + 82.0f), 180, 1,
                  Color{120, 126, 120, 120});

    if (subtitle)
        DrawCenterText(font, subtitle, centerX, screenHeight * 0.16f + 100.0f, 19.0f,
                       Color{128, 134, 130, 220});

    // Eintraege
    float y = screenHeight * 0.47f;
    for (size_t i = 0; i < items.size(); ++i)
    {
        const bool isSelected = (static_cast<int>(i) == selected);
        const Color color = isSelected ? Color{226, 230, 220, 255} : Color{118, 124, 120, 200};

        DrawCenterText(font, items[i].c_str(), centerX, y, isSelected ? 30.0f : 27.0f, color);

        if (isSelected)
        {
            const int width = MeasureTextSpaced(font, items[i].c_str(), 30.0f, 2.0f);
            const float markerPulse = 0.55f + 0.45f * std::sin(time * 5.0f);
            const Color markerColor = WithAlpha(Color{190, 80, 60, 255}, markerPulse);

            DrawTextEx(font, ">", Vector2{centerX - width * 0.5f - 34.0f, y - 2.0f},
                       26.0f, 1.0f, markerColor);
            DrawTextEx(font, "<", Vector2{centerX + width * 0.5f + 18.0f, y - 2.0f},
                       26.0f, 1.0f, markerColor);
        }
        y += 52.0f;
    }

    if (footer)
        DrawCenterText(font, footer, centerX, screenHeight - 72.0f, 16.0f,
                       Color{104, 110, 106, 190});
}

void DrawControls(Font font, float time)
{
    const float screenWidth = static_cast<float>(GetScreenWidth());
    const float screenHeight = static_cast<float>(GetScreenHeight());
    const float centerX = screenWidth * 0.5f;

    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Color{4, 5, 6, 232});

    DrawCenterText(font, "STEUERUNG", centerX, screenHeight * 0.11f, 44.0f,
                   Color{206, 210, 202, 255});

    struct KeyHelp
    {
        const char* key;
        const char* action;
        bool hint;   // true = Hinweistext ohne Tastenbelegung
    };

    const KeyHelp help[] = {
        {"W A S D", "Bewegen", false},
        {"MAUS",    "Umsehen", false},
        {"SHIFT",   "Rennen (verbraucht Ausdauer)", false},
        {"F",       "Taschenlampe ein/aus", false},
        {"E",       "Karte/Batterie nehmen, Spind oeffnen/schliessen", false},
        {"ESC",     "Pause", false},
        {nullptr,   nullptr, false},
        {"ZIEL",    "5 Schluesselkarten finden, dann zum Notausgang im Norden", true},
        {"MONSTER", "Hoert Rennen. Wer gesehen wird, muss rennen oder sich verstecken.", true}
    };

    float y = screenHeight * 0.25f;
    for (const KeyHelp& entry : help)
    {
        if (entry.key == nullptr)
        {
            y += 16.0f;
            continue;
        }

        if (entry.hint)
        {
            DrawCenterText(font, entry.key, centerX, y, 15.0f, Color{156, 92, 70, 230});
            DrawCenterText(font, entry.action, centerX, y + 22.0f, 21.0f,
                           Color{178, 184, 178, 230});
            y += 62.0f;
            continue;
        }

        DrawTextEx(font, entry.key, Vector2{centerX - 280.0f, y}, 22.0f, 2.0f,
                   Color{196, 172, 120, 235});
        DrawTextEx(font, entry.action, Vector2{centerX - 120.0f, y}, 22.0f, 1.0f,
                   Color{190, 196, 190, 230});
        y += 40.0f;
    }

    DrawCenterText(font, "ENTER oder ESC - zurueck", centerX, screenHeight - 66.0f, 16.0f,
                   WithAlpha(Color{140, 146, 140, 255}, 0.7f + 0.3f * std::sin(time * 3.0f)));
}

// ---------------------------------------------------------------------------
//  Optionen
// ---------------------------------------------------------------------------
void DrawOptions(Font font, const std::vector<std::string>& labels,
                 const std::vector<std::string>& values, int selected,
                 const char* footer, float time)
{
    if (font.texture.id == 0) font = GetFontDefault();

    const float screenWidth = static_cast<float>(GetScreenWidth());
    const float screenHeight = static_cast<float>(GetScreenHeight());
    const float centerX = screenWidth * 0.5f;

    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Color{4, 5, 6, 235});

    DrawCenterText(font, "EINSTELLUNGEN", centerX, screenHeight * 0.11f, 46.0f,
                   Color{206, 210, 202, 255});
    DrawCenterText(font, "PFEILE aendern - ENTER zurueck", centerX,
                   screenHeight * 0.11f + 62.0f, 15.0f, Color{118, 124, 120, 200});

    // Der Abstand passt sich an, damit auch auf 720p alles auf den Schirm passt.
    const size_t count = labels.size();
    const float rowHeight = std::min(40.0f, (screenHeight * 0.55f) / static_cast<float>(count));
    float y = screenHeight * 0.28f;

    for (size_t i = 0; i < count; ++i)
    {
        const bool isSelected = (static_cast<int>(i) == selected);
        const Color labelColor = isSelected ? Color{226, 230, 220, 255} : Color{128, 134, 130, 205};
        const Color valueColor = isSelected ? Color{196, 168, 118, 255} : Color{150, 156, 150, 200};

        DrawTextEx(font, labels[i].c_str(), Vector2{centerX - 320.0f, y}, 22.0f, 1.0f, labelColor);

        const float valueWidth = MeasureTextEx(font, values[i].c_str(), 22.0f, 1.0f).x;
        DrawTextEx(font, values[i].c_str(), Vector2{centerX + 320.0f - valueWidth, y}, 22.0f,
                   1.0f, valueColor);

        if (isSelected)
        {
            const float pulse = 0.55f + 0.45f * std::sin(time * 5.0f);
            const Color marker = WithAlpha(Color{190, 80, 60, 255}, pulse);

            DrawTextEx(font, "<", Vector2{centerX + 340.0f, y}, 22.0f, 1.0f, marker);
            DrawTextEx(font, ">", Vector2{centerX - 350.0f, y}, 22.0f, 1.0f, marker);
            DrawRectangle(static_cast<int>(centerX - 340.0f), static_cast<int>(y - 6.0f),
                          680, 1, Color{120, 126, 120, 70});
        }

        y += rowHeight;
    }

    if (footer)
        DrawCenterText(font, footer, centerX, screenHeight - 64.0f, 15.0f,
                       Color{104, 110, 106, 190});
}

// ---------------------------------------------------------------------------
//  Warnhinweis (Fotosensibilitaet / Jump Scares)
// ---------------------------------------------------------------------------
void DrawWarning(Font font, float time)
{
    if (font.texture.id == 0) font = GetFontDefault();

    const float screenWidth = static_cast<float>(GetScreenWidth());
    const float screenHeight = static_cast<float>(GetScreenHeight());
    const float centerX = screenWidth * 0.5f;

    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Color{2, 3, 4, 246});

    DrawCenterText(font, "BEVOR DU BEGINNST", centerX, screenHeight * 0.20f, 34.0f,
                   Color{206, 210, 202, 255});

    DrawCenterText(font, "Dieses Spiel enthaelt Jump Scares, plotzliche laute Geraeusche",
                   centerX, screenHeight * 0.34f, 19.0f, Color{170, 176, 170, 235});
    DrawCenterText(font, "und flackerndes Licht.", centerX, screenHeight * 0.34f + 28.0f, 19.0f,
                   Color{170, 176, 170, 235});

    DrawCenterText(font, "Unter EINSTELLUNGEN lassen sich Flackern, Kamerazittern",
                   centerX, screenHeight * 0.50f, 17.0f, Color{140, 146, 140, 220});
    DrawCenterText(font, "und Filmkorn abschalten.", centerX, screenHeight * 0.50f + 26.0f, 17.0f,
                   Color{140, 146, 140, 220});

    DrawCenterText(font, "ENTER - Verstanden", centerX, screenHeight * 0.72f, 21.0f,
                   WithAlpha(Color{196, 168, 118, 255}, 0.65f + 0.35f * std::sin(time * 3.0f)));
}

// ---------------------------------------------------------------------------
//  Ladebildschirm
// ---------------------------------------------------------------------------
void DrawLoadingScreen(Font font, const char* label, float progress, float time)
{
    if (font.texture.id == 0) font = GetFontDefault();

    const float screenWidth = static_cast<float>(GetScreenWidth());
    const float screenHeight = static_cast<float>(GetScreenHeight());
    const float centerX = screenWidth * 0.5f;

    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Color{4, 5, 6, 255});

    const float flicker = 0.92f + 0.08f * std::sin(time * 9.0f);
    DrawCenterText(font, "STATION 7", centerX, screenHeight * 0.34f, 58.0f,
                   WithAlpha(Color{206, 210, 202, 255}, flicker));
    DrawCenterText(font, "NACHTSCHICHT IN FLUEGEL B", centerX, screenHeight * 0.34f + 74.0f, 16.0f,
                   Color{120, 126, 120, 200});

    const Rectangle bar = Rectangle{centerX - 180.0f, screenHeight * 0.66f, 360.0f, 3.0f};
    DrawRectangleRec(bar, Color{40, 44, 42, 255});
    DrawRectangle(static_cast<int>(bar.x), static_cast<int>(bar.y),
                  static_cast<int>(bar.width * Clamp(progress, 0.0f, 1.0f)),
                  static_cast<int>(bar.height), Color{150, 132, 96, 255});

    if (label && *label)
        DrawCenterText(font, label, centerX, bar.y + 18.0f, 15.0f, Color{112, 118, 112, 210});
}

void DrawFade(float alpha)
{
    if (alpha <= 0.001f) return;
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(),
                  Color{0, 0, 0, static_cast<unsigned char>(Clamp(alpha, 0.0f, 1.0f) * 255.0f)});
}

void DrawCenterText(Font font, const char* text, float centerX, float y, float size, Color color)
{
    DrawTextCentered(font, text, centerX, y, size, 2.0f, color);
}

void DrawCenterTextShadow(Font font, const char* text, float centerX, float y, float size,
                          Color color)
{
    DrawTextCentered(font, text, centerX + 2.0f, y + 2.0f, size, 2.0f, Color{0, 0, 0, 160});
    DrawTextCentered(font, text, centerX, y, size, 2.0f, color);
}
} // namespace ui
