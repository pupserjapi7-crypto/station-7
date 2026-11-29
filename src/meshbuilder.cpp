#include "meshbuilder.h"

#include <cmath>
#include <cstring>

#include "raymath.h"

void MeshBuilder::Clear()
{
    vertices.clear();
    normals.clear();
    texcoords.clear();
    indices.clear();
}

// ---------------------------------------------------------------------------
//  Ein Viereck mit korrekter Windung (gegen den Uhrzeigersinn von aussen
//  gesehen), sonst wuerde raylibs Backface-Culling die Flaeche wegwerfen.
// ---------------------------------------------------------------------------
void MeshBuilder::AddQuad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 normal,
                          float uSize, float vSize, float uvScale, float uvScaleV)
{
    if (VertexCount() + 4 > 65530)
    {
        TraceLog(LOG_WARNING, "MeshBuilder: Vertexlimit erreicht, Flaeche ignoriert");
        return;
    }

    const auto base = static_cast<unsigned short>(VertexCount());
    const float u = uSize / uvScale;
    const float v = vSize / ((uvScaleV > 0.0f) ? uvScaleV : uvScale);

    const Vector3 positions[4] = {a, b, c, d};
    const Vector2 uvs[4] = {
        Vector2{0.0f, v},
        Vector2{u,    v},
        Vector2{u,    0.0f},
        Vector2{0.0f, 0.0f}
    };

    for (int i = 0; i < 4; ++i)
    {
        vertices.push_back(positions[i].x);
        vertices.push_back(positions[i].y);
        vertices.push_back(positions[i].z);
        normals.push_back(normal.x);
        normals.push_back(normal.y);
        normals.push_back(normal.z);
        texcoords.push_back(uvs[i].x);
        texcoords.push_back(uvs[i].y);
    }

    indices.push_back(base + 0);
    indices.push_back(base + 1);
    indices.push_back(base + 2);

    indices.push_back(base + 0);
    indices.push_back(base + 2);
    indices.push_back(base + 3);
}

namespace
{
// Dreht einen Vektor um die Euler-Winkel (Grad), Reihenfolge X -> Y -> Z.
Vector3 RotateEuler(Vector3 v, Vector3 anglesDeg)
{
    const float rx = anglesDeg.x * DEG2RAD;
    const float ry = anglesDeg.y * DEG2RAD;
    const float rz = anglesDeg.z * DEG2RAD;

    float y = v.y * std::cos(rx) - v.z * std::sin(rx);
    float z = v.y * std::sin(rx) + v.z * std::cos(rx);
    v.y = y;
    v.z = z;

    float x = v.x * std::cos(ry) + v.z * std::sin(ry);
    z = -v.x * std::sin(ry) + v.z * std::cos(ry);
    v.x = x;
    v.z = z;

    x = v.x * std::cos(rz) - v.y * std::sin(rz);
    y = v.x * std::sin(rz) + v.y * std::cos(rz);
    v.x = x;
    v.y = y;

    return v;
}
} // namespace

// ---------------------------------------------------------------------------
//  Quader: sechs Flaechen, jede mit passender UV-Groesse in Metern.
// ---------------------------------------------------------------------------
void MeshBuilder::AddBox(Vector3 center, Vector3 size, float uvScale, float uvScaleV)
{
    AddBoxRotated(center, size, Vector3{0.0f, 0.0f, 0.0f}, uvScale, uvScaleV);
}

