#include "player.h"

#include <algorithm>
#include <cmath>

#include "config.h"
#include "level.h"
#include "utils.h"

// ---------------------------------------------------------------------------
//  Startwerte
// ---------------------------------------------------------------------------
void Player::Reset(Vector3 spawn, float yawDegrees)
{
    feet = spawn;
    yaw = Deg2Rad(yawDegrees);
    pitch = 0.0f;

    currentSpeed = 0.0f;
    stamina = 1.0f;
    battery = 1.0f;
    flashlightOn = true;
    sprinting = false;
    staminaLocked = false;
    staminaCooldown = 0.0f;

    bobPhase = 0.0f;
    lastStepIndex = 0;
    steppedThisFrame = false;

    breathPhase = 0.0f;
    danger = 0.0f;
    shake = 0.0f;

    hidden = false;
    hiddenLocker = -1;
    hiddenEye = Vector3{0, 0, 0};

    flashOutput = 1.0f;
    flashFlickerTimer = 0.0f;
    flashDropout = false;
}

// ---------------------------------------------------------------------------
//  Blickrichtungen
// ---------------------------------------------------------------------------
Vector3 Player::Forward() const { return DirFromYawPitch(yaw, pitch); }

Vector3 Player::Right() const
{
    return Vector3{std::cos(yaw), 0.0f, -std::sin(yaw)};
}

Vector3 Player::EyePosition() const
{
    if (hidden) return hiddenEye;

    const Vector3 right = Right();
    const Vector3 offset = ComputeEyeOffset();
    return Vector3{
        feet.x + right.x * offset.x,
        feet.y + cfg::EYE_HEIGHT + offset.y,
        feet.z + right.z * offset.x
    };
}

// Kopfwackeln beim Gehen + Atembewegung im Stand
Vector3 Player::ComputeEyeOffset() const
{
    const float moveAmount = Clamp(currentSpeed / cfg::RUN_SPEED, 0.0f, 1.0f);

    // Gehen: seitliches Wanken und Vertikalbewegung
    float sideways = std::cos(bobPhase) * 0.028f * moveAmount;
    float vertical = std::sin(bobPhase * 2.0f) * 0.042f * moveAmount;

    // Atmen: nur wenn der Spieler fast steht
    const float idle = 1.0f - Clamp(currentSpeed / 1.2f, 0.0f, 1.0f);
    vertical += std::sin(breathPhase) * 0.012f * idle;

    // Zittern bei Gefahr
    const float t = static_cast<float>(GetTime());
    vertical += std::sin(t * 41.0f) * 0.004f * danger;
    sideways += std::sin(t * 33.0f) * 0.003f * danger;

    // Kurzer Stoss nach dem Erschrecken
    if (shake > 0.0f)
    {
        vertical += std::sin(t * 67.0f) * 0.02f * shake;
        sideways += std::cos(t * 53.0f) * 0.02f * shake;
    }

    return Vector3{sideways, vertical, 0.0f};
}

Camera3D Player::BuildCamera() const
{
    Camera3D camera{};
    camera.position = EyePosition();
    camera.target = Vector3Add(camera.position, Forward());

    // Roll (Kameraneigung) aus dem Gehen und aus Gefahr
    const float moveAmount = Clamp(currentSpeed / cfg::RUN_SPEED, 0.0f, 1.0f);
    const float t = static_cast<float>(GetTime());
    float roll = std::sin(bobPhase) * 0.012f * moveAmount;
    roll += std::sin(breathPhase * 0.63f) * 0.0025f * (1.0f - moveAmount);
    roll += std::sin(t * 29.0f) * 0.006f * danger;

    const Vector3 forward = Forward();
    camera.up = Vector3RotateByAxisAngle(Vector3{0, 1, 0}, forward, roll);

    camera.fovy = baseFov + 6.0f * (currentSpeed / cfg::RUN_SPEED);
    camera.projection = CAMERA_PERSPECTIVE;
    return camera;
}

