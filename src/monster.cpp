#include "monster.h"

#include <algorithm>
#include <cmath>

#include "config.h"
#include "level.h"
#include "lighting.h"
#include "meshbuilder.h"
#include "player.h"
#include "textures.h"
#include "utils.h"

// Kopfmitte im Modell: der Schaedel sitzt mit dem Buckel auf 2,14 m und
// 0,27 m vor der Achse. Jumpscare und 2D-Fratze muessen dieselben Werte nutzen.
constexpr float kHeadHeight = 2.02f;
constexpr float kHeadForward = 0.36f;

// ---------------------------------------------------------------------------
//  Modell: hochgewachsene, ausgemergelte Gestalt mit Buckel, langen Armen,
//  geknickten Beinen und Schaedel mit Fratze. Das Modell schaut nach -Z.
// ---------------------------------------------------------------------------
bool Monster::Load(const Shader& worldShader)
{
    MeshBuilder builder;

    // --- Beine: duenn, in den Knien nach vorn geknickt --------------------
    for (int side = -1; side <= 1; side += 2)
    {
        const float x = 0.17f * static_cast<float>(side);
        builder.AddBoxRotated(Vector3{x, 0.86f, 0.01f}, Vector3{0.17f, 0.54f, 0.19f},
                              Vector3{13.0f, 0.0f, 0.0f});
        builder.AddBox(Vector3{x, 0.58f, -0.05f}, Vector3{0.17f, 0.15f, 0.19f});
        builder.AddBoxRotated(Vector3{x, 0.30f, 0.02f}, Vector3{0.13f, 0.50f, 0.15f},
                              Vector3{-9.0f, 0.0f, 0.0f});
        builder.AddBox(Vector3{x, 0.06f, -0.10f}, Vector3{0.15f, 0.10f, 0.30f});
    }

    // --- Becken ----------------------------------------------------------
    builder.AddBox(Vector3{0.0f, 1.14f, 0.02f}, Vector3{0.36f, 0.20f, 0.24f});

    // --- Buckliger Ruecken: Wirbel nach vorn gestaffelt -------------------
    builder.AddBoxRotated(Vector3{0.0f, 1.36f, 0.00f}, Vector3{0.36f, 0.34f, 0.26f},
                          Vector3{-10.0f, 0.0f, 0.0f});
    builder.AddBoxRotated(Vector3{0.0f, 1.62f, -0.13f}, Vector3{0.44f, 0.36f, 0.28f},
                          Vector3{-24.0f, 0.0f, 0.0f});
    // Rippen zeichnen sich unter der Haut ab
    for (int i = 0; i < 3; ++i)
    {
        const float y = 1.46f + 0.12f * static_cast<float>(i);
        builder.AddBoxRotated(Vector3{0.0f, y, -0.20f}, Vector3{0.34f, 0.05f, 0.06f},
                              Vector3{-20.0f, 0.0f, 0.0f});
    }
    // eingefallener Bauch
    builder.AddBox(Vector3{0.0f, 1.31f, -0.11f}, Vector3{0.26f, 0.26f, 0.10f});
    // Wirbelknoepfe laengs der Wirbelsaeule
    for (int i = 0; i < 4; ++i)
    {
        const float y = 1.42f + 0.13f * static_cast<float>(i);
        builder.AddBoxRotated(Vector3{0.0f, y, 0.12f + 0.02f * static_cast<float>(i)},
                              Vector3{0.09f, 0.07f, 0.08f}, Vector3{-16.0f, 0.0f, 0.0f});
    }
    // --- Buckel: Schultern hochgezogen, der Kopf sitzt dazwischen ---------
    builder.AddBoxRotated(Vector3{0.0f, 1.94f, 0.06f}, Vector3{0.44f, 0.30f, 0.40f},
                          Vector3{-4.0f, 0.0f, 0.0f});
    builder.AddBox(Vector3{-0.32f, 1.86f, -0.06f}, Vector3{0.22f, 0.22f, 0.26f});
    builder.AddBox(Vector3{ 0.32f, 1.90f, -0.06f}, Vector3{0.22f, 0.22f, 0.26f});

    // --- Hals und Schaedel, tief zwischen den Schultern ------------------
    builder.AddBoxRotated(Vector3{0.0f, kHeadHeight - 0.18f, -0.24f},
                          Vector3{0.14f, 0.20f, 0.14f}, Vector3{-34.0f, 0.0f, 0.0f});
    builder.AddBoxRotated(Vector3{0.0f, kHeadHeight, -0.36f}, Vector3{0.30f, 0.26f, 0.28f},
                          Vector3{-10.0f, 0.0f, 6.0f});
    // Brauenwulst
    builder.AddBox(Vector3{0.0f, kHeadHeight - 0.02f, -0.50f}, Vector3{0.30f, 0.07f, 0.07f});
    // eingefallene Wangen
    builder.AddBox(Vector3{-0.095f, kHeadHeight - 0.09f, -0.47f}, Vector3{0.09f, 0.07f, 0.09f});
    builder.AddBox(Vector3{ 0.095f, kHeadHeight - 0.09f, -0.47f}, Vector3{0.09f, 0.07f, 0.09f});
    // Kiefer
    builder.AddBoxRotated(Vector3{0.0f, kHeadHeight - 0.17f, -0.39f},
                          Vector3{0.22f, 0.11f, 0.24f}, Vector3{-8.0f, 0.0f, 4.0f});
    // aufgerissener Mund (dunkler Schlund, Zaehne darin)
    builder.AddBox(Vector3{0.0f, kHeadHeight - 0.11f, -0.523f}, Vector3{0.17f, 0.10f, 0.03f});
    // Augenhoehlen - die gluehenden Augen legt DrawFace hinein
    builder.AddBox(Vector3{-0.080f, kHeadHeight - 0.015f, -0.500f},
                   Vector3{0.09f, 0.07f, 0.03f});
    builder.AddBox(Vector3{ 0.080f, kHeadHeight - 0.015f, -0.500f},
                   Vector3{0.09f, 0.07f, 0.03f});
    for (int i = 0; i < 4; ++i)
    {
        const float x = -0.0525f + 0.035f * static_cast<float>(i);
        builder.AddBox(Vector3{x, kHeadHeight - 0.075f, -0.527f}, Vector3{0.022f, 0.030f, 0.02f});
        builder.AddBox(Vector3{x, kHeadHeight - 0.155f, -0.527f}, Vector3{0.022f, 0.026f, 0.02f});
    }

    // --- Arme: unnatuerlich lang, Knoechel unterhalb der Knie -------------
    for (int side = -1; side <= 1; side += 2)
    {
        const float s = static_cast<float>(side);
        builder.AddBoxRotated(Vector3{0.35f * s, 1.56f, -0.02f}, Vector3{0.12f, 0.58f, 0.13f},
                              Vector3{-6.0f, 0.0f, 5.0f * s});
        builder.AddBox(Vector3{0.40f * s, 1.27f, -0.05f}, Vector3{0.14f, 0.15f, 0.15f});
        builder.AddBoxRotated(Vector3{0.43f * s, 1.00f, -0.11f}, Vector3{0.10f, 0.56f, 0.11f},
                              Vector3{-5.0f, 0.0f, 3.0f * s});
        // Hand + drei lange Finger, die bis unters Knie reichen
        builder.AddBox(Vector3{0.45f * s, 0.70f, -0.15f}, Vector3{0.11f, 0.12f, 0.07f});
        for (int f = -1; f <= 1; ++f)
        {
            const float fx = 0.45f * s + 0.028f * static_cast<float>(f);
            builder.AddBoxRotated(Vector3{fx, 0.52f, -0.15f}, Vector3{0.020f, 0.26f, 0.020f},
                                  Vector3{-4.0f, 0.0f, 4.0f * static_cast<float>(f)});
        }
    }

    Mesh mesh = builder.Build();
    UploadMesh(&mesh, false);

    bodyModel = LoadModelFromMesh(mesh);
    Lighting::ApplyMaterial(bodyModel, worldShader, textures::Ceiling());

    loaded = true;
    return true;
}

