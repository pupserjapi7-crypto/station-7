#include "settings.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>

#include "raylib.h"
#include "utils.h"

namespace
{
Settings g_settings;

std::string BuildPath()
{
#ifdef _WIN32
    if (const char* appData = std::getenv("APPDATA"))
        if (*appData)
            return std::string(appData) + "\\Station7\\settings.ini";
#else
    if (const char* xdg = std::getenv("XDG_CONFIG_HOME"))
        if (*xdg)
            return std::string(xdg) + "/station7/settings.ini";
    if (const char* home = std::getenv("HOME"))
        if (*home)
            return std::string(home) + "/.config/station7/settings.ini";
#endif
    // Notfall: neben der EXE
    return "station7-settings.ini";
}

bool ReadBool(const char* value, bool fallback)
{
    if (std::strcmp(value, "1") == 0 || std::strcmp(value, "true") == 0) return true;
    if (std::strcmp(value, "0") == 0 || std::strcmp(value, "false") == 0) return false;
    return fallback;
}

void Trim(char* text)
{
    // fuehrende/abschliessende Leerzeichen und Zeilenenden entfernen
    char* start = text;
    while (*start == ' ' || *start == '\t') ++start;
    size_t length = std::strlen(start);
    while (length > 0 && (start[length - 1] == '\n' || start[length - 1] == '\r' ||
                          start[length - 1] == ' ' || start[length - 1] == '\t'))
        start[--length] = '\0';
    if (start != text) std::memmove(text, start, length + 1);
}
} // namespace

namespace settings
{
Settings& Current() { return g_settings; }

std::string Path() { return BuildPath(); }

void Load()
{
    const std::string path = BuildPath();
    FILE* file = std::fopen(path.c_str(), "r");
    if (!file)
    {
        TraceLog(LOG_INFO, "Einstellungen: %s nicht gefunden, nutze Defaults", path.c_str());
        return;
    }

    char line[256];
    while (std::fgets(line, sizeof(line), file))
    {
        Trim(line);
        if (line[0] == '#' || line[0] == ';' || line[0] == '[' || line[0] == '\0') continue;

        char* equals = std::strchr(line, '=');
        if (!equals) continue;
        *equals = '\0';

        char* key = line;
        char* value = equals + 1;
        Trim(key);
        Trim(value);

        if (std::strcmp(key, "masterVolume") == 0)
            g_settings.masterVolume = Clamp(std::strtof(value, nullptr), 0.0f, 1.0f);
        else if (std::strcmp(key, "sfxVolume") == 0)
            g_settings.sfxVolume = Clamp(std::strtof(value, nullptr), 0.0f, 1.0f);
        else if (std::strcmp(key, "mouseSensitivity") == 0)
            g_settings.mouseSensitivity = Clamp(std::strtof(value, nullptr), 0.25f, 3.0f);
        else if (std::strcmp(key, "fieldOfView") == 0)
            g_settings.fieldOfView = Clamp(std::strtof(value, nullptr), 60.0f, 100.0f);
        else if (std::strcmp(key, "fullscreen") == 0)
            g_settings.fullscreen = ReadBool(value, g_settings.fullscreen);
        else if (std::strcmp(key, "vsync") == 0)
            g_settings.vsync = ReadBool(value, g_settings.vsync);
        else if (std::strcmp(key, "reduceFlashing") == 0)
            g_settings.reduceFlashing = ReadBool(value, false);
        else if (std::strcmp(key, "cameraShake") == 0)
            g_settings.cameraShake = ReadBool(value, true);
        else if (std::strcmp(key, "filmGrain") == 0)
            g_settings.filmGrain = ReadBool(value, true);
        else if (std::strcmp(key, "warningSeen") == 0)
            g_settings.warningSeen = ReadBool(value, false);
    }

    std::fclose(file);
    TraceLog(LOG_INFO, "Einstellungen: %s geladen", path.c_str());
}

void Save()
{
    const std::string path = BuildPath();

    std::error_code error;
    const std::filesystem::path parent = std::filesystem::path(path).parent_path();
    if (!parent.empty())
        std::filesystem::create_directories(parent, error);

    FILE* file = std::fopen(path.c_str(), "w");
    if (!file)
    {
        TraceLog(LOG_WARNING, "Einstellungen: %s nicht schreibbar", path.c_str());
        return;
    }

    std::fprintf(file, "# STATION 7 - Einstellungen\n");
    std::fprintf(file, "masterVolume=%.2f\n", g_settings.masterVolume);
    std::fprintf(file, "sfxVolume=%.2f\n", g_settings.sfxVolume);
    std::fprintf(file, "mouseSensitivity=%.2f\n", g_settings.mouseSensitivity);
    std::fprintf(file, "fieldOfView=%.0f\n", g_settings.fieldOfView);
    std::fprintf(file, "fullscreen=%d\n", g_settings.fullscreen ? 1 : 0);
    std::fprintf(file, "vsync=%d\n", g_settings.vsync ? 1 : 0);
    std::fprintf(file, "reduceFlashing=%d\n", g_settings.reduceFlashing ? 1 : 0);
    std::fprintf(file, "cameraShake=%d\n", g_settings.cameraShake ? 1 : 0);
    std::fprintf(file, "filmGrain=%d\n", g_settings.filmGrain ? 1 : 0);
    std::fprintf(file, "warningSeen=%d\n", g_settings.warningSeen ? 1 : 0);
    std::fclose(file);
}
} // namespace settings
