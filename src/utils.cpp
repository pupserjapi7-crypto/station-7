#include "utils.h"

#include <cmath>
#include <random>

namespace
{
LoadProgressFn g_progressHandler = nullptr;
}

void SetLoadProgressHandler(LoadProgressFn handler) { g_progressHandler = handler; }

void ReportLoadProgress(float fraction, const char* label)
{
    if (g_progressHandler)
        g_progressHandler(Clamp(fraction, 0.0f, 1.0f), label ? label : "");
}

float Deg2Rad(float degrees) { return degrees * (PI / 180.0f); }

// ---------------------------------------------------------------------------
//  Zufall
// ---------------------------------------------------------------------------
float RandomRange(float minValue, float maxValue)
{
    thread_local std::mt19937 rng{std::random_device{}()};
    std::uniform_real_distribution<float> dist(minValue, maxValue);
    return dist(rng);
}

int RandomInt(int minValue, int maxValue)
{
    thread_local std::mt19937 rng{std::random_device{}()};
    std::uniform_int_distribution<int> dist(minValue, maxValue);
    return dist(rng);
}

Vector3 Vec3(float x, float y, float z) { return Vector3{x, y, z}; }

Vector3 DirFromYawPitch(float yawRad, float pitchRad)
{
    // yaw = 0 zeigt nach -Z (klassische Kamera-Ausrichtung), +yaw dreht nach rechts
    const float cosPitch = std::cos(pitchRad);
    return Vector3{
        -std::sin(yawRad) * cosPitch,
        std::sin(pitchRad),
        -std::cos(yawRad) * cosPitch
    };
}

float HorizontalDistance(Vector3 a, Vector3 b)
{
    const float dx = a.x - b.x;
    const float dz = a.z - b.z;
    return std::sqrt(dx * dx + dz * dz);
}

Vector2 ToXZ(Vector3 v) { return Vector2{v.x, v.z}; }

Vector3 CameraForward(const Camera3D& camera)
{
    Vector3 dir = Vector3Subtract(camera.target, camera.position);
    const float len = Vector3Length(dir);
    return (len > 0.0001f) ? Vector3Scale(dir, 1.0f / len) : Vector3{0, 0, -1};
}

// ---------------------------------------------------------------------------
//  Text
// ---------------------------------------------------------------------------
void DrawTextSpaced(Font font, const char* text, Vector2 position, float fontSize,
                    float spacing, Color color)
{
    DrawTextEx(font, text, position, fontSize, spacing, color);
}

int MeasureTextSpaced(Font font, const char* text, float fontSize, float spacing)
{
    return static_cast<int>(MeasureTextEx(font, text, fontSize, spacing).x);
}

void DrawTextCentered(Font font, const char* text, float centerX, float y,
                      float fontSize, float spacing, Color color)
{
    const int width = MeasureTextSpaced(font, text, fontSize, spacing);
    DrawTextSpaced(font, text, Vector2{centerX - width * 0.5f, y}, fontSize, spacing, color);
}
