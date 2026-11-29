// ============================================================================
//  audio.h - prozedural erzeugte Klaenge + einfache 3D-Positionierung
//
//  Es werden keine Audiodateien geladen: alle Samples werden beim Start
//  synthetisiert (Drohnen, Schritte, Herzschlag, Atmen, Bruellen).
//  raylib bietet keine 3D-Audio-API, deshalb wird die Positionierung hier
//  selbst gemacht: Distanz -> Lautstaerke, Richtung -> Stereo-Pan.
// ============================================================================
#pragma once

#include "raylib.h"

class AudioSystem
{
public:
    bool Init();
    void Unload();
    bool Ready() const { return ready; }

    // Pro Frame: Ambient-Loop, Herzschlag, Monsteratmen
    void Update(float dt, Vector3 listenerPosition, Vector3 listenerForward,
                Vector3 monsterPosition, bool monsterActive);

    void PlayFootstep(float volume, float pitch);
    void PlayKeycardPickup();
    void PlayBatteryPickup();
    void PlayLocker();
    void PlayUiClick();
    void PlayLockedDoor();
    void PlayWin();
    void PlayDeath();
    void PlayJumpscare();
    void PlayMonsterRoar(Vector3 monsterPosition, Vector3 listenerPosition,
                         Vector3 listenerForward);

    void StopAll();

private:
    void PlaySpatial(Sound sound, Vector3 source, Vector3 listenerPosition,
                     Vector3 listenerForward, float maxDistance, float volume);

    bool ready = false;

    Sound ambient{};
    Sound footstep[3]{};
    Sound heartbeat[2]{};
    Sound breath{};
    Sound creak[3]{};
    Sound keycard{};
    Sound battery{};
    Sound locker{};
    Sound click{};
    Sound locked{};
    Sound win{};
    Sound death{};
    Sound roar{};
    Sound scream{};

    int heartbeatIndex = 0;
    float heartbeatTimer = 0.0f;
    float creakTimer = 6.0f;
    float breathVolume = 0.0f;
};
