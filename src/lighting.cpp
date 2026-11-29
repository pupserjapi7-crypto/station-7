#include "lighting.h"

#include <cmath>

#include "config.h"
#include "embedded_shaders.h"
#include "utils.h"

bool Lighting::Load()
{
    // Shader stecken einkompiliert in der EXE (siehe cmake/embedded_shaders.h.in)
    shader = LoadShaderFromMemory(kWorldVertexShader, kWorldFragmentShader);

    // raylib setzt bei fehlgeschlagenem Kompilieren die Shader-ID auf 0.
    if (shader.id == 0)
    {
        TraceLog(LOG_ERROR, "Lighting: Welt-Shader konnte nicht geladen werden");
        return false;
    }

    loaded = true;

    locViewPos = GetShaderLocation(shader, "viewPos");
    locFlashPos = GetShaderLocation(shader, "flashPos");
    locFlashDir = GetShaderLocation(shader, "flashDir");
    locFlashOn = GetShaderLocation(shader, "flashOn");
    locFlashIntensity = GetShaderLocation(shader, "flashIntensity");
    locDanger = GetShaderLocation(shader, "dangerLevel");
    locTime = GetShaderLocation(shader, "timeSec");

    // --- konstante Werte einmalig hochladen -------------------------------
    const int locRange = GetShaderLocation(shader, "flashRange");
    const int locInner = GetShaderLocation(shader, "flashInner");
    const int locOuter = GetShaderLocation(shader, "flashOuter");
    const int locFlashColor = GetShaderLocation(shader, "flashColor");
    const int locAmbient = GetShaderLocation(shader, "ambientColor");
    const int locFogColor = GetShaderLocation(shader, "fogColor");
    const int locFogDensity = GetShaderLocation(shader, "fogDensity");

    const float range = cfg::FLASH_RANGE;
    const float inner = std::cos(Deg2Rad(cfg::FLASH_INNER_DEG));
    const float outer = std::cos(Deg2Rad(cfg::FLASH_OUTER_DEG));
    const float flashColor[3] = {1.0f, 0.94f, 0.82f};       // warmes Halogenlicht
    const float ambient[3] = {0.045f, 0.052f, 0.062f};      // fast schwarz, leicht blau
    const float fogColor[3] = {0.020f, 0.024f, 0.030f};     // kalte Nacht
    const float fogDensity = cfg::FOG_DENSITY;

    SetShaderValue(shader, locRange, &range, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, locInner, &inner, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, locOuter, &outer, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, locFlashColor, flashColor, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, locAmbient, ambient, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, locFogColor, fogColor, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, locFogDensity, &fogDensity, SHADER_UNIFORM_FLOAT);

    return true;
}

void Lighting::Unload()
{
    if (loaded)
    {
        UnloadShader(shader);
        loaded = false;
    }
}

void Lighting::SetCamera(Vector3 position, Vector3 direction)
{
    if (!loaded) return;
    const float pos[3] = {position.x, position.y, position.z};
    const float dir[3] = {direction.x, direction.y, direction.z};
    SetShaderValue(shader, locViewPos, pos, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, locFlashDir, dir, SHADER_UNIFORM_VEC3);
}

void Lighting::SetFlashlight(Vector3 position, Vector3 direction, bool on, float intensity)
{
    if (!loaded) return;
    const float pos[3] = {position.x, position.y, position.z};
    const float dir[3] = {direction.x, direction.y, direction.z};
    const float onValue = on ? 1.0f : 0.0f;
    const float intensityValue = Clamp(intensity, 0.0f, 1.5f);

    SetShaderValue(shader, locFlashPos, pos, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, locFlashDir, dir, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, locFlashOn, &onValue, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, locFlashIntensity, &intensityValue, SHADER_UNIFORM_FLOAT);
}

void Lighting::SetDanger(float danger01)
{
    if (!loaded) return;
    const float danger = Clamp(danger01, 0.0f, 1.0f);
    SetShaderValue(shader, locDanger, &danger, SHADER_UNIFORM_FLOAT);
}

void Lighting::SetTime(float seconds)
{
    if (!loaded) return;
    SetShaderValue(shader, locTime, &seconds, SHADER_UNIFORM_FLOAT);
}

void Lighting::ApplyMaterial(Model& model, const Shader& shaderRef, Texture2D texture)
{
    for (int i = 0; i < model.materialCount; ++i)
    {
        model.materials[i].shader = shaderRef;
        model.materials[i].maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
        model.materials[i].maps[MATERIAL_MAP_DIFFUSE].texture = texture;
        model.materials[i].maps[MATERIAL_MAP_DIFFUSE].value = 1.0f;
    }
}
