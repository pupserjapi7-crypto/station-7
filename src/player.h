// ============================================================================
//  player.h - Bewegung, Kamera, Ausdauer, Akku, Verstecken
// ============================================================================
#pragma once

#include <functional>

#include "raylib.h"
#include "raymath.h"

class Level;

struct PlayerInput
{
    bool forward = false;
    bool back = false;
    bool left = false;
    bool right = false;
    bool sprint = false;
    bool flashlightPressed = false;
    bool interactPressed = false;
    Vector2 mouseDelta{0.0f, 0.0f};
};

class Player
{
public:
    void Reset(Vector3 spawn, float yawDegrees);

    void Update(float dt, const Level& level, const PlayerInput& input);

    Camera3D BuildCamera() const;
    Vector3 EyePosition() const;
    Vector3 Forward() const;
    Vector3 Right() const;

    // Zustand von aussen setzen (Spiel-Logik)
    void SetDanger(float danger01) { danger = Clamp(danger01, 0.0f, 1.0f); }
    void EnterLocker(Vector3 eyePosition, float lockerYaw, int lockerIndex);
    void LeaveLocker();
    void AddBattery(float amount);

    // Einstellungen aus dem Optionsmenue
    void SetLookSensitivity(float multiplier) { lookSensitivity = Clamp(multiplier, 0.25f, 3.0f); }
    void SetBaseFieldOfView(float degrees) { baseFov = Clamp(degrees, 60.0f, 100.0f); }

    bool Hidden() const { return hidden; }
    bool FlashlightOn() const { return flashlightOn; }
    float FlashlightIntensity() const { return flashOutput; }
    float Stamina() const { return stamina; }
    float Battery() const { return battery; }
    int Keycards() const { return keycards; }
    void AddKeycard() { ++keycards; }

    bool TookStepThisFrame() const { return steppedThisFrame; }
    float StepVolume() const { return stepVolume; }
    float StepPitch() const { return stepPitch; }
    float CurrentSpeed() const { return currentSpeed; }
    bool Sprinting() const { return sprinting; }

    Vector3 feet{};
    float yaw = 0.0f;
    float pitch = 0.0f;

private:
    void UpdateFlashlight(float dt);
    Vector3 ComputeEyeOffset() const;

    float currentSpeed = 0.0f;
    float stamina = 1.0f;
    float battery = 1.0f;
    bool flashlightOn = true;
    bool sprinting = false;
    bool staminaLocked = false;
    float staminaCooldown = 0.0f;

    float bobPhase = 0.0f;
    int lastStepIndex = 0;
    bool steppedThisFrame = false;
    float stepVolume = 0.5f;
    float stepPitch = 1.0f;

    float breathPhase = 0.0f;
    float danger = 0.0f;
    float shake = 0.0f;

    bool hidden = false;
    int hiddenLocker = -1;
    float hiddenYaw = 0.0f;
    Vector3 hiddenEye{};

    float lookSensitivity = 1.0f;
    float baseFov = 72.0f;

    float flashOutput = 1.0f;
    float flashFlickerTimer = 0.0f;
    bool flashDropout = false;

    int keycards = 0;
};
