#include "game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "config.h"
#include "settings.h"
#include "textures.h"
#include "utils.h"

namespace
{
// Dauer des Jumpscares nach dem Tod: so lange gehoert der Bildschirm dem
// Monster, danach erscheint das Tod-Menue.
constexpr float kScareDuration = 1.5f;
constexpr float kPanicDuration = 1.6f;   // Vorlauf vor dem Sprung

// Menue-Steuerung: gibt 0 = nichts, 1 = Auswahl geaendert, 2 = bestaetigt
int MenuInput(int& index, int count)
{
    if (count <= 0) return 0;

    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
    {
        index = (index + 1) % count;
        return 1;
    }
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
    {
        index = (index + count - 1) % count;
        return 1;
    }
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE))
        return 2;

    return 0;
}
} // namespace

// ---------------------------------------------------------------------------
//  Initialisierung
// ---------------------------------------------------------------------------
bool Game::Init()
{
    activeGame = this;
    settings::Load();

    // Kein MSAA: die 3D-Szene wird ohnehin in eine Render-Textur gezeichnet und
    // danach nachbearbeitet. Das spart Speicher und laeuft auch auf schwachen
    // oder virtuellen GPUs, die kein Multisampling anbieten.
    unsigned int flags = 0;
    if (settings::Current().vsync) flags |= FLAG_VSYNC_HINT;
    if (settings::Current().fullscreen) flags |= FLAG_FULLSCREEN_MODE;
    SetConfigFlags(flags);

    InitWindow(cfg::SCREEN_WIDTH, cfg::SCREEN_HEIGHT, cfg::WINDOW_TITLE);

    if (!IsWindowReady())
    {
        TraceLog(LOG_ERROR, "Fenster konnte nicht erstellt werden");
        return false;
    }

    // ESC soll nicht das Fenster schliessen - ESC ist die Pause.
    SetExitKey(KEY_NULL);
    SetTargetFPS(cfg::TARGET_FPS);
    SetTraceLogLevel(LOG_INFO);

    // Ab hier sofort etwas zeichnen: der Aufbau von Level und Klaengen dauert
    // einige Sekunden, in denen das Fenster sonst schwarz bleibt.
    DrawLoading(0.02f, "Initialisierung");

    textures::Load();
    DrawLoading(0.12f, "Oberflaechen");

    if (!lighting.Load()) return false;
    DrawLoading(0.16f, "Shader");

    if (!postfx.Init(cfg::SCREEN_WIDTH, cfg::SCREEN_HEIGHT))
        TraceLog(LOG_WARNING, "PostFX nicht verfuegbar - spiele ohne Nachbearbeitung");
    postfx.SetFilmLook(settings::Current().filmGrain);
    DrawLoading(0.20f, "Nachbearbeitung");

    if (!level.Load(lighting.GetShader())) return false;
    DrawLoading(0.72f, "Krankenhaus");

    if (!monster.Load(lighting.GetShader())) return false;
    DrawLoading(0.80f, "Monster");

    monster.Reset(level.monsterStart, level);
    player.Reset(level.playerStart, 0.0f);

    font = ui::LoadFont();
    DrawLoading(0.84f, "Schrift");

    // Die Sound-Synthese meldet ihren Fortschritt selbst (0.86 .. 0.98).
    SetLoadProgressHandler(&Game::LoadProgressCallback);
    audio.Init();   // ohne Audiogeraet laeuft das Spiel trotzdem
    SetLoadProgressHandler(nullptr);

    ApplySettings();
    DrawLoading(1.0f, "Fertig");

    mainMenuItems = {"NEUE NACHT", "STEUERUNG", "EINSTELLUNGEN", "BEENDEN"};
    pauseMenuItems = {"FORTSETZEN", "NEUSTART", "EINSTELLUNGEN", "HAUPTMENUE"};
    endMenuItems = {"NEUSTART", "HAUPTMENUE"};

    state = State::Menu;
    menuIndex = 0;
    fade = 1.0f;
    hintActive = !settings::Current().warningSeen;

    DisableCursor();
    EnableCursor();   // Menue: Maus sichtbar

    initialized = true;
    return true;
}

Game* Game::activeGame = nullptr;

void Game::LoadProgressCallback(float fraction, const char* label)
{
    if (activeGame) activeGame->DrawLoading(fraction, label);
}

// Ein einzelnes, sofort sichtbares Bild waehrend des Aufbaus.
void Game::DrawLoading(float progress, const char* label)
{
    BeginDrawing();
    ClearBackground(Color{4, 5, 6, 255});
    ui::DrawLoadingScreen(font, label, progress, static_cast<float>(GetTime()));
    EndDrawing();
}

