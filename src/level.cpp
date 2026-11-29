#include "level.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>

#include "config.h"
#include "levelmap.h"
#include "lighting.h"
#include "meshbuilder.h"
#include "textures.h"
#include "utils.h"

namespace
{
// Zellkoordinaten der Monster-Patrouille. Das Monster laeuft die Punkte der
// Reihe nach ab und nutzt fuer die Strecke zwischen ihnen A*.
const Vector2 kPatrolCells[] = {
    {15,  4}, {15, 20}, { 4, 11}, {30, 11}, { 3,  5}, {29,  7},
    {10, 19}, {22, 20}, {24,  3}, { 8, 11}, {22, 11}, {12, 12}
};

constexpr int kPatrolCount = static_cast<int>(sizeof(kPatrolCells) / sizeof(kPatrolCells[0]));
} // namespace

// ---------------------------------------------------------------------------
//  Laden: Karte parsen, Modelle bauen
// ---------------------------------------------------------------------------
bool Level::Load(const Shader& worldShader)
{
    if (loaded) Unload();

    width = LEVEL_MAP_WIDTH;
    height = LEVEL_MAP_HEIGHT;
    grid.clear();
    pickups.clear();
    lockers.clear();
    bedPositions.clear();
    patrolWaypoints.clear();

    int keycardIndex = 0;
    int batteryIndex = 0;

    for (int y = 0; y < height; ++y)
    {
        const std::string row = LEVEL_MAP[y];
        if (static_cast<int>(row.size()) != width)
        {
            TraceLog(LOG_ERROR, "Level: Zeile %d hat %d statt %d Zeichen", y,
                     static_cast<int>(row.size()), width);
            return false;
        }
        grid.push_back(row);
    }

    // Marker auswerten. Die Zellen bleiben begehbar; nur 'L' und 'b' blockieren.
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            const char c = grid[y][x];
            const Vector3 center = CellCenter(x, y);

            switch (c)
            {
                case 'P': playerStart = center; break;
                case 'M': monsterStart = center; break;
                case 'X': exitPosition = center; break;
                case 'K':
                {
                    Pickup pickup;
                    pickup.position = center;
                    pickup.type = PickupType::Keycard;
                    pickup.index = keycardIndex++;
                    pickups.push_back(pickup);
                    break;
                }
                case 'B':
                {
                    Pickup pickup;
                    pickup.position = center;
                    pickup.type = PickupType::Battery;
                    pickup.index = batteryIndex++;
                    pickups.push_back(pickup);
                    break;
                }
                case 'L':
                {
                    // Spind steht an der Wand: Richtung des Nachbarn suchen,
                    // der eine Wand ist, und dorthin ausrichten.
                    int wallX = 0;
                    int wallY = 0;
                    if (IsBlocked(x - 1, y)) { wallX = -1; }
                    else if (IsBlocked(x + 1, y)) { wallX = 1; }
                    else if (IsBlocked(x, y - 1)) { wallY = -1; }
                    else if (IsBlocked(x, y + 1)) { wallY = 1; }

                    LockerSpot locker;
                    // Der Koerper rueckt in Richtung Wand, die Tuer zeigt weg davon.
                    locker.position = Vector3{
                        center.x + wallX * (cfg::CELL_SIZE * 0.5f - 0.3f),
                        0.0f,
                        center.z + wallY * (cfg::CELL_SIZE * 0.5f - 0.3f)
                    };
                    locker.eyePosition = Vector3{
                        center.x - wallX * 0.12f,
                        1.45f,
                        center.z - wallY * 0.12f
                    };
                    // yaw: 0 = Blick nach -Z. Wand im Norden -> Blick nach Sueden (+Z).
                    if (wallY < 0)      locker.yaw = PI;
                    else if (wallY > 0) locker.yaw = 0.0f;
                    else if (wallX < 0) locker.yaw = -PI * 0.5f;  // Blick nach +X
                    else if (wallX > 0) locker.yaw = PI * 0.5f;   // Blick nach -X
                    locker.cellX = x;
                    locker.cellY = y;
                    lockers.push_back(locker);
                    break;
                }
                case 'b':
                    bedPositions.push_back(center);
                    break;
                default:
                    break;
            }
        }
    }

    // Falls die Karte fehlerhaft ist: sichere Startpunkte setzen.
    if (playerStart.x == 0.0f && playerStart.z == 0.0f) playerStart = CellCenter(15, 20);
    if (monsterStart.x == 0.0f && monsterStart.z == 0.0f) monsterStart = CellCenter(15, 3);

    for (int i = 0; i < kPatrolCount; ++i)
        patrolWaypoints.push_back(CellCenter(static_cast<int>(kPatrolCells[i].x),
                                             static_cast<int>(kPatrolCells[i].y)));

    BuildGeometry(worldShader);
    loaded = true;

    TraceLog(LOG_INFO, "Level geladen: %dx%d Zellen, %d Karten, %d Batterien, %d Spinde",
             width, height, keycardIndex, batteryIndex, static_cast<int>(lockers.size()));
    return true;
}

