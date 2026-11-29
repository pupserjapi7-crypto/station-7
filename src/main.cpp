// ============================================================================
//  STATION 7 - First-Person-Horror (raylib, C++17)
//
//  Eine einzelne, portable EXE:
//    * Shader sind einkompiliert (siehe cmake/embedded_shaders.h.in)
//    * Texturen und Klaenge werden zur Laufzeit erzeugt
//    * unter Windows ist die Runtime statisch gelinkt und das Programm laeuft
//      als GUI-App (beim Doppelklick erscheint kein Konsolenfenster)
//
//  Start: station7.exe doppelklicken  (Windows)
//         ./station7                  (Linux)
// ============================================================================
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "raylib.h"
#include "game.h"

namespace
{
// Bei einer GUI-Anwendung gibt es keine Konsole, in der man Startfehler sehen
// koennte. Deshalb werden alle raylib-Meldungen gesammelt und - falls der Start
// scheitert - neben der EXE in station7-log.txt geschrieben.
std::string g_logBuffer;
bool g_startedSuccessfully = false;

void WriteFailureLog();

void CaptureTraceLog(int logLevel, const char* text, va_list args)
{
    char message[2048];
    vsnprintf(message, sizeof(message), text, args);

    const char* tag = "INFO";
    if (logLevel == LOG_FATAL) tag = "FATAL";
    else if (logLevel == LOG_ERROR) tag = "ERROR";
    else if (logLevel == LOG_WARNING) tag = "WARN";

    g_logBuffer += "[";
    g_logBuffer += tag;
    g_logBuffer += "] ";
    g_logBuffer += message;
    g_logBuffer += "\n";

    // Fehler sofort schreiben: scheitert die Grafikinitialisierung, beendet
    // sich raylib unter Umstaenden hart, sodass atexit gar nicht mehr laeuft.
    if (logLevel >= LOG_ERROR) WriteFailureLog();
}

void WriteFailureLog()
{
    if (g_startedSuccessfully) return;

    if (FILE* file = fopen("station7-log.txt", "w"))
    {
        fputs("STATION 7 konnte nicht gestartet werden.\n"
              "Haeufigste Ursache: kein OpenGL-3.3-Kontext (Treiber / Remotedesktop).\n\n",
              file);
        fputs(g_logBuffer.c_str(), file);
        fclose(file);
    }
}
} // namespace

int main()
{
    SetTraceLogCallback(CaptureTraceLog);
    std::atexit(WriteFailureLog);

    Game game;
    if (!game.Init())
    {
        WriteFailureLog();
        return 1;
    }

    g_startedSuccessfully = true;
    game.Run();
    game.Shutdown();
    return 0;
}