// ---------------------------------------------------------------------------
//  Taschenlampe / Akku
// ---------------------------------------------------------------------------
void Player::UpdateFlashlight(float dt)
{
    if (flashlightOn && battery > 0.0f)
    {
        battery -= cfg::BATTERY_DRAIN * dt;
        if (battery <= 0.0f)
        {
            battery = 0.0f;
            flashlightOn = false;   // Akku leer -> Lampe aus
        }
    }

    if (!flashlightOn || battery <= 0.0f)
    {
        flashOutput = 0.0f;
        return;
    }

    // Grundhelligkeit sinkt mit dem Akkustand
    const float health = Clamp(battery / 0.40f, 0.0f, 1.0f);
    float output = 0.55f + 0.45f * health;

    // Unter 25 % fängt die Lampe an zu flackern (mit kurzen Aussetzern).
    if (battery < cfg::BATTERY_LOW)
    {
        flashFlickerTimer -= dt;
        if (flashFlickerTimer <= 0.0f)
        {
            flashFlickerTimer = RandomRange(0.05f, 0.35f);
            flashDropout = RandomRange(0.0f, 1.0f) < 0.32f;
        }
        if (flashDropout) output *= 0.12f;
        output *= 0.80f + 0.20f * std::sin(static_cast<float>(GetTime()) * 19.0f);
    }

    flashOutput = Clamp(output, 0.0f, 1.0f);
}

void Player::AddBattery(float amount)
{
    battery = Clamp(battery + amount, 0.0f, 1.0f);
    if (battery > 0.0f) flashOutput = 1.0f;
}

// ---------------------------------------------------------------------------
//  Verstecken
// ---------------------------------------------------------------------------
void Player::EnterLocker(Vector3 eyePosition, float lockerYaw, int lockerIndex)
{
    hidden = true;
    hiddenLocker = lockerIndex;
    hiddenEye = eyePosition;
    hiddenYaw = lockerYaw;
    yaw = lockerYaw;
    pitch = 0.0f;
    currentSpeed = 0.0f;
}

void Player::LeaveLocker()
{
    if (!hidden) return;

    // Vor dem Spind auftauchen (Blickrichtung zeigt aus dem Spind heraus).
    // 1.55 m Abstand, damit der Spieler sicher ausserhalb der blockierten
    // Spindzelle steht.
    const Vector3 forward = Vector3{-std::sin(hiddenYaw), 0.0f, -std::cos(hiddenYaw)};
    feet = Vector3{
        hiddenEye.x + forward.x * 1.55f,
        0.0f,
        hiddenEye.z + forward.z * 1.55f
    };
    hidden = false;
    hiddenLocker = -1;
}