// Einstellungen auf die laufenden Systeme anwenden.
void Game::ApplySettings()
{
    const Settings& s = settings::Current();

    SetMasterVolume(s.masterVolume);
    audio.SetSfxGain(s.sfxVolume);
    player.SetLookSensitivity(s.mouseSensitivity);
    player.SetBaseFieldOfView(s.fieldOfView);

    if (s.fullscreen != IsWindowFullscreen()) ToggleFullscreen();

    if (s.vsync) SetWindowState(FLAG_VSYNC_HINT);
    else ClearWindowState(FLAG_VSYNC_HINT);

    postfx.SetFilmLook(s.filmGrain);
}

void Game::Shutdown()
{
    if (!initialized) return;

    audio.Unload();
    ui::UnloadFont(font);
    monster.Unload();
    level.Unload();
    postfx.Unload();
    textures::Unload();
    lighting.Unload();
    CloseWindow();

    initialized = false;
}

// ---------------------------------------------------------------------------
//  Hauptschleife
// ---------------------------------------------------------------------------
void Game::Run()
{
    while (!WindowShouldClose() && !shouldClose)
    {
        Update(GetFrameTime());
        Draw();
    }
}

void Game::Update(float dt)
{
    time += dt;
    dt = Clamp(dt, 0.0f, 0.05f);

    // F12: Bildschirmfoto als PNG neben die EXE - funktioniert in jedem
    // Zustand (Menue, Spiel, Pause) und ist beim Melden von Fehlern hilfreich.
    if (IsKeyPressed(KEY_F12))
    {
        TakeScreenshot("station7-shot.png");
        message = "Screenshot: station7-shot.png";
        messageTimer = 2.5f;
    }

    hurtFlash = std::max(0.0f, hurtFlash - dt * 1.6f);
    if (messageTimer > 0.0f) messageTimer -= dt;

    switch (state)
    {
        case State::Menu: UpdateMenu(); break;
        case State::Controls: UpdateControls(); break;
        case State::Options: UpdateOptions(); break;
        case State::Playing: UpdatePlaying(dt); break;
        case State::Panic: UpdatePanic(dt); break;
        case State::Paused: UpdatePaused(); break;
        case State::Dead: UpdateDead(); break;
        case State::Won: UpdateWon(); break;
    }

    // Ambient und ferne Geraeusche laufen auch in Menues/Pausen weiter.
    if (state == State::Menu || state == State::Controls || state == State::Options ||
        state == State::Paused)
    {
        const Camera3D camera = CurrentCamera();
        audio.Update(dt, camera.position, CameraForward(camera), monster.Position(), false, true);
    }
}

// ---------------------------------------------------------------------------
//  Menues
// ---------------------------------------------------------------------------
void Game::UpdateMenu()
{
    // Warnhinweis beim ersten Start: eine Taste, dann geht es ins Menue.
    if (hintActive)
    {
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) ||
            IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ESCAPE))
        {
            hintActive = false;
            settings::Current().warningSeen = true;
            settings::Save();
            audio.PlayUiClick();
        }
        return;
    }

    const int action = MenuInput(menuIndex, static_cast<int>(mainMenuItems.size()));
    if (action == 1) audio.PlayUiClick();

    if (action == 2)
    {
        audio.PlayUiClick();
        switch (menuIndex)
        {
            case 0: StartRun(); break;
            case 1: state = State::Controls; break;
            case 2:
                optionsReturn = State::Menu;
                optionsIndex = 0;
                state = State::Options;
                break;
            default: shouldClose = true; break;
        }
    }

    if (IsKeyPressed(KEY_ESCAPE)) shouldClose = true;
}

void Game::UpdateControls()
{
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_KP_ENTER))
    {
        audio.PlayUiClick();
        state = State::Menu;
        menuIndex = 0;
    }
}

void Game::UpdatePaused()
{
    const int action = MenuInput(menuIndex, static_cast<int>(pauseMenuItems.size()));
    if (action == 1) audio.PlayUiClick();

    if (action == 2)
    {
        audio.PlayUiClick();
        switch (menuIndex)
        {
            case 0:
                state = State::Playing;
                DisableCursor();
                break;
            case 1: StartRun(); break;
            case 2:
                optionsReturn = State::Paused;
                optionsIndex = 0;
                state = State::Options;
                EnableCursor();
                break;
            default: ReturnToMenu(); break;
        }
    }

    if (IsKeyPressed(KEY_ESCAPE))
    {
        state = State::Playing;
        DisableCursor();
    }
}

