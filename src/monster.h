// ============================================================================
//  monster.h - Patrouille, Hoeren, Sichtkegel, Verfolgung, Suche
// ============================================================================
#pragma once

#include <vector>

#include "raylib.h"

class Level;
class Player;

enum class MonsterState
{
    Patrol,      // laeuft die Wegpunkte ab
    Investigate, // untersucht ein Geraeusch
    Chase,       // hat den Spieler gesehen
    Search       // sucht die letzte bekannte Position ab
};

class Monster
{
public:
    bool Load(const Shader& worldShader);
    void Unload();

    void Reset(Vector3 spawn, const Level& level);
    void Update(float dt, const Level& level, const Player& player, float noiseRadius);

    // billboardGlow: Augen werden mit dem Standard-Shader gezeichnet (unbeleuchtet)
    void Draw(const Camera3D& camera, float time) const;

    // Fratze/Augen der normalen Szene im Bildschirmraum; nach EndMode3D aufrufen.
    void DrawFace(const Camera3D& camera, float time) const;

    // Jumpscare: springt direkt vor die Kamera (progress 0..1).
    void DrawJumpscare(const Camera3D& camera, float progress) const;

    // Fratze als Bildschirmraum-Zeichnung; nach EndMode3D aufrufen.
    void DrawJumpscareFace(const Camera3D& camera, float progress) const;

    MonsterState State() const { return state; }
    const char* StateName() const;
    Vector3 Position() const { return position; }
    float DistanceToPlayer() const { return distanceToPlayer; }
    bool Chasing() const { return state == MonsterState::Chase; }
    bool SpottedThisFrame() const { return spottedThisFrame; }
    bool FoundPlayer() const { return foundPlayer; }
    float CurrentSpeed() const { return currentSpeed; }

private:
    bool CanSeePlayer(const Level& level, const Player& player) const;
    void SetDestination(const Level& level, Vector3 target);
    void MoveAlongPath(float dt, const Level& level);
    void UpdateYaw(float dt, Vector3 direction);
    void EnterChase(const Player& player);
    void EnterInvestigate(Vector3 target);
    void EnterSearch(const Level& level);

    MonsterState state = MonsterState::Patrol;
    Vector3 position{};
    Vector3 lastSeen{};
    float yaw = 0.0f;
    float distanceToPlayer = 0.0f;
    float currentSpeed = 0.0f;
    float stepPhase = 0.0f;

    std::vector<Vector3> path;
    size_t pathIndex = 0;
    int patrolIndex = 0;

    float repathTimer = 0.0f;
    float lostTimer = 0.0f;
    float searchTimer = 0.0f;
    float visibleTimer = 0.0f;
    float investigateTimer = 0.0f;
    float stuckTimer = 0.0f;
    float arrivedTimer = 0.0f;
    Vector3 lastHitPosition{};
    bool reachedDestination = true;

    bool spottedThisFrame = false;
    bool foundPlayer = false;

    // 0..1: blendet die 2D-Fratze ein, solange Sichtlinie zum Spieler besteht.
    float faceFade = 0.0f;

    Model bodyModel{};
    bool loaded = false;
};
