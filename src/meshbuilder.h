// ============================================================================
//  meshbuilder.h - sammelt Boxen/Quads zu einem einzigen Mesh
//
//  Warum? Das Level besteht aus hunderten Wandquadern. Ein einzelner Mesh
//  bedeutet einen einzigen Draw-Call pro Material statt hunderter - wichtig,
//  weil der Beleuchtungs-Shader pro Draw viele Uniforms bekommt.
// ============================================================================
#pragma once

#include <vector>

#include "raylib.h"

class MeshBuilder
{
public:
    void Clear();

    // Achsenparalleler Quader. uvScale = wie viele Meter eine Texturkachel
    // waagerecht abdeckt (kleiner = Textur wirkt groesser). uvScaleV gilt fuer
    // die Hoehe; 0 = denselben Wert wie uvScale verwenden. Wichtig fuer die
    // Wandtextur: sie hat unten ein Fliesenband, darf sich also nicht
    // vertikal wiederholen.
    void AddBox(Vector3 center, Vector3 size, float uvScale = 2.0f, float uvScaleV = 0.0f);

    // Gedrehter Quader (Euler-Winkel in Grad, um die eigene Mitte). Fuer
    // geknickte Gliedmassen, den Buckel und den schraeg gestellten Schaedel.
    void AddBoxRotated(Vector3 center, Vector3 size, Vector3 anglesDeg,
                       float uvScale = 2.0f, float uvScaleV = 0.0f);

    // Einzelne Flaeche (z.B. Boden/Decke) mit Normalen-Richtung "up".
    void AddPlane(Vector3 center, Vector2 size, float y, bool up, float uvScale = 2.0f);

    // Fertigen raylib-Mesh bauen.
    //
    // Wichtig: Die CPU-Arrays bleiben am Mesh. raylib entscheidet beim Zeichnen
    // anhand von mesh.indices, ob indexiert gezeichnet wird - fehlt der
    // Indexpuffer, zeichnet es die Vertices einfach der Reihe nach und die
    // Vierecke zerfallen in Riesendreiecke. Aufgeraeumt wird erst in
    // UnloadModel().
    Mesh Build() const;

    bool Empty() const { return vertices.empty(); }
    size_t VertexCount() const { return vertices.size() / 3; }

private:
    void AddQuad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 normal,
                 float uSize, float vSize, float uvScale, float uvScaleV);

    std::vector<float> vertices;   // xyz
    std::vector<float> normals;    // xyz
    std::vector<float> texcoords;  // uv
    std::vector<unsigned short> indices;
};