void MeshBuilder::AddBoxRotated(Vector3 center, Vector3 size, Vector3 anglesDeg,
                                float uvScale, float uvScaleV)
{
    const float hx = size.x * 0.5f;
    const float hy = size.y * 0.5f;
    const float hz = size.z * 0.5f;

    const auto point = [&](float x, float y, float z)
    {
        const Vector3 p = RotateEuler(Vector3{x, y, z}, anglesDeg);
        return Vector3{center.x + p.x, center.y + p.y, center.z + p.z};
    };
    const auto normal = [&](Vector3 n) { return RotateEuler(n, anglesDeg); };

    // +X
    AddQuad(point(hx, -hy, hz), point(hx, -hy, -hz), point(hx, hy, -hz), point(hx, hy, hz),
            normal(Vector3{1, 0, 0}), size.z, size.y, uvScale, uvScaleV);

    // -X
    AddQuad(point(-hx, -hy, -hz), point(-hx, -hy, hz), point(-hx, hy, hz), point(-hx, hy, -hz),
            normal(Vector3{-1, 0, 0}), size.z, size.y, uvScale, uvScaleV);

    // +Y
    AddQuad(point(-hx, hy, hz), point(hx, hy, hz), point(hx, hy, -hz), point(-hx, hy, -hz),
            normal(Vector3{0, 1, 0}), size.x, size.z, uvScale, uvScaleV);

    // -Y
    AddQuad(point(-hx, -hy, -hz), point(hx, -hy, -hz), point(hx, -hy, hz), point(-hx, -hy, hz),
            normal(Vector3{0, -1, 0}), size.x, size.z, uvScale, uvScaleV);

    // +Z
    AddQuad(point(-hx, -hy, hz), point(hx, -hy, hz), point(hx, hy, hz), point(-hx, hy, hz),
            normal(Vector3{0, 0, 1}), size.x, size.y, uvScale, uvScaleV);

    // -Z
    AddQuad(point(hx, -hy, -hz), point(-hx, -hy, -hz), point(-hx, hy, -hz), point(hx, hy, -hz),
            normal(Vector3{0, 0, -1}), size.x, size.y, uvScale, uvScaleV);
}

void MeshBuilder::AddPlane(Vector3 center, Vector2 size, float y, bool up, float uvScale)
{
    const float hx = size.x * 0.5f;
    const float hz = size.y * 0.5f;
    const float cx = center.x;
    const float cz = center.z;

    if (up)
    {
        AddQuad(Vector3{cx - hx, y, cz - hz},
                Vector3{cx - hx, y, cz + hz},
                Vector3{cx + hx, y, cz + hz},
                Vector3{cx + hx, y, cz - hz},
                Vector3{0, 1, 0}, size.x, size.y, uvScale, 0.0f);
    }
    else
    {
        AddQuad(Vector3{cx - hx, y, cz + hz},
                Vector3{cx - hx, y, cz - hz},
                Vector3{cx + hx, y, cz - hz},
                Vector3{cx + hx, y, cz + hz},
                Vector3{0, -1, 0}, size.x, size.y, uvScale, 0.0f);
    }
}

// ---------------------------------------------------------------------------
//  Mesh erzeugen (raylib-kompatibel, Speicher via MemAlloc -> MemFree)
// ---------------------------------------------------------------------------
Mesh MeshBuilder::Build() const
{
    Mesh mesh = {0};
    mesh.vertexCount = static_cast<int>(VertexCount());
    mesh.triangleCount = static_cast<int>(indices.size() / 3);

    mesh.vertices = static_cast<float*>(MemAlloc(sizeof(float) * vertices.size()));
    mesh.normals = static_cast<float*>(MemAlloc(sizeof(float) * normals.size()));
    mesh.texcoords = static_cast<float*>(MemAlloc(sizeof(float) * texcoords.size()));
    mesh.indices = static_cast<unsigned short*>(MemAlloc(sizeof(unsigned short) * indices.size()));

    std::memcpy(mesh.vertices, vertices.data(), sizeof(float) * vertices.size());
    std::memcpy(mesh.normals, normals.data(), sizeof(float) * normals.size());
    std::memcpy(mesh.texcoords, texcoords.data(), sizeof(float) * texcoords.size());
    std::memcpy(mesh.indices, indices.data(), sizeof(unsigned short) * indices.size());

    return mesh;
}