void Game::UpdateDead()
{
    deathTimer += GetFrameTime();

    // Waehrend des Schrecks nur zusehen - Menue erst danach bedienbar.
    if (deathTimer < kScareDuration) return;
    EnableCursor();

    const int action = MenuInput(menuIndex, static_cast<int>(endMenuItems.size()));
    if (action == 1) audio.PlayUiClick();
    if (action == 2)
    {
        audio.PlayUiClick();
        if (menuIndex == 0) StartRun();
        else ReturnToMenu();
        return;
    }

    if (IsKeyPressed(KEY_R)) StartRun();
    if (IsKeyPressed(KEY_ESCAPE)) ReturnToMenu();
}

void Game::UpdateWon()
{
    const int action = MenuInput(menuIndex, static_cast<int>(endMenuItems.size()));
    if (action == 1) audio.PlayUiClick();
    if (action == 2)
    {
        audio.PlayUiClick();
        if (menuIndex == 0) StartRun();
        else ReturnToMenu();
        return;
    }

    if (IsKeyPressed(KEY_R)) StartRun();
    if (IsKeyPressed(KEY_ESCAPE)) ReturnToMenu();
}

// ---------------------------------------------------------------------------
//  Einstellungen
// ---------------------------------------------------------------------------
void Game::UpdateOptions()
{
    constexpr int kRows = 10;

    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
    {
        optionsIndex = (optionsIndex + 1) % kRows;
        audio.PlayUiClick();
    }
    else if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
    {
        optionsIndex = (optionsIndex + kRows - 1) % kRows;
        audio.PlayUiClick();
    }
    else if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A))
    {
        AdjustOption(-1);
    }
    else if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D))
    {
        AdjustOption(1);
    }
    else if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))
    {
        // ENTER schaltet Schalter um und verlaesst die Seite beim letzten Punkt.
        if (optionsIndex >= 4 && optionsIndex <= 8) AdjustOption(1);
        else if (optionsIndex == kRows - 1) LeaveOptions();
    }

    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE))
        LeaveOptions();
}

void Game::AdjustOption(int direction)
{
    Settings& s = settings::Current();
    const float step = static_cast<float>(direction);

    switch (optionsIndex)
    {
        case 0: s.masterVolume = Clamp(s.masterVolume + 0.05f * step, 0.0f, 1.0f); break;
        case 1: s.sfxVolume = Clamp(s.sfxVolume + 0.05f * step, 0.0f, 1.0f); break;
        case 2: s.mouseSensitivity = Clamp(s.mouseSensitivity + 0.10f * step, 0.3f, 2.5f); break;
        case 3: s.fieldOfView = Clamp(s.fieldOfView + 2.0f * step, 60.0f, 100.0f); break;
        case 4: s.fullscreen = !s.fullscreen; break;
        case 5: s.vsync = !s.vsync; break;
        case 6: s.reduceFlashing = !s.reduceFlashing; break;
        case 7: s.cameraShake = !s.cameraShake; break;
        case 8: s.filmGrain = !s.filmGrain; break;
        default: return;
    }

    ApplySettings();
    settings::Save();
    audio.PlayUiClick();
}

void Game::LeaveOptions()
{
    settings::Save();
    audio.PlayUiClick();
    state = optionsReturn;
    menuIndex = 0;

    if (state == State::Playing) DisableCursor();
    else EnableCursor();
}

// ---------------------------------------------------------------------------
//  Durchlauf starten / beenden
// ---------------------------------------------------------------------------
void Game::StartRun()
{
    for (Pickup& pickup : level.pickups) pickup.taken = false;

    player.Reset(level.playerStart, 0.0f);
    monster.Reset(level.monsterStart, level);

    runTime = 0.0f;
    introTimer = 0.0f;
    fade = 1.0f;
    danger = 0.0f;
    hurtFlash = 0.0f;
    deathTimer = 0.0f;
    messageTimer = 0.0f;
    message.clear();
    prompt.clear();

    audio.StopAll();
    state = State::Playing;
    menuIndex = 0;
    DisableCursor();
}

void Game::ReturnToMenu()
{
    audio.StopAll();
    state = State::Menu;
    menuIndex = 0;
    EnableCursor();
    fade = 1.0f;
    danger = 0.0f;
    hurtFlash = 0.0f;
    messageTimer = 0.0f;
    prompt.clear();
}

// ---------------------------------------------------------------------------
//  Vorlauf vor dem Jumpscare: die Lampe flackert, das Herz rast, die Kamera
//  zittert - erst danach springt das Monster.
// ---------------------------------------------------------------------------
void Game::EnterPanic()
{
    if (state != State::Playing) return;

    state = State::Panic;
    panicTimer = 0.0f;
    // Nicht 1,0: die Bedrohungsstufe faerbt das ganze Bild rot und macht den
    // Gang unlesbar. Der Herzschlag haengt ohnehin an der Naehe, nicht daran.
    danger = 0.72f;
    player.SetDanger(0.72f);
    prompt.clear();
    messageTimer = 0.0f;

    // Einmaliges Bruellen als Startschuss; der Herzschlag kommt aus dem
    // normalen Audio-Update, weil das Monster direkt vor dem Spieler steht.
    audio.PlayMonsterRoar(monster.Position(), player.EyePosition(), player.Forward());
}

