// ============================================================================
//  utils.h - kleine Helfer (Pfade, Zufall, Mathematik, Text)
// ============================================================================
#pragma once

#include <string>
#include <vector>

#include "raylib.h"
#include "raymath.h"   // Vector3Add, Clamp, Vector3RotateByAxisAngle, ...

// Wandelt Grad in Bogenmass.
float Deg2Rad(float degrees);

// Zufallszahl in [min, max].
float RandomRange(float minValue, float maxValue);
int   RandomInt(int minValue, int maxValue);

// Vector3-Helfer
Vector3 Vec3(float x, float y, float z);
Vector3 DirFromYawPitch(float yawRad, float pitchRad); // Vorwaertsvektor
float   HorizontalDistance(Vector3 a, Vector3 b);
Vector2 ToXZ(Vector3 v);

// Kamerarichtung (forward) aus einer Camera3D.
Vector3 CameraForward(const Camera3D& camera);

// Text mit fester Laufweite zeichnen (Menues sehen damit ruhiger aus).
void DrawTextSpaced(Font font, const char* text, Vector2 position, float fontSize,
                    float spacing, Color color);

int MeasureTextSpaced(Font font, const char* text, float fontSize, float spacing);

// Zeichnet Text zentriert um centerX.
void DrawTextCentered(Font font, const char* text, float centerX, float y,
                      float fontSize, float spacing, Color color);

// --- Ladefortschritt -------------------------------------------------------
// Level- und Audioaufbau dauern einige Sekunden. Die Module melden ihren
// Fortschritt (0..1) an einen Handler, der den Ladebildschirm neu zeichnet.
using LoadProgressFn = void (*)(float fraction, const char* label);

void SetLoadProgressHandler(LoadProgressFn handler);
void ReportLoadProgress(float fraction, const char* label);
