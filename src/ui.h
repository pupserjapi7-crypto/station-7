// ============================================================================
//  ui.h - HUD, Menues, Overlays
// ============================================================================
#pragma once

#include <string>
#include <vector>

#include "raylib.h"

struct HudData
{
    int keycards = 0;
    int keysNeeded = 5;
    float battery = 1.0f;
    bool flashlightOn = true;
    float stamina = 1.0f;
    const char* prompt = nullptr;
    const char* message = nullptr;
    float messageAlpha = 0.0f;
    float timeSeconds = 0.0f;
};

namespace ui
{
// Laedt eine Systemschrift (Windows/Linux), sonst raylibs Bitmap-Font.
Font LoadFont();
void UnloadFont(Font& font);

void DrawHUD(Font font, const HudData& data);

void DrawMenu(Font font, const char* title, const char* subtitle,
              const std::vector<std::string>& items, int selected,
              const char* footer, float time);

void DrawControls(Font font, float time);

// Optionsmenue: links die Beschriftung, rechts der aktuelle Wert.
void DrawOptions(Font font, const std::vector<std::string>& labels,
                 const std::vector<std::string>& values, int selected,
                 const char* footer, float time);

// Hinweis zu Fotosensibilitaet beim ersten Start.
void DrawWarning(Font font, float time);

// Ladebildschirm waehrend des Aufbaus.
void DrawLoadingScreen(Font font, const char* label, float progress, float time);

void DrawFade(float alpha);

// Text horizontal um centerX zentriert
void DrawCenterText(Font font, const char* text, float centerX, float y, float size, Color color);
void DrawCenterTextShadow(Font font, const char* text, float centerX, float y, float size,
                          Color color);
} // namespace ui