// ---------------------------------------------------------------------------
//  Modell aus MeshBuilder + Material
// ---------------------------------------------------------------------------
Model Level::BuildModel(MeshBuilder& builder, Texture2D texture, const Shader& shader) const
{
    Mesh mesh = builder.Build();
    UploadMesh(&mesh, false);

    // Die CPU-Arrays bleiben am Mesh (siehe meshbuilder.h): ohne mesh.indices
    // zeichnet raylib unindexiert und die Quads zerfallen.
    Model model = LoadModelFromMesh(mesh);
    Lighting::ApplyMaterial(model, shader, texture);
    return model;
}

// ---------------------------------------------------------------------------
//  Geometrie: ein zusammengefasster Mesh pro Material
// ---------------------------------------------------------------------------
void Level::BuildGeometry(const Shader& worldShader)
{
    const float cell = cfg::CELL_SIZE;
    const float wallHeight = cfg::WALL_HEIGHT;

    MeshBuilder walls;
    MeshBuilder floors;
    MeshBuilder ceilings;
    MeshBuilder frames;

    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            const char c = grid[y][x];
            const float centerX = (x + 0.5f) * cell;
            const float centerZ = (y + 0.5f) * cell;

            if (c == '#')
            {
                // Nur Waende zeichnen, die an einen Raum grenzen - spart Dreiecke.
                const bool visible = !IsBlocked(x - 1, y) || !IsBlocked(x + 1, y) ||
                                     !IsBlocked(x, y - 1) || !IsBlocked(x, y + 1);
                if (!visible) continue;

                // Aussenwaende der Karte bleiben geschlossen, Innenwaende
                // werden als Quader gezeichnet.
                // Waagerecht alle 1,3 m eine Texturkachel (= zwei pro Zelle),
                // senkrecht genau eine ueber die ganze Wandhoehe. Sonst
                // wiederholt sich das Fliesenband der Textur nach oben.
                walls.AddBox(Vector3{centerX, wallHeight * 0.5f, centerZ},
                             Vector3{cell, wallHeight, cell}, 1.3f, wallHeight);
                continue;
            }

            // Boden + Decke fuer jede begehbare Zelle
            // Boden und Decke genau eine Zelle pro Texturwiederholung: dann
            // treffen die Fugen der Kacheln an den Zellgrenzen aufeinander.
            floors.AddPlane(Vector3{centerX, 0.0f, centerZ}, Vector2{cell, cell}, 0.0f, true, cell);
            ceilings.AddPlane(Vector3{centerX, wallHeight, centerZ}, Vector2{cell, cell},
                              wallHeight, false, cell);

            if (c == 'D')
            {
                // Vier Pfosten an den Zellecken = Tuerrahmen
                const float inset = cell * 0.5f - 0.15f;
                for (int sx = -1; sx <= 1; sx += 2)
                {
                    for (int sz = -1; sz <= 1; sz += 2)
                    {
                        frames.AddBox(Vector3{centerX + sx * inset, wallHeight * 0.5f,
                                              centerZ + sz * inset},
                                      Vector3{0.3f, wallHeight, 0.3f}, 1.2f);
                    }
                }
                // Sturz ueber dem Durchgang
                frames.AddBox(Vector3{centerX, wallHeight - 0.18f, centerZ},
                              Vector3{cell, 0.36f, 0.3f}, 1.2f);
            }
        }
    }

    wallModel = BuildModel(walls, textures::Wall(), worldShader);
    floorModel = BuildModel(floors, textures::Floor(), worldShader);
    ceilingModel = BuildModel(ceilings, textures::Ceiling(), worldShader);
    doorFrameModel = BuildModel(frames, textures::Metal(), worldShader);

    // --- Bett (Metallrahmen + Matratze) ------------------------------------
    {
        MeshBuilder frame;
        frame.AddBox(Vector3{0.0f, 0.42f, 0.0f}, Vector3{1.0f, 0.10f, 2.05f}, 1.0f);
        frame.AddBox(Vector3{0.0f, 0.20f, -0.95f}, Vector3{0.9f, 0.40f, 0.08f}, 1.0f);
        frame.AddBox(Vector3{0.0f, 0.20f, 0.95f}, Vector3{0.9f, 0.40f, 0.08f}, 1.0f);
        frame.AddBox(Vector3{0.0f, 0.70f, -1.02f}, Vector3{0.95f, 0.5f, 0.06f}, 1.0f);
        bedFrameModel = BuildModel(frame, textures::Metal(), worldShader);

        MeshBuilder mattress;
        mattress.AddBox(Vector3{0.0f, 0.53f, 0.0f}, Vector3{0.92f, 0.16f, 1.9f}, 1.4f);
        bedMattressModel = BuildModel(mattress, textures::Ceiling(), worldShader);
    }

    // --- Spind -------------------------------------------------------------
    {
        MeshBuilder builder;
        builder.AddBox(Vector3{0.0f, 1.02f, 0.0f}, Vector3{0.95f, 2.04f, 0.55f}, 1.0f);
        // Tueransatz als duenne Kante
        builder.AddBox(Vector3{0.0f, 1.02f, 0.29f}, Vector3{0.86f, 1.94f, 0.03f}, 1.0f);
        builder.AddBox(Vector3{0.28f, 1.02f, 0.33f}, Vector3{0.05f, 0.16f, 0.04f}, 1.0f);
        lockerModel = BuildModel(builder, textures::Metal(), worldShader);
    }

    // --- Schluesselkarte ---------------------------------------------------
    {
        MeshBuilder builder;
        builder.AddBox(Vector3{0.0f, 0.0f, 0.0f}, Vector3{0.30f, 0.02f, 0.45f}, 0.5f);
        keycardModel = BuildModel(builder, textures::Card(), worldShader);
    }

    // --- Batterie ----------------------------------------------------------
    {
        MeshBuilder builder;
        builder.AddBox(Vector3{0.0f, 0.0f, 0.0f}, Vector3{0.13f, 0.30f, 0.13f}, 0.4f);
        batteryModel = BuildModel(builder, textures::Metal(), worldShader);
    }

    // --- Notausgang --------------------------------------------------------
    {
        MeshBuilder builder;
        builder.AddBox(Vector3{0.0f, 1.18f, 0.0f}, Vector3{1.9f, 2.36f, 0.14f}, 1.9f);
        exitDoorModel = BuildModel(builder, textures::Door(), worldShader);
    }
}