void Game::UpdatePanic(float dt)
{
    panicTimer += dt;

    // Bedrohung hoch halten, damit Herzschlag und Shader anschlagen.
    danger = 0.72f;
    player.SetDanger(0.72f);
    audio.Update(dt, player.EyePosition(), player.Forward(), monster.Position(), true, true);

    if (panicTimer >= kPanicDuration) Die();
}

void Game::Die()
{
    if (state != State::Playing && state != State::Panic) return;

    state = State::Dead;
    deathTimer = 0.0f;
    hurtFlash = 1.0f;
    menuIndex = 0;
    prompt.clear();
    audio.StopAll();
    audio.PlayJumpscare();   // Kreischen statt leiser Todes-Ton
    DisableCursor();         // waehrend des Schrecks kein Mauszeiger
}

void Game::WinGame()
{
    if (state != State::Playing) return;

    state = State::Won;
    menuIndex = 0;
    prompt.clear();
    audio.StopAll();
    audio.PlayWin();
    EnableCursor();
}

// ---------------------------------------------------------------------------
//  Spiel-Update
// ---------------------------------------------------------------------------
void Game::UpdatePlaying(float dt)
{
    // Fenster im Hintergrund: anhalten statt weiterlaufen zu lassen.
    if (introTimer > 1.0f && !IsWindowFocused())
    {
        state = State::Paused;
        menuIndex = 0;
        EnableCursor();
        return;
    }

    runTime += dt;
    introTimer += dt;
    fade = std::max(0.0f, fade - dt * 0.55f);


    PlayerInput input;
    input.forward = IsKeyDown(KEY_W) || IsKeyDown(KEY_UP);
    input.back = IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN);
    input.left = IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT);
    input.right = IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT);
    input.sprint = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    input.mouseDelta = GetMouseDelta();
    input.flashlightPressed = IsKeyPressed(KEY_F);
    input.interactPressed = IsKeyPressed(KEY_E);

    player.Update(dt, level, input);

    // Schritte hoerbar machen und dem Monster "melden"
    float noiseRadius = 0.0f;
    if (player.TookStepThisFrame())
    {
        audio.PlayFootstep(player.StepVolume(), player.StepPitch());
        noiseRadius = player.Sprinting() ? cfg::MONSTER_HEAR_RUN : cfg::MONSTER_HEAR_WALK;
    }

    monster.Update(dt, level, player, noiseRadius);

    if (monster.SpottedThisFrame())
        audio.PlayMonsterRoar(monster.Position(), player.EyePosition(), player.Forward());

    // Schwere Schritte: verraten, wo das Monster laeuft, auch wenn man es nicht sieht.
    const float monsterSpeed = monster.CurrentSpeed();
    if (monsterSpeed > 0.25f)
    {
        monsterStepTimer -= dt * monsterSpeed;
        if (monsterStepTimer <= 0.0f)
        {
            monsterStepTimer = 1.35f;
            audio.PlayMonsterStep(monster.Position(), player.EyePosition(), player.Forward());
        }
    }

    HandleInteraction(input.interactPressed);
    UpdateDanger(dt);

    // --- Tod durch Beruehrung / Entdeckung im Spind ------------------------
    const float distance = monster.DistanceToPlayer();
    const bool touched = (!player.Hidden() && distance < cfg::MONSTER_KILL_DISTANCE);
    if (touched || (player.Hidden() && monster.FoundPlayer()))
    {
        EnterPanic();
        return;
    }

    const bool monsterVisible = level.HasLineOfSight(player.EyePosition(), monster.Position());
    audio.Update(dt, player.EyePosition(), player.Forward(), monster.Position(), true,
                 monsterVisible);

    if (IsKeyPressed(KEY_ESCAPE))
    {
        state = State::Paused;
        menuIndex = 0;
        audio.PlayUiClick();
        EnableCursor();
    }
}

void Game::UpdateDanger(float dt)
{
    const float distance = monster.DistanceToPlayer();

    float target = 0.0f;
    if (monster.Chasing()) target = 0.62f;
    if (distance < cfg::DANGER_RADIUS)
        target = std::max(target, 1.0f - distance / cfg::DANGER_RADIUS);
    if (player.Hidden()) target *= 0.35f;

    danger += (target - danger) * (1.0f - std::exp(-2.2f * dt));
    player.SetDanger(danger);
}

