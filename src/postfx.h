// ============================================================================
//  postfx.h - 3D-Szene in eine Render-Textur zeichnen und mit GLSL nachbearbeiten
// ============================================================================
#pragma once

#include "raylib.h"

class PostFX
{
public:
    bool Init(int width, int height);
    void Unload();
    bool Ready() const { return ready; }

    // Szene rendern: Begin() -> 3D zeichnen -> End()
    void Begin();
    void End(float time, float danger, float hurtFlash);

    // Filmkorn und Farbfehler an/aus (Barrierefreiheit).
    void SetFilmLook(bool enabled);

    // Nach einer Fenstergroessenaenderung die Render-Textur neu anlegen.
    void Resize(int width, int height);

    RenderTexture2D Target() const { return target; }
    int Width() const { return target.texture.width; }
    int Height() const { return target.texture.height; }

private:
    RenderTexture2D target{};
    Shader shader{};
    int locResolution = -1;
    int locTime = -1;
    int locDanger = -1;
    int locHurt = -1;
    int locGrain = -1;
    int locAberration = -1;
    int locVignette = -1;
    bool ready = false;
    bool filmLook = true;
};