void Level::Unload()
{
    if (!loaded) return;

    UnloadModel(wallModel);
    UnloadModel(floorModel);
    UnloadModel(ceilingModel);
    UnloadModel(doorFrameModel);
    UnloadModel(bedFrameModel);
    UnloadModel(bedMattressModel);
    UnloadModel(lockerModel);
    UnloadModel(keycardModel);
    UnloadModel(batteryModel);
    UnloadModel(exitDoorModel);

    loaded = false;
}

// ---------------------------------------------------------------------------
//  Raster-Helfer
// ---------------------------------------------------------------------------
bool Level::IsBlocked(int cellX, int cellY) const
{
    if (cellX < 0 || cellY < 0 || cellX >= width || cellY >= height) return true;
    const char c = grid[cellY][cellX];
    return (c == '#' || c == 'L' || c == 'b');
}

Vector3 Level::CellCenter(int cellX, int cellY) const
{
    return Vector3{
        (cellX + 0.5f) * cfg::CELL_SIZE,
        0.0f,
        (cellY + 0.5f) * cfg::CELL_SIZE
    };
}

Vector2 Level::WorldToCell(Vector3 position) const
{
    return Vector2{
        std::floor(position.x / cfg::CELL_SIZE),
        std::floor(position.z / cfg::CELL_SIZE)
    };
}