// ---------------------------------------------------------------------------
//  Interaktion (E): Spind, Karten, Batterien, Notausgang
// ---------------------------------------------------------------------------
void Game::HandleInteraction(bool interactPressed)
{
    prompt.clear();

    // --- Im Spind ---------------------------------------------------------
    if (player.Hidden())
    {
        prompt = "E - Spind verlassen";
        if (interactPressed)
        {
            player.LeaveLocker();
            audio.PlayLocker();
        }
        return;
    }

    // --- Vor einem Spind --------------------------------------------------
    for (size_t i = 0; i < level.lockers.size(); ++i)
    {
        const LockerSpot& locker = level.lockers[i];
        if (HorizontalDistance(player.feet, locker.position) < 1.8f)
        {
            prompt = "E - Im Spind verstecken";
            if (interactPressed)
            {
                player.EnterLocker(locker.eyePosition, locker.yaw, static_cast<int>(i));
                audio.PlayLocker();
            }
            return;
        }
    }

    // --- Karten und Batterien --------------------------------------------
    for (Pickup& pickup : level.pickups)
    {
        if (pickup.taken) continue;
        if (HorizontalDistance(player.feet, pickup.position) > 1.7f) continue;

        if (pickup.type == PickupType::Keycard)
        {
            prompt = "E - Schluesselkarte nehmen";
            if (interactPressed)
            {
                pickup.taken = true;
                player.AddKeycard();
                audio.PlayKeycardPickup();
                message = std::string("Schluesselkarte ") + std::to_string(player.Keycards())
                        + " von " + std::to_string(cfg::KEYCARDS_NEEDED) + " gefunden";
                messageTimer = 3.2f;

                if (player.Keycards() >= cfg::KEYCARDS_NEEDED)
                {
                    message = "Alle Karten! Der Notausgang liegt im Norden.";
                    messageTimer = 4.5f;
                }
            }
        }
        else
        {
            prompt = "E - Batterie nehmen";
            if (interactPressed)
            {
                pickup.taken = true;
                player.AddBattery(cfg::BATTERY_PER_PICKUP);
                audio.PlayBatteryPickup();
                message = "Batterie gefunden";
                messageTimer = 2.2f;
            }
        }
        return;
    }

    // --- Notausgang -------------------------------------------------------
    if (HorizontalDistance(player.feet, level.exitPosition) < 2.2f)
    {
        if (player.Keycards() >= cfg::KEYCARDS_NEEDED)
        {
            prompt = "E - Flucht antreten";
            if (interactPressed) WinGame();
        }
        else
        {
            prompt = std::string("Notausgang verschlossen - ")
                   + std::to_string(player.Keycards()) + "/"
                   + std::to_string(cfg::KEYCARDS_NEEDED) + " Karten";
            if (interactPressed) audio.PlayLockedDoor();
        }
    }
}

std::string Game::FormatTime(float seconds) const
{
    const int total = static_cast<int>(seconds);
    const int minutes = total / 60;
    const int secs = total % 60;
    return TextFormat("%02d:%02d", minutes, secs);
}

// ---------------------------------------------------------------------------
//  Kamera
// ---------------------------------------------------------------------------
Camera3D Game::MenuCamera() const
{
    // Langsame Kamerafahrt im Hauptkorridor als Menue-Hintergrund
    const Vector3 corridor = level.CellCenter(15, 17);
    const float drift = std::sin(time * 0.23f) * 0.5f;

    Camera3D camera{};
    camera.position = Vector3{corridor.x + drift, 1.66f, corridor.z};
    camera.target = Vector3Add(camera.position,
                               DirFromYawPitch(std::sin(time * 0.18f) * 0.22f, -0.02f));
    camera.up = Vector3{0, 1, 0};
    camera.fovy = 68.0f;
    camera.projection = CAMERA_PERSPECTIVE;
    return camera;
}

Camera3D Game::CurrentCamera() const
{
    if (state == State::Menu || state == State::Controls) return MenuCamera();

    Camera3D camera = player.BuildCamera();

    if (state == State::Dead && deathTimer >= kScareDuration)
    {
        // Erst nach dem Schreck sackt die Kamera zu Boden und kippt zur Seite.
        const float t = Clamp((deathTimer - kScareDuration) / 1.2f, 0.0f, 1.0f);
        const Vector3 forward = player.Forward();
        camera.position.y -= t * 1.05f;
        camera.target = Vector3{
            camera.position.x + forward.x * 2.0f,
            camera.position.y - 0.8f * t,
            camera.position.z + forward.z * 2.0f
        };
        camera.up = Vector3RotateByAxisAngle(Vector3{0, 1, 0}, forward, t * 0.55f);
        camera.fovy = 74.0f;
    }

    return camera;
}

