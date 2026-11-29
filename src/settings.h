// ============================================================================
//  settings.h - vom Spieler einstellbare Werte
//
//  Alles, was im Optionsmenue steht, landet in einer kleinen INI-Datei im
//  Benutzerprofil (%APPDATA%/Station7/settings.ini). Die Konstanten aus
//  config.h bleiben die Defaults, falls die Datei fehlt oder unlesbar ist.
// ============================================================================
#pragma once

#include <string>

struct Settings
{
    float masterVolume = 0.85f;      // 0..1
    float sfxVolume = 1.0f;          // 0..1, relativ zur Gesamtlautstaerke
    float mouseSensitivity = 1.0f;   // Faktor auf cfg::MOUSE_SENSITIVITY
    float fieldOfView = 72.0f;       // Grund-Sichtfeld in Grad

    bool fullscreen = false;
    bool vsync = true;

    // Barrierefreiheit
    bool reduceFlashing = false;     // Flackerlicht/Blitze daempfen
    bool cameraShake = true;         // Kamera-Zittern bei Panik/Jumpscare
    bool filmGrain = true;           // Filmkorn + Farbfehler

    // Wurde der Hinweis zu Fotosensibilitaet schon bestaetigt?
    bool warningSeen = false;
};

namespace settings
{
// Aktuelle Einstellungen (immer gueltig, Defaults bis Load()).
Settings& Current();

// Datei im Benutzerprofil lesen/schreiben. Fehlende oder defekte Werte werden
// auf die Defaults bzw. in den gueltigen Bereich zurueckgesetzt.
void Load();
void Save();

// Pfad der INI-Datei (fuer Logausgaben und Fehlersuche).
std::string Path();
} // namespace settings