void Monster::Unload()
{
    if (!loaded) return;
    UnloadModel(bodyModel);
    loaded = false;
}

const char* Monster::StateName() const
{
    switch (state)
    {
        case MonsterState::Patrol: return "Patrouille";
        case MonsterState::Investigate: return "Untersucht";
        case MonsterState::Chase: return "Jagd";
        case MonsterState::Search: return "Suche";
    }
    return "?";
}

// ---------------------------------------------------------------------------
//  Zuruecksetzen (Neustart)
// ---------------------------------------------------------------------------
void Monster::Reset(Vector3 spawn, const Level& level)
{
    position = spawn;
    yaw = PI;                 // Blick nach Sueden (Richtung Spielerstart)
    state = MonsterState::Patrol;
    patrolIndex = 0;
    path.clear();
    pathIndex = 0;
    reachedDestination = true;

    repathTimer = 0.0f;
    lostTimer = 0.0f;
    searchTimer = 0.0f;
    visibleTimer = 0.0f;
    investigateTimer = 0.0f;
    stuckTimer = 0.0f;
    arrivedTimer = 0.0f;

    spottedThisFrame = false;
    foundPlayer = false;
    faceFade = 0.0f;
    distanceToPlayer = 999.0f;
    currentSpeed = 0.0f;
    stepPhase = 0.0f;

    // Erster Wegpunkt wird direkt angesteuert
    if (!level.patrolWaypoints.empty())
        SetDestination(level, level.patrolWaypoints[0]);
}