// ---------------------------------------------------------------------------
//  Zeichnen
// ---------------------------------------------------------------------------
void Game::DrawWorld(const Camera3D& camera)
{
    level.DrawStatic();
    level.DrawProps(camera, time);

    if (state == State::Dead)
    {
        // Nur waehrend des Schrecks steht das Monster im Bild; danach bleibt
        // der Raum leer hinter dem Tod-Menue.
        if (deathTimer < kScareDuration)
            monster.DrawJumpscare(camera, deathTimer / kScareDuration);
    }
    else
    {
        monster.Draw(camera, time);
    }
}

void Game::Draw()
{
    // Nach Fenstergroessenaenderung (Vollbild, Resize) die Render-Textur anpassen.
    if (postfx.Ready() && (postfx.Width() != GetScreenWidth() ||
                           postfx.Height() != GetScreenHeight()))
        postfx.Resize(GetScreenWidth(), GetScreenHeight());

    const Settings& prefs = settings::Current();

    BeginDrawing();
    ClearBackground(Color{2, 3, 4, 255});

    Camera3D camera = CurrentCamera();
    Vector3 forward = CameraForward(camera);
    const bool inMenu = (state == State::Menu || state == State::Controls);

    // Jumpscare: die Kamera zittert und das Sichtfeld reisst auf.
    if (state == State::Dead && deathTimer < kScareDuration)
    {
        const float scare = 1.0f - deathTimer / kScareDuration;
        const float jitter = prefs.cameraShake ? 0.14f * scare : 0.0f;
        camera.position.x += RandomRange(-jitter, jitter);
        camera.position.y += RandomRange(-jitter, jitter);
        camera.target.x += RandomRange(-jitter, jitter);
        camera.target.y += RandomRange(-jitter, jitter);
        camera.fovy += 26.0f * scare;
        forward = CameraForward(camera);
    }

    // Panik-Vorlauf: Kamera zittert, das Sichtfeld reisst langsam auf.
    float flicker = 1.0f;
    if (state == State::Panic)
    {
        const float k = Clamp(panicTimer / kPanicDuration, 0.0f, 1.0f);
        const float jitter = prefs.cameraShake ? (0.02f + 0.09f * k) : 0.0f;
        camera.position.x += RandomRange(-jitter, jitter);
        camera.position.y += RandomRange(-jitter, jitter);
        camera.fovy += 8.0f * k;
        forward = CameraForward(camera);

        if (prefs.reduceFlashing)
        {
            // Kein Stroboskop: die Lampe wird nur langsam dunkler.
            flicker = 1.0f - 0.5f * k;
        }
        else
        {
            // Die Lampe flackert unregelmaessig und faellt zum Ende hin fast aus.
            const float blink = std::sin(time * 73.0f) * std::sin(time * 31.0f + 1.7f);
            flicker = (blink > 0.0f) ? 1.0f : 0.12f;
            flicker *= 1.0f - 0.45f * k;
        }
    }

    lighting.SetTime(time);
    lighting.SetCamera(camera.position, forward);
    lighting.SetDanger(inMenu ? 0.0f : danger);

    if (inMenu)
    {
        // Im Menue leuchtet die Lampe schwach, damit der Hintergrund sichtbar ist
        lighting.SetFlashlight(camera.position, forward, true, 0.65f);
    }
    else
    {
        const bool lampActive = player.FlashlightOn() && player.FlashlightIntensity() > 0.02f;
        lighting.SetFlashlight(player.EyePosition(), player.Forward(),
                               lampActive && flicker > 0.4f,
                               player.FlashlightIntensity() * flicker);
    }

    if (postfx.Ready()) postfx.Begin();

    BeginMode3D(camera);
    DrawWorld(camera);
    EndMode3D();

    if (postfx.Ready())
        postfx.End(time, inMenu ? 0.06f : danger, hurtFlash);

    // Fratze/Augen im Bildschirmraum: 3D-Billboards verschwinden hinter dem Kopf.
    if (state == State::Playing || state == State::Panic)
        monster.DrawFace(camera, time);

    DrawOverlay(camera);
    EndDrawing();
}