// ---------------------------------------------------------------------------
//  Kreis gegen Wandzellen schieben (zwei Durchlaeufe fuer stabile Ecken)
// ---------------------------------------------------------------------------
void Level::ResolveCircle(Vector3& position, float radius) const
{
    for (int pass = 0; pass < 2; ++pass)
    {
        const int minX = static_cast<int>(std::floor((position.x - radius) / cfg::CELL_SIZE));
        const int maxX = static_cast<int>(std::floor((position.x + radius) / cfg::CELL_SIZE));
        const int minZ = static_cast<int>(std::floor((position.z - radius) / cfg::CELL_SIZE));
        const int maxZ = static_cast<int>(std::floor((position.z + radius) / cfg::CELL_SIZE));

        bool corrected = false;

        for (int cy = minZ; cy <= maxZ; ++cy)
        {
            for (int cx = minX; cx <= maxX; ++cx)
            {
                if (!IsBlocked(cx, cy)) continue;

                const float minCellX = cx * cfg::CELL_SIZE;
                const float minCellZ = cy * cfg::CELL_SIZE;
                const float maxCellX = minCellX + cfg::CELL_SIZE;
                const float maxCellZ = minCellZ + cfg::CELL_SIZE;

                const float closestX = Clamp(position.x, minCellX, maxCellX);
                const float closestZ = Clamp(position.z, minCellZ, maxCellZ);

                float dx = position.x - closestX;
                float dz = position.z - closestZ;
                const float distSq = dx * dx + dz * dz;

                if (distSq >= radius * radius) continue;

                if (distSq > 0.000001f)
                {
                    const float dist = std::sqrt(distSq);
                    const float push = radius - dist;
                    position.x += (dx / dist) * push;
                    position.z += (dz / dist) * push;
                }
                else
                {
                    // Mittelpunkt liegt in der Zelle: entlang der flacheren
                    // Achse herausdruecken.
                    const float toLeft = position.x - minCellX;
                    const float toRight = maxCellX - position.x;
                    const float toTop = position.z - minCellZ;
                    const float toBottom = maxCellZ - position.z;
                    const float smallest = std::min(std::min(toLeft, toRight),
                                                    std::min(toTop, toBottom));
                    if (smallest == toLeft)        position.x = minCellX - radius;
                    else if (smallest == toRight)  position.x = maxCellX + radius;
                    else if (smallest == toTop)    position.z = minCellZ - radius;
                    else                           position.z = maxCellZ + radius;
                }
                corrected = true;
            }
        }

        if (!corrected) break;
    }
}

