// ============================================================================
//  lighting.h - Verwaltung des Welt-Shaders (Taschenlampe, Nebel, Ambient)
// ============================================================================
#pragma once

#include "raylib.h"

class Lighting
{
public:
    bool Load();
    void Unload();

    // Uniforms pro Frame setzen
    void SetCamera(Vector3 position, Vector3 direction);
    void SetFlashlight(Vector3 position, Vector3 direction, bool on, float intensity);
    void SetDanger(float danger01);
    void SetTime(float seconds);

    const Shader& GetShader() const { return shader; }

    // Setzt Shader + Textur auf ein Model (fuer alle Meshes/Materialien).
    static void ApplyMaterial(Model& model, const Shader& shader, Texture2D texture);

private:
    Shader shader{};
    bool loaded = false;

    int locFlashPos = -1;
    int locFlashDir = -1;
    int locFlashOn = -1;
    int locFlashIntensity = -1;
    int locViewPos = -1;
    int locDanger = -1;
    int locTime = -1;
};