// ---------------------------------------------------------------------------
//  Sichtkegel + Sichtlinie
// ---------------------------------------------------------------------------
bool Monster::CanSeePlayer(const Level& level, const Player& player) const
{
    if (player.Hidden()) return false;

    // Ist die Taschenlampe an, ist der Spieler viel leichter zu entdecken.
    const float effectiveRange = player.FlashlightOn()
        ? cfg::MONSTER_SIGHT_RANGE
        : cfg::MONSTER_SIGHT_RANGE * 0.45f;

    if (distanceToPlayer > effectiveRange) return false;

    Vector3 toPlayer = Vector3{player.feet.x - position.x, 0.0f, player.feet.z - position.z};
    const float length = std::sqrt(toPlayer.x * toPlayer.x + toPlayer.z * toPlayer.z);
    if (length < 0.0001f) return true;
    toPlayer.x /= length;
    toPlayer.z /= length;

    const Vector3 forward = Vector3{-std::sin(yaw), 0.0f, -std::cos(yaw)};
    const float dot = forward.x * toPlayer.x + forward.z * toPlayer.z;
    const float cosHalfAngle = std::cos(Deg2Rad(cfg::MONSTER_SIGHT_HALF_ANGLE));
    if (dot < cosHalfAngle) return false;

    return level.HasLineOfSight(Vector3{position.x, 1.6f, position.z},
                                Vector3{player.feet.x, 1.6f, player.feet.z});
}

// ---------------------------------------------------------------------------
//  Zustandswechsel
// ---------------------------------------------------------------------------
void Monster::EnterChase(const Player& player)
{
    if (state != MonsterState::Chase) spottedThisFrame = true;
    state = MonsterState::Chase;
    lastSeen = player.feet;
    lostTimer = 0.0f;
    repathTimer = 0.0f;
    searchTimer = 0.0f;
}

void Monster::EnterInvestigate(Vector3 target)
{
    state = MonsterState::Investigate;
    lastSeen = target;
    investigateTimer = 0.0f;
    repathTimer = 0.0f;
    arrivedTimer = 0.0f;
    path.clear();
    reachedDestination = false;
}

void Monster::EnterSearch(const Level& level)
{
    state = MonsterState::Search;
    searchTimer = 0.0f;
    repathTimer = 0.0f;
    SetDestination(level, level.RandomWalkableNear(lastSeen, 6.0f));
}

void Monster::SetDestination(const Level& level, Vector3 target)
{
    path.clear();
    pathIndex = 0;
    reachedDestination = false;
    arrivedTimer = 0.0f;

    if (level.FindPath(position, target, path) && !path.empty())
    {
        // path[0] ist die eigene Zelle
        pathIndex = (path.size() > 1) ? 1 : 0;
        if (path.size() <= 1) reachedDestination = true;
    }
    else
    {
        reachedDestination = true;
    }
}

// ---------------------------------------------------------------------------
//  Bewegung entlang des A*-Pfades
// ---------------------------------------------------------------------------
void Monster::MoveAlongPath(float dt, const Level& level)
{
    if (path.empty() || pathIndex >= path.size())
    {
        reachedDestination = true;
        arrivedTimer += dt;
        return;
    }

    Vector3 target = path[pathIndex];
    Vector3 delta = Vector3{target.x - position.x, 0.0f, target.z - position.z};
    const float distance = std::sqrt(delta.x * delta.x + delta.z * delta.z);

    if (distance < 0.38f)
    {
        ++pathIndex;
        return;
    }

    const Vector3 direction = Vector3{delta.x / distance, 0.0f, delta.z / distance};

    position.x += direction.x * currentSpeed * dt;
    position.z += direction.z * currentSpeed * dt;
    level.ResolveCircle(position, 0.42f);

    UpdateYaw(dt, direction);
    stepPhase += dt * currentSpeed * 1.9f;

    // Feststecken erkennen: kaum Bewegung trotz Pfad -> neuen Pfad anfordern
    stuckTimer += dt;
    if (stuckTimer > 0.9f)
    {
        if (HorizontalDistance(position, lastHitPosition) < 0.18f)
        {
            path.clear();
            reachedDestination = true;
        }
        lastHitPosition = position;
        stuckTimer = 0.0f;
    }
}

