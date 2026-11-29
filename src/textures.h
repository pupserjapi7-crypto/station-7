// ============================================================================
//  textures.h - prozedural erzeugte Texturen
//
//  Das Spiel liefert keine Bilddateien mit: alle Oberflaechen werden beim
//  Start aus Rauschen, Gittern und Flecken generiert. Das haelt das Projekt
//  klein und macht es unabhaengig von Asset-Downloads.
// ============================================================================
#pragma once

#include "raylib.h"

namespace textures
{
void Load();
void Unload();

Texture2D Wall();     // Fliesen unten / Putz oben
Texture2D Floor();    // Kachelboden
Texture2D Ceiling();  // Deckenelemente
Texture2D Metal();    // Spinde, Tuerrahmen
Texture2D Glow();     // weicher Lichtfleck (Spind-Augen, Karten, Leuchte)
Texture2D Card();     // Schluesselkarte
Texture2D Door();     // Notausgang
Texture2D Blood();    // Blutspritzer fuer den Jumpscare (transparent)
}