void Game::DrawHUD()
{
    HudData hud;
    hud.keycards = player.Keycards();
    hud.keysNeeded = cfg::KEYCARDS_NEEDED;
    hud.battery = player.Battery();
    hud.flashlightOn = player.FlashlightOn();
    hud.stamina = player.Stamina();
    hud.timeSeconds = runTime;
    hud.prompt = prompt.empty() ? nullptr : prompt.c_str();

    const char* hudMessage = nullptr;
    float messageAlpha = 0.0f;

    if (messageTimer > 0.0f)
    {
        hudMessage = message.c_str();
        messageAlpha = Clamp(messageTimer, 0.0f, 1.0f);
    }
    else if (introTimer < 9.0f)
    {
        hudMessage = "Finde 5 Schluesselkarten. Der Notausgang liegt im Norden.";
        messageAlpha = (introTimer < 8.0f) ? 1.0f : (9.0f - introTimer);
    }

    hud.message = hudMessage;
    hud.messageAlpha = messageAlpha;

    ui::DrawHUD(font, hud);
}

// Blutspritzer ueber den ganzen Bildschirm (Textur wird auf die Fenstergroesse
// gestreckt). amount 0..1 steuert die Deckkraft.
void Game::DrawBloodOverlay(float amount)
{
    const Texture2D blood = textures::Blood();
    if (blood.id == 0 || amount <= 0.001f) return;

    const Rectangle source = Rectangle{0.0f, 0.0f,
                                       static_cast<float>(blood.width),
                                       static_cast<float>(blood.height)};
    const Rectangle dest = Rectangle{0.0f, 0.0f,
                                     static_cast<float>(GetScreenWidth()),
                                     static_cast<float>(GetScreenHeight())};

    const float alpha = Clamp(amount, 0.0f, 1.0f);
    DrawTexturePro(blood, source, dest, Vector2{0.0f, 0.0f}, 0.0f,
                   Color{255, 235, 235, static_cast<unsigned char>(alpha * 235.0f)});
}

