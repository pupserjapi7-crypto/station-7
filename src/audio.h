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

    // Pro Frame: Ambient-Loop, Herzschlag, Monsteratmen.
    // monsterVisible = Sichtlinie zum Monster; ohne Sichtlinie klingt das
    // Atmen gedaempft, weil eine Wand dazwischen liegt.
    void Update(float dt, Vector3 listenerPosition, Vector3 listenerForward,
                Vector3 monsterPosition, bool monsterActive, bool monsterVisible);

    // Effektlautstaerke (Optionsmenue), 0..1
    void SetSfxGain(float gain);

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

    // Schwerer Schritt des Monsters, raeumlich positioniert.
    void PlayMonsterStep(Vector3 source, Vector3 listenerPosition,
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
    Sound monsterStep[2]{};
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
    float sfxGain = 1.0f;
};