// ---------------------------------------------------------------------------
//  Update
// ---------------------------------------------------------------------------
void Player::Update(float dt, const Level& level, const PlayerInput& input)
{
    steppedThisFrame = false;
    dt = Clamp(dt, 0.0f, 0.05f);   // grosse Zeitspruenge (Fenster verschoben) kappen

    // --- Umsehen ----------------------------------------------------------
    if (hidden)
    {
        // Im Spind ist der Blickwinkel begrenzt.
        yaw += input.mouseDelta.x * cfg::MOUSE_SENSITIVITY * lookSensitivity * 0.55f;
        pitch -= input.mouseDelta.y * cfg::MOUSE_SENSITIVITY * lookSensitivity * 0.55f;

        const float diff = std::remainder(yaw - hiddenYaw, 2.0f * PI);
        yaw = hiddenYaw + Clamp(diff, -0.55f, 0.55f);
        pitch = Clamp(pitch, -0.5f, 0.35f);
    }
    else
    {
        yaw -= input.mouseDelta.x * cfg::MOUSE_SENSITIVITY * lookSensitivity;
        pitch -= input.mouseDelta.y * cfg::MOUSE_SENSITIVITY * lookSensitivity;
        pitch = Clamp(pitch, -1.45f, 1.45f);
    }

    if (input.flashlightPressed) flashlightOn = !flashlightOn;

    // --- Bewegung ---------------------------------------------------------
    Vector2 wish = {0.0f, 0.0f};
    if (!hidden)
    {
        if (input.forward) wish.y += 1.0f;
        if (input.back)    wish.y -= 1.0f;
        if (input.left)    wish.x -= 1.0f;
        if (input.right)   wish.x += 1.0f;
    }

    const float wishLength = std::sqrt(wish.x * wish.x + wish.y * wish.y);
    if (wishLength > 0.0001f)
    {
        wish.x /= wishLength;
        wish.y /= wishLength;
    }

    // Sprinten nur mit Ausdauer und in Vorwaertsrichtung
    const bool wantsSprint = input.sprint && wish.y > 0.2f && !hidden;
    if (staminaLocked && stamina > 0.30f) staminaLocked = false;
    sprinting = wantsSprint && !staminaLocked && stamina > 0.0f;

    const float targetSpeed = (wishLength > 0.0f)
        ? (sprinting ? cfg::RUN_SPEED : cfg::WALK_SPEED)
        : 0.0f;

    // Weiche Beschleunigung/Abbremsung
    const float blend = 1.0f - std::exp(-14.0f * dt);
    currentSpeed += (targetSpeed - currentSpeed) * blend;

    if (currentSpeed < 0.01f) currentSpeed = 0.0f;

    if (wishLength > 0.0001f && currentSpeed > 0.0f)
    {
        const float forwardX = -std::sin(yaw);
        const float forwardZ = -std::cos(yaw);
        const float rightX = std::cos(yaw);
        const float rightZ = -std::sin(yaw);

        Vector3 direction = Vector3{
            rightX * wish.x + forwardX * wish.y,
            0.0f,
            rightZ * wish.x + forwardZ * wish.y
        };

        const float length = std::sqrt(direction.x * direction.x + direction.z * direction.z);
        if (length > 0.0001f)
        {
            direction.x /= length;
            direction.z /= length;
            feet.x += direction.x * currentSpeed * dt;
            feet.z += direction.z * currentSpeed * dt;
            level.ResolveCircle(feet, cfg::PLAYER_RADIUS);
        }
    }

    // --- Ausdauer ---------------------------------------------------------
    if (sprinting && currentSpeed > 1.0f)
    {
        stamina -= (cfg::STAMINA_DRAIN / 100.0f) * dt;
        staminaCooldown = cfg::STAMINA_REGEN_DELAY;
        if (stamina <= 0.0f)
        {
            stamina = 0.0f;
            staminaLocked = true;
            sprinting = false;
        }
    }
    else
    {
        if (staminaCooldown > 0.0f) staminaCooldown -= dt;
        else
        {
            const float regen = cfg::STAMINA_REGEN * (hidden ? 1.6f : 1.0f);
            stamina = Clamp(stamina + (regen / 100.0f) * dt, 0.0f, 1.0f);
        }
    }

    // --- Gehbewegung / Schritte ------------------------------------------
    if (!hidden && currentSpeed > 0.35f)
    {
        bobPhase += dt * (currentSpeed * 2.55f + 1.0f);

        const int stepIndex = static_cast<int>(bobPhase / PI);
        if (stepIndex != lastStepIndex)
        {
            lastStepIndex = stepIndex;
            steppedThisFrame = true;
            stepVolume = (currentSpeed > cfg::WALK_SPEED + 0.4f) ? 0.85f : 0.45f;
            stepPitch = RandomRange(0.92f, 1.09f);
            shake = std::max(shake, sprinting ? 0.35f : 0.12f);
        }
    }
    else
    {
        // Phase langsam zuruecksetzen, damit die Kamera nicht springt
        bobPhase += dt * 0.8f;
        lastStepIndex = static_cast<int>(bobPhase / PI);
    }

    // --- Atmen (schneller wenn ausser Atem) -------------------------------
    const float breathRate = 1.25f + (1.0f - stamina) * 1.15f + danger * 0.6f;
    breathPhase += dt * breathRate * 2.0f;

    // --- Kamerastoss abbauen ---------------------------------------------
    if (shake > 0.0f) shake = std::max(0.0f, shake - dt * 1.6f);

    // --- Akku -------------------------------------------------------------
    UpdateFlashlight(dt);
}
