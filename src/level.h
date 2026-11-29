// ============================================================================
//  level.h - Krankenhaus-Level: Raster, Kollision, Wegfindung, Geometrie
// ============================================================================
#pragma once

#include <string>
#include <vector>

#include "raylib.h"

enum class PickupType { Keycard, Battery };

struct Pickup
{
    Vector3 position{};
    PickupType type = PickupType::Keycard;
    bool taken = false;
    int index = 0;          // fuer Glow-Animation
};

struct LockerSpot
{
    Vector3 position{};     // Weltposition des Spindkoerpers
    Vector3 eyePosition{};  // Kameraposition im Inneren
    float yaw = 0.0f;       // Blickrichtung nach aussen
    int cellX = 0;
    int cellY = 0;
};

class Level
{
public:
    bool Load(const Shader& worldShader);
    void Unload();

    // Statische Geometrie (Waende, Boden, Decke, Tuerrahmen)
    void DrawStatic() const;
    // Objekte mit Animation/Glow (Spinde, Betten, Karten, Ausgang)
    void DrawProps(const Camera3D& camera, float time) const;

    // --- Raster -----------------------------------------------------------
    int WidthCells() const { return width; }
    int HeightCells() const { return height; }
    bool IsBlocked(int cellX, int cellY) const;
    Vector3 CellCenter(int cellX, int cellY) const;
    Vector2 WorldToCell(Vector3 position) const;

    // --- Kollision / Sicht ------------------------------------------------
    void ResolveCircle(Vector3& position, float radius) const;
    bool HasLineOfSight(Vector3 from, Vector3 to) const;

    // --- Wegfindung (A* auf dem Raster, danach geglaettet) ----------------
    bool FindPath(Vector3 start, Vector3 goal, std::vector<Vector3>& outPath) const;
    Vector3 RandomWalkableNear(Vector3 center, float radius) const;

    // --- Daten ------------------------------------------------------------
    std::vector<Pickup> pickups;
    std::vector<LockerSpot> lockers;
    std::vector<Vector3> patrolWaypoints;
    std::vector<Vector3> bedPositions;
    Vector3 exitPosition{};
    Vector3 playerStart{};
    Vector3 monsterStart{};

private:
    Model BuildModel(class MeshBuilder& builder, Texture2D texture, const Shader& shader) const;
    void BuildGeometry(const Shader& worldShader);

    int width = 0;
    int height = 0;
    std::vector<std::string> grid;

    Model wallModel{};
    Model floorModel{};
    Model ceilingModel{};
    Model doorFrameModel{};
    Model bedFrameModel{};
    Model bedMattressModel{};
    Model lockerModel{};
    Model keycardModel{};
    Model batteryModel{};
    Model exitDoorModel{};

    bool loaded = false;
};