void Monster::UpdateYaw(float dt, Vector3 direction)
{
    const float desired = std::atan2(-direction.x, -direction.z);
    float difference = std::remainder(desired - yaw, 2.0f * PI);
    yaw += difference * Clamp(dt * 7.0f, 0.0f, 1.0f);
}

// ---------------------------------------------------------------------------
//  Haupt-Update
// ---------------------------------------------------------------------------
void Monster::Update(float dt, const Level& level, const Player& player, float noiseRadius)
{
    dt = Clamp(dt, 0.0f, 0.05f);
    spottedThisFrame = false;
    foundPlayer = false;

    distanceToPlayer = HorizontalDistance(position, player.feet);
    const bool visible = CanSeePlayer(level, player);

    // Die Fratze ist ein Bildschirmraum-Overlay ohne Tiefentest. Ohne Sichtlinie
    // wuerden die Augen also durch Waende leuchten.
    const bool faceOk = distanceToPlayer < 26.0f &&
        level.HasLineOfSight(Vector3{position.x, kHeadHeight, position.z},
                             Vector3{player.feet.x, player.feet.y + 1.6f, player.feet.z});
    faceFade += ((faceOk ? 1.0f : 0.0f) - faceFade) * Clamp(dt * 5.0f, 0.0f, 1.0f);

    if (visible) visibleTimer += dt;
    else visibleTimer = std::max(0.0f, visibleTimer - dt * 2.0f);

    // --- Hoeren -----------------------------------------------------------
    // Der Spieler erzeugt nur beim Auftreten Laerm (Rennen ist viel lauter).
    if (noiseRadius > 0.1f && distanceToPlayer < noiseRadius &&
        state != MonsterState::Chase)
    {
        if (state == MonsterState::Patrol || state == MonsterState::Search)
            EnterInvestigate(player.feet);
    }

    // --- Sehen ------------------------------------------------------------
    if (visible && visibleTimer > 0.20f && state != MonsterState::Chase)
        EnterChase(player);

    // --- Zustandslogik ----------------------------------------------------
    switch (state)
    {
        case MonsterState::Patrol:
        {
            currentSpeed = cfg::MONSTER_PATROL_SPEED;

            if (reachedDestination && arrivedTimer > 0.4f)
            {
                patrolIndex = (patrolIndex + 1) % static_cast<int>(level.patrolWaypoints.size());
                SetDestination(level, level.patrolWaypoints[patrolIndex]);
            }
            break;
        }

        case MonsterState::Investigate:
        {
            currentSpeed = cfg::MONSTER_PATROL_SPEED * 1.3f;
            investigateTimer += dt;

            if (reachedDestination)
            {
                // Am Geraeusch angekommen: umsehen
                yaw += dt * 0.85f;
                arrivedTimer += dt;
                if (arrivedTimer > 3.2f)
                {
                    state = MonsterState::Patrol;
                    path.clear();
                    reachedDestination = true;
                }
            }

            if (investigateTimer > 13.0f)
            {
                state = MonsterState::Patrol;
                path.clear();
                reachedDestination = true;
            }
            break;
        }

        case MonsterState::Chase:
        {
            currentSpeed = cfg::MONSTER_HUNT_SPEED;

            if (visible)
            {
                lastSeen = player.feet;
                lostTimer = 0.0f;
            }
            else
            {
                lostTimer += dt;
            }

            repathTimer -= dt;
            if (repathTimer <= 0.0f)
            {
                repathTimer = 0.30f;
                SetDestination(level, visible ? player.feet : lastSeen);
            }

            if (!visible && lostTimer > cfg::MONSTER_LOSE_SIGHT_TIME)
                EnterSearch(level);

            // Wer sich direkt vor dem Monster versteckt, wird gefunden.
            if (player.Hidden() && distanceToPlayer < 1.7f) foundPlayer = true;
            break;
        }

        case MonsterState::Search:
        {
            currentSpeed = cfg::MONSTER_PATROL_SPEED * 1.4f;
            searchTimer += dt;
            repathTimer -= dt;

            if (reachedDestination || repathTimer <= 0.0f)
            {
                repathTimer = 1.3f;
                SetDestination(level, level.RandomWalkableNear(lastSeen, 7.0f));
            }

            if (player.Hidden() && distanceToPlayer < 1.6f) foundPlayer = true;
            if (visible) EnterChase(player);

            if (searchTimer > cfg::MONSTER_SEARCH_TIME)
            {
                state = MonsterState::Patrol;
                path.clear();
                reachedDestination = true;
            }
            break;
        }
    }

    MoveAlongPath(dt, level);
}

