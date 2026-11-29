// ============================================================================
//  game.h - Spielzustand, Hauptschleife, Verbindung aller Systeme
// ============================================================================
#pragma once

#include <string>
#include <vector>

#include "raylib.h"

#include "audio.h"
#include "level.h"
#include "lighting.h"
#include "monster.h"
#include "player.h"
#include "postfx.h"
#include "ui.h"

class Game
{
public:
    bool Init();
    void Run();
    void Shutdown();

private:
    enum class State
    {
        Menu,
        Controls,
        Options,
        Playing,
        Panic,
        Paused,
        Dead,
        Won
    };

    void Update(float dt);
    void Draw();

    void UpdateMenu();
    void UpdateControls();
    void UpdateOptions();
    void AdjustOption(int direction);
    void LeaveOptions();
    void ApplySettings();
    void DrawLoading(float progress, const char* label);
    static void LoadProgressCallback(float fraction, const char* label);
    void UpdatePlaying(float dt);
    void UpdatePanic(float dt);
    void UpdatePaused();
    void UpdateDead();
    void UpdateWon();

    void StartRun();
    void ReturnToMenu();
    void EnterPanic();
    void Die();
    void WinGame();

    void HandleInteraction(bool interactPressed);
    void UpdateDanger(float dt);
    std::string FormatTime(float seconds) const;

    Camera3D CurrentCamera() const;
    Camera3D MenuCamera() const;

    void DrawWorld(const Camera3D& camera);
    void DrawOverlay(const Camera3D& camera);
    void DrawHUD();
    void DrawBloodOverlay(float amount);

    Level level;
    Player player;
    Monster monster;
    AudioSystem audio;
    Lighting lighting;
    PostFX postfx;
    Font font{};

    State state = State::Menu;
    State optionsReturn = State::Menu;
    int menuIndex = 0;
    int optionsIndex = 0;
    bool hintActive = false;
    bool showDebug = false;
    float monsterStepTimer = 0.6f;
    float panicTimer = 0.0f;

    static Game* activeGame;

    std::vector<std::string> mainMenuItems;
    std::vector<std::string> pauseMenuItems;
    std::vector<std::string> endMenuItems;

    float time = 0.0f;          // globale Uhr (Shader)
    float runTime = 0.0f;       // Zeit im aktuellen Durchlauf
    float introTimer = 0.0f;
    float fade = 1.0f;
    float danger = 0.0f;
    float hurtFlash = 0.0f;
    float deathTimer = 0.0f;

    float messageTimer = 0.0f;
    std::string message;
    std::string prompt;

    bool shouldClose = false;
    bool initialized = false;
};