// ---------------------------------------------------------------------------
//  Sichtlinie: Abtastung entlang der Strecke (Waende sind ganze Zellen)
// ---------------------------------------------------------------------------
bool Level::HasLineOfSight(Vector3 from, Vector3 to) const
{
    const float dx = to.x - from.x;
    const float dz = to.z - from.z;
    const float distance = std::sqrt(dx * dx + dz * dz);

    if (distance < 0.0001f) return true;

    const int steps = static_cast<int>(distance / 0.12f) + 1;
    for (int i = 1; i < steps; ++i)
    {
        const float t = static_cast<float>(i) / steps;
        const int cx = static_cast<int>(std::floor((from.x + dx * t) / cfg::CELL_SIZE));
        const int cy = static_cast<int>(std::floor((from.z + dz * t) / cfg::CELL_SIZE));
        if (IsBlocked(cx, cy)) return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
//  A* auf dem Raster (8 Nachbarn, keine Ecken abschneiden), danach
//  Sichtlinien-Glaettung, damit die Bewegung nicht im Zickzack laeuft.
// ---------------------------------------------------------------------------
bool Level::FindPath(Vector3 start, Vector3 goal, std::vector<Vector3>& outPath) const
{
    outPath.clear();

    auto clampCell = [this](int v, int maxV) { return std::max(0, std::min(v, maxV - 1)); };

    int sx = clampCell(static_cast<int>(std::floor(start.x / cfg::CELL_SIZE)), width);
    int sy = clampCell(static_cast<int>(std::floor(start.z / cfg::CELL_SIZE)), height);
    int gx = clampCell(static_cast<int>(std::floor(goal.x / cfg::CELL_SIZE)), width);
    int gy = clampCell(static_cast<int>(std::floor(goal.z / cfg::CELL_SIZE)), height);

    // Start/Ziel in blockierten Zellen auf die naechste freie Zelle schieben.
    auto nearestFree = [this](int& cellX, int& cellY) {
        if (!IsBlocked(cellX, cellY)) return;
        for (int radius = 1; radius <= 3; ++radius)
        {
            for (int dy = -radius; dy <= radius; ++dy)
            {
                for (int dx = -radius; dx <= radius; ++dx)
                {
                    if (!IsBlocked(cellX + dx, cellY + dy))
                    {
                        cellX += dx;
                        cellY += dy;
                        return;
                    }
                }
            }
        }
    };
    nearestFree(sx, sy);
    nearestFree(gx, gy);

    const int total = width * height;
    const int startIndex = sy * width + sx;
    const int goalIndex = gy * width + gx;

    if (startIndex == goalIndex)
    {
        outPath.push_back(CellCenter(sx, sy));
        return true;
    }

    std::vector<float> gScore(total, std::numeric_limits<float>::infinity());
    std::vector<int> cameFrom(total, -1);
    std::vector<bool> closed(total, false);

    auto heuristic = [&](int index) {
        const int x = index % width;
        const int y = index / width;
        const float dx = std::abs(x - gx);
        const float dy = std::abs(y - gy);
        // Oktil-Distanz
        return (dx + dy) + (1.41421356f - 2.0f) * std::min(dx, dy);
    };

    using QueueEntry = std::pair<float, int>;
    std::priority_queue<QueueEntry, std::vector<QueueEntry>, std::greater<QueueEntry>> open;

    gScore[startIndex] = 0.0f;
    open.push({heuristic(startIndex), startIndex});

    const int offsets[8][2] = {{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
    bool found = false;

    while (!open.empty())
    {
        const int current = open.top().second;
        open.pop();

        if (closed[current]) continue;
        closed[current] = true;

        if (current == goalIndex)
        {
            found = true;
            break;
        }

        const int cx = current % width;
        const int cy = current / width;

        for (const auto& offset : offsets)
        {
            const int nx = cx + offset[0];
            const int ny = cy + offset[1];
            if (IsBlocked(nx, ny)) continue;

            const bool diagonal = (offset[0] != 0 && offset[1] != 0);
            // Ecken nicht anschneiden: beide Nachbarzellen muessen frei sein
            if (diagonal && (IsBlocked(cx + offset[0], cy) || IsBlocked(cx, cy + offset[1])))
                continue;

            const int neighbor = ny * width + nx;
            const float step = diagonal ? 1.41421356f : 1.0f;
            const float tentative = gScore[current] + step;

            if (tentative < gScore[neighbor])
            {
                gScore[neighbor] = tentative;
                cameFrom[neighbor] = current;
                open.push({tentative + heuristic(neighbor), neighbor});
            }
        }
    }

    if (!found) return false;

    // Zellenkette rueckwaerts einsammeln
    std::vector<Vector3> raw;
    int node = goalIndex;
    while (node != -1)
    {
        raw.push_back(CellCenter(node % width, node / width));
        if (node == startIndex) break;
        node = cameFrom[node];
    }
    std::reverse(raw.begin(), raw.end());

    // Glaetten: so weit springen, wie freie Sicht besteht.
    outPath.push_back(raw.front());
    size_t i = 0;
    while (i + 1 < raw.size())
    {
        size_t j = raw.size() - 1;
        while (j > i + 1 && !HasLineOfSight(raw[i], raw[j])) --j;
        outPath.push_back(raw[j]);
        i = j;
    }
    return true;
}

Vector3 Level::RandomWalkableNear(Vector3 center, float radius) const
{
    const Vector2 cell = WorldToCell(center);
    const int range = std::max(1, static_cast<int>(radius / cfg::CELL_SIZE));

    for (int attempt = 0; attempt < 60; ++attempt)
    {
        const int cx = static_cast<int>(cell.x) + RandomInt(-range, range);
        const int cy = static_cast<int>(cell.y) + RandomInt(-range, range);
        if (!IsBlocked(cx, cy)) return CellCenter(cx, cy);
    }
    return center;
}

// ---------------------------------------------------------------------------
//  Zeichnen
// ---------------------------------------------------------------------------
void Level::DrawStatic() const
{
    DrawModel(wallModel, Vector3{0, 0, 0}, 1.0f, WHITE);
    DrawModel(floorModel, Vector3{0, 0, 0}, 1.0f, WHITE);
    DrawModel(ceilingModel, Vector3{0, 0, 0}, 1.0f, WHITE);
    DrawModel(doorFrameModel, Vector3{0, 0, 0}, 1.0f, WHITE);
}

void Level::DrawProps(const Camera3D& camera, float time) const
{
    // --- Betten -----------------------------------------------------------
    for (const Vector3& bed : bedPositions)
    {
        DrawModel(bedFrameModel, bed, 1.0f, WHITE);
        DrawModel(bedMattressModel, bed, 1.0f, WHITE);
    }

    // --- Spinde -----------------------------------------------------------
    for (const LockerSpot& locker : lockers)
    {
        // yaw 0 = Tuer nach -Z, wir drehen den Spind entsprechend.
        const float angle = (locker.yaw + PI) * RAD2DEG;
        DrawModelEx(lockerModel, locker.position, Vector3{0, 1, 0}, angle,
                    Vector3{1, 1, 1}, WHITE);
    }

    // --- Notausgang -------------------------------------------------------
    {
        const Vector3 doorPos = Vector3{exitPosition.x, 0.0f, exitPosition.z - cfg::CELL_SIZE * 0.5f + 0.1f};
        DrawModel(exitDoorModel, doorPos, 1.0f, WHITE);

        const float pulse = 0.55f + 0.45f * std::sin(time * 2.6f);
        BeginBlendMode(BLEND_ADDITIVE);
        DrawBillboardRec(camera, textures::Glow(),
                         Rectangle{0.0f, 0.0f, static_cast<float>(textures::Glow().width),
                                   static_cast<float>(textures::Glow().height)},
                         Vector3{doorPos.x, 2.55f, doorPos.z + 0.12f},
                         Vector2{1.5f, 0.55f}, Color{90, 20, 18, static_cast<unsigned char>(180 * pulse)});
        EndBlendMode();
    }

    // --- Schluesselkarten + Batterien -------------------------------------
    for (const Pickup& pickup : pickups)
    {
        if (pickup.taken) continue;

        const float bob = std::sin(time * 1.9f + pickup.index * 1.3f);
        if (pickup.type == PickupType::Keycard)
        {
            const Vector3 pos = Vector3{pickup.position.x, 1.0f + bob * 0.05f, pickup.position.z};
            const float spin = time * 40.0f + pickup.index * 55.0f;
            DrawModelEx(keycardModel, pos, Vector3{0, 1, 0}, spin, Vector3{1, 1, 1}, WHITE);

            BeginBlendMode(BLEND_ADDITIVE);
            DrawBillboardRec(camera, textures::Glow(),
                             Rectangle{0.0f, 0.0f, static_cast<float>(textures::Glow().width),
                                       static_cast<float>(textures::Glow().height)},
                             pos, Vector2{1.3f, 1.3f},
                             Color{30, 90, 110, static_cast<unsigned char>(140 + 60 * bob)});
            EndBlendMode();
        }
        else
        {
            const Vector3 pos = Vector3{pickup.position.x, 0.36f + bob * 0.02f, pickup.position.z};
            DrawModelEx(batteryModel, pos, Vector3{0, 1, 0}, 0.0f + pickup.index * 30.0f,
                        Vector3{1, 1, 1}, Color{210, 220, 160, 255});

            BeginBlendMode(BLEND_ADDITIVE);
            DrawBillboardRec(camera, textures::Glow(),
                             Rectangle{0.0f, 0.0f, static_cast<float>(textures::Glow().width),
                                       static_cast<float>(textures::Glow().height)},
                             pos, Vector2{0.7f, 0.7f},
                             Color{20, 60, 20, static_cast<unsigned char>(120 + 40 * bob)});
            EndBlendMode();
        }
    }
}