// ---------------------------------------------------------------------------
//  Zeichnen: Koerper beleuchtet, Augen als additive Billboards
// ---------------------------------------------------------------------------
void Monster::Draw(const Camera3D& camera, float time) const
{
    if (!loaded) return;

    const float sway = std::sin(stepPhase) * 2.2f;
    const float bob = std::fabs(std::sin(stepPhase)) * 0.035f;
    const Vector3 drawPos = Vector3{position.x, bob, position.z};

    // Sehr dunkle Haut, im Scheinwerferkegel sichtbar
    const Color tint = Color{72, 68, 62, 255};
    DrawModelEx(bodyModel, drawPos, Vector3{0, 1, 0}, yaw * RAD2DEG, Vector3{1, 1, 1}, tint);

    // Die Augen liegen nicht in der 3D-Szene: Billboards verschwinden in dieser
    // Renderkette hinter dem Kopfquader. Game::Draw ruft dafuer DrawFace auf.
    (void)camera;
    (void)time;
    (void)sway;
}

// ---------------------------------------------------------------------------
//  Jumpscare: das Monster springt auf die Kamera zu, Augen und Mund gluehen.
// ---------------------------------------------------------------------------
void Monster::DrawJumpscare(const Camera3D& camera, float progress) const
{
    if (!loaded) return;

    const float p = Clamp(progress, 0.0f, 1.0f);

    // Blickrichtung der Kamera (nur waagerecht, das Monster steht auf dem Boden)
    float fx = camera.target.x - camera.position.x;
    float fz = camera.target.z - camera.position.z;
    const float len = std::sqrt(fx * fx + fz * fz);
    if (len < 0.0001f) { fx = 0.0f; fz = -1.0f; }
    else { fx /= len; fz /= len; }

    const float scale = 0.90f + 1.30f * p;         // wird immer groesser

    // Abstand der Gesichtsflaeche zur Kamera; daraus folgt die Fussstellung,
    // damit die Kamera nie in den Kopf eintaucht.
    const float faceDist = 1.25f - 0.60f * p;
    const float dist = faceDist + 0.23f * scale;

    // Der Kopf (Modellhoehe 2,02 m) liegt genau auf Augenhoehe der Kamera,
    // damit die Fratze das Bild fuellt statt oben herauszuragen.
    const float faceHeight = kHeadHeight * scale;
    const Vector3 pos = Vector3{camera.position.x + fx * dist,
                                camera.position.y - faceHeight,
                                camera.position.z + fz * dist};
    // Modell schaut nach -Z; es soll der Kamera ins Gesicht sehen, also
    // entgegen der Kamera-Blickrichtung.
    const float yaw = std::atan2(fx, fz);

    // Haut wird zum Ende hin fahl und blutig
    const unsigned char skin = static_cast<unsigned char>(74.0f + 46.0f * p);
    DrawModelEx(bodyModel, pos, Vector3{0, 1, 0}, yaw * RAD2DEG,
                Vector3{scale, scale, scale}, Color{skin, 26, 24, 255});

}

