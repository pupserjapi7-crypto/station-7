#include "postfx.h"

#include "embedded_shaders.h"
#include "utils.h"

bool PostFX::Init(int width, int height)
{
    target = LoadRenderTexture(width, height);
    if (target.id == 0)
    {
        TraceLog(LOG_ERROR, "PostFX: Render-Textur konnte nicht erstellt werden");
        return false;
    }
    // Textur-Filter glatt, damit Filmkorn nicht flimmert
    SetTextureFilter(target.texture, TEXTURE_FILTER_BILINEAR);

    // Nur Fragment-Shader: der Fullscreen-Quad nutzt raylibs Standard-Vertex-Shader.
    // Der Quelltext steckt einkompiliert in der EXE.
    shader = LoadShaderFromMemory(nullptr, kPostFragmentShader);
    if (shader.id == 0)
    {
        TraceLog(LOG_ERROR, "PostFX: Shader konnte nicht geladen werden");
        UnloadRenderTexture(target);
        return false;
    }

    locResolution = GetShaderLocation(shader, "resolution");
    locTime = GetShaderLocation(shader, "timeSec");
    locDanger = GetShaderLocation(shader, "dangerLevel");
    locHurt = GetShaderLocation(shader, "hurtFlash");
    locGrain = GetShaderLocation(shader, "grainAmount");
    locAberration = GetShaderLocation(shader, "aberration");
    locVignette = GetShaderLocation(shader, "vignetteStrength");

    const float resolution[2] = {static_cast<float>(width), static_cast<float>(height)};
    const float grain = 0.055f;
    const float aberration = 0.0011f;
    const float vignette = 0.62f;

    SetShaderValue(shader, locResolution, resolution, SHADER_UNIFORM_VEC2);
    SetShaderValue(shader, locGrain, &grain, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, locAberration, &aberration, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, locVignette, &vignette, SHADER_UNIFORM_FLOAT);

    filmLook = true;
    ready = true;
    return true;
}

void PostFX::Unload()
{
    if (!ready) return;
    UnloadShader(shader);
    UnloadRenderTexture(target);
    ready = false;
}

void PostFX::SetFilmLook(bool enabled)
{
    if (!ready) return;
    filmLook = enabled;

    const float grain = enabled ? 0.055f : 0.0f;
    const float aberration = enabled ? 0.0011f : 0.0f;
    SetShaderValue(shader, locGrain, &grain, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, locAberration, &aberration, SHADER_UNIFORM_FLOAT);
}

void PostFX::Resize(int width, int height)
{
    if (!ready || width <= 0 || height <= 0) return;
    if (width == target.texture.width && height == target.texture.height) return;

    UnloadRenderTexture(target);
    target = LoadRenderTexture(width, height);
    if (target.id == 0)
    {
        ready = false;
        TraceLog(LOG_ERROR, "PostFX: Render-Textur nach Resize nicht erstellt");
        return;
    }

    SetTextureFilter(target.texture, TEXTURE_FILTER_BILINEAR);

    const float resolution[2] = {static_cast<float>(width), static_cast<float>(height)};
    SetShaderValue(shader, locResolution, resolution, SHADER_UNIFORM_VEC2);

    // Nach dem Neuanlegen muessen die Schalter erneut gesetzt werden.
    SetFilmLook(filmLook);
}

void PostFX::Begin()
{
    BeginTextureMode(target);
    ClearBackground(BLACK);
}

void PostFX::End(float time, float danger, float hurtFlash)
{
    EndTextureMode();

    const float dangerValue = Clamp(danger, 0.0f, 1.0f);
    const float hurtValue = Clamp(hurtFlash, 0.0f, 1.0f);

    BeginShaderMode(shader);
    SetShaderValue(shader, locTime, &time, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, locDanger, &dangerValue, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, locHurt, &hurtValue, SHADER_UNIFORM_FLOAT);

    // Render-Texturen sind in OpenGL vertikal gespiegelt -> negative Hoehe
    const Rectangle source = Rectangle{
        0.0f, 0.0f,
        static_cast<float>(target.texture.width),
        -static_cast<float>(target.texture.height)
    };
    DrawTextureRec(target.texture, source, Vector2{0.0f, 0.0f}, WHITE);
    EndShaderMode();
}
