// ============================================================================
//  config.h - alle Tuning-Werte an einer Stelle
//  Wer das Spiel leichter/schwerer machen will, muss nur hier schrauben.
// ============================================================================
#pragma once

namespace cfg
{
// --- Fenster ---------------------------------------------------------------
inline constexpr int   SCREEN_WIDTH  = 1280;
inline constexpr int   SCREEN_HEIGHT = 720;
inline constexpr const char* WINDOW_TITLE = "STATION 7 - Nachtschicht";

// --- Level -----------------------------------------------------------------
inline constexpr float CELL_SIZE   = 2.6f;   // Kantenlaenge einer Rasterzelle (Meter)
inline constexpr float WALL_HEIGHT = 3.2f;   // Raumhoehe
inline constexpr int   KEYCARDS_NEEDED = 5;

// --- Spieler ---------------------------------------------------------------
inline constexpr float EYE_HEIGHT       = 1.66f;
inline constexpr float PLAYER_RADIUS    = 0.34f;
inline constexpr float WALK_SPEED       = 2.35f;  // m/s
inline constexpr float RUN_SPEED        = 4.45f;  // m/s
inline constexpr float MOUSE_SENSITIVITY = 0.0022f;

// Ausdauer
inline constexpr float STAMINA_DRAIN    = 24.0f;  // pro Sekunde beim Rennen
inline constexpr float STAMINA_REGEN    = 15.0f;  // pro Sekunde
inline constexpr float STAMINA_REGEN_DELAY = 0.9f;
inline constexpr float STAMINA_MIN_START   = 18.0f; // unter diesem Wert kein Sprint

// --- Taschenlampe / Akku ---------------------------------------------------
inline constexpr float BATTERY_DRAIN    = 0.011f; // pro Sekunde (ca. 90 s Dauerlicht)
inline constexpr float BATTERY_LOW      = 0.25f;  // ab hier flackert die Lampe
inline constexpr float BATTERY_PER_PICKUP = 0.35f;
inline constexpr float FLASH_RANGE      = 22.0f;
inline constexpr float FLASH_INNER_DEG  = 11.0f;
inline constexpr float FLASH_OUTER_DEG  = 27.0f;

// --- Monster ---------------------------------------------------------------
inline constexpr float MONSTER_PATROL_SPEED = 1.45f;
inline constexpr float MONSTER_HUNT_SPEED   = 3.45f;
inline constexpr float MONSTER_SIGHT_RANGE  = 17.0f;
inline constexpr float MONSTER_SIGHT_HALF_ANGLE = 40.0f; // Grad
inline constexpr float MONSTER_KILL_DISTANCE    = 1.05f;
inline constexpr float MONSTER_LOSE_SIGHT_TIME  = 4.0f;  // Sekunden bis "Suchen"
inline constexpr float MONSTER_SEARCH_TIME      = 9.0f;
inline constexpr float MONSTER_HEAR_WALK        = 4.5f;  // Meter Hoerradius
inline constexpr float MONSTER_HEAR_RUN         = 12.0f;

// --- Ambiente --------------------------------------------------------------
inline constexpr float FOG_DENSITY  = 0.055f;
inline constexpr float DANGER_RADIUS = 14.0f; // ab hier rotes Flackern

inline constexpr int TARGET_FPS = 144;
} // namespace cfg