// ---------------------------------------------------------------------------
//  Fratze im Bildschirmraum. 3D-Billboards verschwinden in dieser Renderkette
//  hinter dem Kopfquader, deshalb wird die Kopfmitte projiziert und die Fratze
//  nach dem 3D-Pass direkt gezeichnet.
// ---------------------------------------------------------------------------
void Monster::DrawJumpscareFace(const Camera3D& camera, float progress) const
{
    const float p = Clamp(progress, 0.0f, 1.0f);

    float fx = camera.target.x - camera.position.x;
    float fz = camera.target.z - camera.position.z;
    const float len = std::sqrt(fx * fx + fz * fz);
    if (len < 0.0001f) { fx = 0.0f; fz = -1.0f; }
    else { fx /= len; fz /= len; }

    const float scale = 0.90f + 1.30f * p;
    const float faceDist = 1.25f - 0.60f * p;

    // Kopfmitte: Modellkopf sitzt 0,06 m ueber der 2,02-m-Marke
    const Vector3 head = Vector3{camera.position.x + fx * faceDist,
                                 camera.position.y + 0.06f * scale,
                                 camera.position.z + fz * faceDist};
    const Vector2 center = GetWorldToScreen(head, camera);

    const float screenH = static_cast<float>(GetScreenHeight());
    const float tanHalf = std::tan(camera.fovy * 0.5f * DEG2RAD);
    if (tanHalf < 0.0001f) return;

    const float pxPerMeter = screenH / (2.0f * faceDist * tanHalf);
    const float faceW = 0.30f * scale * pxPerMeter;   // Kopfbreite in Pixeln
    const float faceH = 0.36f * scale * pxPerMeter;
    if (faceW < 4.0f) return;

    const Texture2D glow = textures::Glow();
    if (glow.id == 0) return;
    const Rectangle src = Rectangle{0.0f, 0.0f, static_cast<float>(glow.width),
                                    static_cast<float>(glow.height)};

    const float eyeSpread = faceW * 0.20f;
    const float eyeCenterY = center.y - faceH * 0.11f;
    const float eyeW = faceW * 0.26f;          // schmal und breit statt Kulleraugen
    const float eyeH = eyeW * 0.40f;
    const float haloW = faceW * 0.80f;
    const float haloH = haloW * 0.48f;

    // --- Augen: gluehender Schlitz im roten Hof --------------------------
    BeginBlendMode(BLEND_ADDITIVE);
    for (int side = -1; side <= 1; side += 2)
    {
        const float ex = center.x + eyeSpread * static_cast<float>(side);
        DrawTexturePro(glow, src,
                       Rectangle{ex - haloW * 0.5f, eyeCenterY - haloH * 0.5f,
                                 haloW, haloH},
                       Vector2{0.0f, 0.0f}, 0.0f, Color{205, 20, 8, 130});
        DrawTexturePro(glow, src,
                       Rectangle{ex - eyeW * 0.5f, eyeCenterY - eyeH * 0.5f,
                                 eyeW, eyeH},
                       Vector2{0.0f, 0.0f}, 0.0f, Color{255, 246, 226, 255});
    }
    EndBlendMode();

    // Senkrechte Pupille - laesst das Auge tierisch statt niedlich wirken
    for (int side = -1; side <= 1; side += 2)
    {
        const float ex = center.x + eyeSpread * static_cast<float>(side);
        DrawRectangle(static_cast<int>(ex - eyeH * 0.10f),
                      static_cast<int>(eyeCenterY - eyeH * 0.46f),
                      static_cast<int>(std::max(1.5f, eyeH * 0.20f)),
                      static_cast<int>(eyeH * 0.92f), Color{8, 0, 0, 240});
    }

    // --- Mund: dunkler Schlund mit Zaehnen -------------------------------
    const float mouthW = faceW * 0.40f;
    const float mouthH = faceH * 0.56f;
    const float mouthY = center.y + faceH * 0.24f;

    // Deckender Schlund statt weichem Fleck
    DrawEllipse(static_cast<int>(center.x), static_cast<int>(mouthY),
                mouthW * 0.5f, mouthH * 0.5f, Color{5, 0, 0, 248});

    const Color tooth = Color{146, 136, 120, 228};
    const int teethCount = 6;
    const float toothW = mouthW / static_cast<float>(teethCount);
    for (int i = 0; i < teethCount; ++i)
    {
        const float x0 = center.x - mouthW * 0.5f + toothW * static_cast<float>(i) + toothW * 0.18f;
        const float x1 = x0 + toothW * 0.64f;
        const float topY = mouthY - mouthH * 0.44f;
        const float bottomY = mouthY + mouthH * 0.44f;
        const float lenTop = mouthH * (0.22f + 0.14f * static_cast<float>(i % 3));
        const float lenBottom = mouthH * (0.14f + 0.10f * static_cast<float>((i + 1) % 3));
        DrawTriangle(Vector2{x0, topY}, Vector2{x1, topY},
                     Vector2{(x0 + x1) * 0.5f, topY + lenTop}, tooth);
        DrawTriangle(Vector2{x0, bottomY}, Vector2{x1, bottomY},
                     Vector2{(x0 + x1) * 0.5f, bottomY - lenBottom}, tooth);
    }

    // --- Blut, das aus dem Mund laeuft -----------------------------------
    const Color bloodColor = Color{122, 5, 7, 240};
    for (int i = -2; i <= 2; ++i)
    {
        const float x = center.x + static_cast<float>(i) * mouthW * 0.24f;
        const float top = mouthY + mouthH * 0.30f;
        const float w = std::max(2.0f, faceW * (i == 0 ? 0.055f : 0.032f));
        const float dripLen = faceH * (0.34f + 0.18f * static_cast<float>((i * i) % 3));
        DrawRectangle(static_cast<int>(x), static_cast<int>(top),
                      static_cast<int>(w), static_cast<int>(dripLen), bloodColor);
    }

    // Blut, das ueber die Stirn und das Gesicht laeuft
    for (int i = 0; i < 4; ++i)
    {
        const float x = center.x + faceW * (0.10f * static_cast<float>(i) - 0.15f);
        const float top = center.y - faceH * 0.48f;
        const float w = std::max(1.5f, faceW * 0.020f);
        const float length = faceH * (0.50f + 0.12f * static_cast<float>(i));
        DrawRectangle(static_cast<int>(x), static_cast<int>(top),
                      static_cast<int>(w), static_cast<int>(length), Color{96, 4, 6, 150});
    }
}