void Game::DrawOverlay(const Camera3D& camera)
{
    const float screenWidth = static_cast<float>(GetScreenWidth());
    const float screenHeight = static_cast<float>(GetScreenHeight());

    switch (state)
    {
        case State::Playing:
            DrawHUD();
            ui::DrawFade(fade);
            break;

        case State::Panic:
        {
            const float k = Clamp(panicTimer / kPanicDuration, 0.0f, 1.0f);

            // Aussetzer wie bei einem sterbenden Leuchtmittel: harte schwarze
            // Frames, die zum Sprung hin laenger werden. HUD bleibt aus.
            float blackout = 0.30f;
            if (!settings::Current().reduceFlashing)
            {
                const float blink = std::sin(time * 61.0f) * std::sin(time * 23.0f + 0.9f);
                blackout = (blink > 0.0f) ? 0.0f : 1.0f;
            }
            DrawRectangle(0, 0, static_cast<int>(screenWidth), static_cast<int>(screenHeight),
                          Color{0, 0, 0,
                                static_cast<unsigned char>(165.0f * blackout * (0.45f + 0.55f * k))});

            // Blut und rote Sicht ziehen sich zusammen - dezent, damit der
            // Gang hinter dem Flackern noch erkennbar bleibt.
            DrawBloodOverlay(0.03f + 0.12f * k);
            DrawRectangle(0, 0, static_cast<int>(screenWidth), static_cast<int>(screenHeight),
                          Color{70, 0, 0, static_cast<unsigned char>(26.0f * k)});
            break;
        }

        case State::Paused:
            DrawHUD();
            ui::DrawMenu(font, "PAUSE", "Das Spiel steht still", pauseMenuItems, menuIndex,
                         "W/S waehlen - ENTER bestaetigen - ESC weiter", time);
            break;

        case State::Menu:
            ui::DrawMenu(font, "STATION 7", "Nachtschicht in Fluegel B", mainMenuItems, menuIndex,
                         "W/S oder Pfeiltasten - ENTER", time);
            if (hintActive) ui::DrawWarning(font, time);
            break;

        case State::Controls:
            ui::DrawControls(font, time);
            break;

        case State::Options:
        {
            const Settings& s = settings::Current();
            const std::vector<std::string> labels = {
                "GESAMTLAUTSTAERKE", "EFFEKTE", "MAUS-EMPFINDLICHKEIT", "SICHTFELD",
                "VOLLBILD", "VSYNC", "FLACKERN REDUZIEREN",
                "KAMERA-SCHUETTELN", "FILMKORN", "ZURUECK"
            };

            char sensitivity[16] = {};
            std::snprintf(sensitivity, sizeof(sensitivity), "%.1fx", s.mouseSensitivity);

            const std::vector<std::string> values = {
                std::to_string(static_cast<int>(s.masterVolume * 100.0f)) + "%",
                std::to_string(static_cast<int>(s.sfxVolume * 100.0f)) + "%",
                sensitivity,
                std::to_string(static_cast<int>(s.fieldOfView)),
                s.fullscreen ? "AN" : "AUS",
                s.vsync ? "AN" : "AUS",
                s.reduceFlashing ? "AN" : "AUS",
                s.cameraShake ? "AN" : "AUS",
                s.filmGrain ? "AN" : "AUS",
                ""
            };

            ui::DrawOptions(font, labels, values, optionsIndex,
                            "Pfeile aendern - ENTER bestaetigt - ESC zurueck", time);
            break;
        }

        case State::Dead:
        {
            if (deathTimer < kScareDuration)
            {
                // --- Jumpscare -------------------------------------------------
                const float t = deathTimer / kScareDuration;
                const float blood = Clamp(deathTimer / 0.4f, 0.0f, 1.0f);

                DrawBloodOverlay(blood * (0.30f + 0.34f * t));

                // Roter Blitz, der langsam auslaeuft (dezent, damit die Fratze
                // sichtbar bleibt)
                const float flashScale = settings::Current().reduceFlashing ? 0.3f : 1.0f;
                DrawRectangle(0, 0, static_cast<int>(screenWidth), static_cast<int>(screenHeight),
                              Color{104, 0, 0,
                                    static_cast<unsigned char>(34.0f * (1.0f - t) * flashScale)});

                // Die Fratze liegt ueber allem und kommt der Kamera entgegen
                monster.DrawJumpscareFace(camera, t);

                // Zum Ende hin schwarz ausblenden
                if (t > 0.90f)
                {
                    const float k = (t - 0.90f) / 0.10f;
                    DrawRectangle(0, 0, static_cast<int>(screenWidth), static_cast<int>(screenHeight),
                                  Color{0, 0, 0, static_cast<unsigned char>(255.0f * k)});
                }
                break;
            }

            // --- Tod-Menue, Blut bleibt an den Raendern ------------------------
            DrawBloodOverlay(0.9f);
            DrawRectangle(0, 0, static_cast<int>(screenWidth), static_cast<int>(screenHeight),
                          Color{26, 0, 0, 78});

            const std::string subtitle = "Es hat dich gehoert. Karten: "
                + std::to_string(player.Keycards()) + "/"
                + std::to_string(cfg::KEYCARDS_NEEDED) + "   Zeit: " + FormatTime(runTime);
            ui::DrawMenu(font, "GEFUNDEN", subtitle.c_str(), endMenuItems, menuIndex,
                         "R - sofort neu starten - ESC - Hauptmenue", time);
            break;
        }

        case State::Won:
        {
            const std::string subtitle = "Du bist entkommen. Zeit: " + FormatTime(runTime);
            ui::DrawMenu(font, "ENTKOMMEN", subtitle.c_str(), endMenuItems, menuIndex,
                         "R - nochmal - ESC - Hauptmenue", time);
            break;
        }
    }

    // Sehr dezenter Rahmen unten (Videorekorder-Look)
    if (state == State::Playing)
    {
        DrawRectangle(0, static_cast<int>(screenHeight) - 2, static_cast<int>(screenWidth), 2,
                      Color{70, 78, 74, 40});
    }

    // Endlos-Dither-Look der PostFX bleibt; hier nur Version und Debugdaten.
    if (state == State::Menu || state == State::Controls || state == State::Options)
        DrawTextEx(font, "v" STATION7_VERSION, Vector2{18.0f, screenHeight - 26.0f}, 14.0f, 1.0f,
                   Color{90, 96, 92, 160});

    if (IsKeyPressed(KEY_F3)) showDebug = !showDebug;
    if (showDebug)
    {
        DrawRectangle(12, 12, 300, 110, Color{0, 0, 0, 175});
        DrawTextEx(font, TextFormat("FPS %d  BILDER %d", GetFPS(), GetFrameTime() > 0.0f
                                        ? static_cast<int>(1.0f / GetFrameTime()) : 0),
                   Vector2{22.0f, 22.0f}, 16.0f, 1.0f, Color{190, 220, 190, 230});
        DrawTextEx(font, TextFormat("MONSTER %s  %.1f m", monster.StateName(),
                                    monster.DistanceToPlayer()),
                   Vector2{22.0f, 46.0f}, 16.0f, 1.0f, Color{220, 200, 170, 230});
        DrawTextEx(font, TextFormat("SPIELER %.1f %.1f  AKT %s", player.feet.x, player.feet.z,
                                    state == State::Playing ? "ja" : "nein"),
                   Vector2{22.0f, 70.0f}, 16.0f, 1.0f, Color{190, 220, 190, 200});
        DrawTextEx(font, "F3 - ausblenden", Vector2{22.0f, 94.0f}, 14.0f, 1.0f,
                   Color{150, 160, 150, 180});
    }
}