// ---------------------------------------------------------------------------
//  Fratze der normalen Szene: Augen und Mund im Bildschirmraum ueber den
//  projizierten Schaedel. Nur bei Sichtlinie (faceFade), damit nichts durch
//  Waende leuchtet.
// ---------------------------------------------------------------------------
void Monster::DrawFace(const Camera3D& camera, float time) const
{
    if (!loaded || faceFade < 0.02f) return;

    const Vector3 forward = Vector3{-std::sin(yaw), 0.0f, -std::cos(yaw)};
    const Vector3 head = Vector3{position.x + forward.x * kHeadForward,
                                 kHeadHeight,
                                 position.z + forward.z * kHeadForward};

    const float dx = head.x - camera.position.x;
    const float dy = head.y - camera.position.y;
    const float dz = head.z - camera.position.z;
    const float vx = camera.target.x - camera.position.x;
    const float vy = camera.target.y - camera.position.y;
    const float vz = camera.target.z - camera.position.z;
    const float viewLen = std::sqrt(vx * vx + vy * vy + vz * vz);
    if (viewLen < 0.0001f) return;

    // Kopf hinter der Kamera oder am Bildrand vorbei -> nicht zeichnen.
    const float facing = (dx * vx + dy * vy + dz * vz) / viewLen;
    if (facing < 0.40f) return;

    const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (dist < 0.4f) return;

    const float screenH = static_cast<float>(GetScreenHeight());
    const float tanHalf = std::tan(camera.fovy * 0.5f * DEG2RAD);
    if (tanHalf < 0.0001f) return;

    const float pxPerMeter = screenH / (2.0f * dist * tanHalf);
    const float faceW = 0.30f * pxPerMeter;
    const float faceH = 0.26f * pxPerMeter;
    if (faceW < 3.0f) return;

    const Vector2 center = GetWorldToScreen(head, camera);
    const float screenW = static_cast<float>(GetScreenWidth());
    if (center.x < -faceW || center.x > screenW + faceW ||
        center.y < -faceH || center.y > screenH + faceH)
        return;

    const Texture2D glow = textures::Glow();
    if (glow.id == 0) return;
    const Rectangle src = Rectangle{0.0f, 0.0f, static_cast<float>(glow.width),
                                    static_cast<float>(glow.height)};

    // Bei der Jagd gluehen die Augen staerker, dazu ein ruhiger Puls.
    const float chase = (state == MonsterState::Chase) ? 1.0f : 0.75f;
    const float pulse = 0.62f + 0.38f * std::sin(time * 3.2f);
    const float intensity = faceFade * chase * pulse;

    const float eyeSpread = faceW * 0.205f;
    const float eyeCenterY = center.y - faceH * 0.10f;
    const float eyeW = faceW * 0.28f;
    const float eyeH = eyeW * 0.34f;
    const float haloW = faceW * 0.95f;
    const float haloH = haloW * 0.52f;

    // Roter Hof, additiv - liegt unter dem Auge und blutet ins Gesicht
    BeginBlendMode(BLEND_ADDITIVE);
    for (int side = -1; side <= 1; side += 2)
    {
        const float ex = center.x + eyeSpread * static_cast<float>(side);
        DrawTexturePro(glow, src,
                       Rectangle{ex - haloW * 0.5f, eyeCenterY - haloH * 0.5f, haloW, haloH},
                       Vector2{0.0f, 0.0f}, 0.0f,
                       Color{190, 18, 6, static_cast<unsigned char>(170.0f * intensity)});
    }
    EndBlendMode();

    // Augen: dunkle Hoehle, gluehender Schlitz, senkrechte Pupille. Bewusst mit
    // normalem Alpha-Blend, damit sie auch auf hell angestrahltem Gesicht
    // sicher sichtbar bleiben.
    for (int side = -1; side <= 1; side += 2)
    {
        const float ex = center.x + eyeSpread * static_cast<float>(side);
        DrawEllipse(static_cast<int>(ex), static_cast<int>(eyeCenterY),
                    eyeW * 0.80f, eyeH * 1.70f,
                    Color{9, 1, 1, static_cast<unsigned char>(238.0f * faceFade)});
        DrawRectangle(static_cast<int>(ex - eyeW * 0.5f),
                      static_cast<int>(eyeCenterY - eyeH * 0.5f),
                      static_cast<int>(std::max(2.0f, eyeW)),
                      static_cast<int>(std::max(2.0f, eyeH)),
                      Color{255, 238, 214, static_cast<unsigned char>(250.0f * faceFade)});
        DrawRectangle(static_cast<int>(ex - std::max(1.5f, eyeW * 0.09f)),
                      static_cast<int>(eyeCenterY - eyeH * 0.30f),
                      static_cast<int>(std::max(2.0f, eyeW * 0.18f)),
                      static_cast<int>(std::max(2.0f, eyeH * 0.80f)),
                      Color{10, 0, 0, static_cast<unsigned char>(245.0f * faceFade)});
    }

    // Mund: breiter Schlund mit Zahnreihen
    const float mouthW = faceW * 0.66f;
    const float mouthH = faceH * 0.30f;
    const float mouthY = center.y + faceH * 0.27f;
    DrawEllipse(static_cast<int>(center.x), static_cast<int>(mouthY),
                mouthW * 0.5f, mouthH * 0.5f,
                Color{4, 0, 0, static_cast<unsigned char>(245.0f * faceFade)});

    // Aus der Ferne nur die gluehenden Augen - Zaehne und Schlund erst, wenn
    // die Fratze wirklich gross im Bild steht (sonst wirkt sie comicartig).
    if (faceW > 34.0f)
    {
        const Color tooth = Color{152, 142, 126,
                                  static_cast<unsigned char>(225.0f * faceFade)};
        const int teethCount = 6;
        const float toothW = mouthW / static_cast<float>(teethCount);
        for (int i = 0; i < teethCount; ++i)
        {
            const float x0 = center.x - mouthW * 0.5f + toothW * static_cast<float>(i) +
                             toothW * 0.16f;
            const float x1 = x0 + toothW * 0.68f;
            const float topY = mouthY - mouthH * 0.40f;
            const float bottomY = mouthY + mouthH * 0.36f;
            const float lenTop = mouthH * (0.34f + 0.12f * static_cast<float>(i % 3));
            const float lenBottom = mouthH * (0.22f + 0.10f * static_cast<float>((i + 1) % 3));
            DrawTriangle(Vector2{x0, topY}, Vector2{x1, topY},
                         Vector2{(x0 + x1) * 0.5f, topY + lenTop}, tooth);
            DrawTriangle(Vector2{x0, bottomY}, Vector2{x1, bottomY},
                         Vector2{(x0 + x1) * 0.5f, bottomY - lenBottom}, tooth);
        }
    }

    // Blut, das aus dem Mund ueber das Kinn laeuft
    if (faceW > 60.0f)
    {
        const Color blood = Color{104, 4, 6, static_cast<unsigned char>(210.0f * faceFade)};
        for (int i = -1; i <= 1; ++i)
        {
            const float x = center.x + static_cast<float>(i) * mouthW * 0.26f;
            const float top = mouthY + mouthH * 0.34f;
            DrawRectangle(static_cast<int>(x), static_cast<int>(top),
                          static_cast<int>(std::max(2.0f, faceW * 0.035f)),
                          static_cast<int>(faceH * (0.20f + 0.10f * static_cast<float>(i * i))),
                          blood);
        }
    }
}
