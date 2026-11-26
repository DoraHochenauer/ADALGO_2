#include "Scene.h"

void addBox(std::vector<Triangle>& triangles, float x, float y, float z,
            float sx, float sy, float sz, Vec3 color) {
    // 1. kleinste und groesste Ecke
    const Vec3 mn = {x - sx / 2, y,      z - sz / 2};
    const Vec3 mx = {x + sx / 2, y + sy, z + sz / 2};

    // 2. die 8 Ecken: 0-3 rundherum um die Rueckseite (min z), 4-7 um die Vorderseite (max z)
    const Vec3 corner[8] = {
        {mn.x, mn.y, mn.z}, // 0
        {mx.x, mn.y, mn.z}, // 1
        {mx.x, mx.y, mn.z}, // 2
        {mn.x, mx.y, mn.z}, // 3
        {mn.x, mn.y, mx.z}, // 4
        {mx.x, mn.y, mx.z}, // 5
        {mx.x, mx.y, mx.z}, // 6
        {mn.x, mx.y, mx.z}, // 7
    };

    // 3. je Flaeche 2 Dreiecke, von aussen gesehen gegen den Uhrzeigersinn
    const int index[12][3] = {
        {4, 5, 6}, {4, 6, 7}, // vorne  (max z)
        {1, 0, 3}, {1, 3, 2}, // hinten (min z)
        {7, 6, 2}, {7, 2, 3}, // oben   (max y)
        {5, 4, 0}, {5, 0, 1}, // unten  (min y)
        {5, 1, 2}, {5, 2, 6}, // rechts (max x)
        {0, 4, 7}, {0, 7, 3}, // links  (min x)
    };

    for (const auto& t : index) {
        triangles.push_back({corner[t[0]], corner[t[1]], corner[t[2]], color});
    }
}

void addPyramid(std::vector<Triangle>& triangles, float x, float z, float halfSize, float height,
                Vec3 color) {
    // 4 Ecken der Grundflaeche (gegen den Uhrzeigersinn von oben) und die Spitze
    const Vec3 p0  = {x - halfSize, 0, z + halfSize};
    const Vec3 p1  = {x + halfSize, 0, z + halfSize};
    const Vec3 p2  = {x + halfSize, 0, z - halfSize};
    const Vec3 p3  = {x - halfSize, 0, z - halfSize};
    const Vec3 top = {x, height, z};

    triangles.push_back({p0, p1, top, color});
    triangles.push_back({p1, p2, top, color});
    triangles.push_back({p2, p3, top, color});
    triangles.push_back({p3, p0, top, color});
}

void addSphere(std::vector<Triangle>& triangles, Vec3 center, float radius, int slices, int stacks,
               Vec3 color) {
    const float PI = 3.14159265358979f;

    // Punkt auf der Kugel: i = Breitenkreis (0 = Nordpol oben, stacks = Suedpol unten),
    //                      j = Laengenkreis (0 bis slices einmal rundherum)
    auto point = [&](int i, int j) {
        const float theta = PI * i / stacks;        // Winkel von oben: 0 bis PI
        const float phi   = 2.0f * PI * j / slices; // Winkel rundherum: 0 bis 2 PI
        return Vec3{center.x + radius * std::sin(theta) * std::cos(phi),
                    center.y + radius * std::cos(theta),
                    center.z + radius * std::sin(theta) * std::sin(phi)};
    };

    // Jedes Feld zwischen zwei Breiten- und zwei Laengenkreisen = 2 Dreiecke.
    //   a = (i, j)      d = (i, j+1)       oben
    //   b = (i+1, j)    c = (i+1, j+1)     unten
    // Reihenfolge a-c-b und a-d-c: von aussen gesehen gegen den Uhrzeigersinn (GL_CULL_FACE).
    for (int i = 0; i < stacks; ++i) {
        for (int j = 0; j < slices; ++j) {
            const Vec3 a = point(i, j);
            const Vec3 b = point(i + 1, j);
            const Vec3 c = point(i + 1, j + 1);
            const Vec3 d = point(i, j + 1);

            // Am Nordpol sind a und d derselbe Punkt, am Suedpol b und c:
            // dort waere eines der beiden Dreiecke nur ein Strich -> weglassen.
            if (i != stacks - 1) triangles.push_back({a, c, b, color});
            if (i != 0)          triangles.push_back({a, d, c, color});
        }
    }
}

void addGround(std::vector<Triangle>& triangles) {
    // 60 x 60 Kacheln mit 4 Einheiten Kantenlaenge, abwechselnd zwei Gruentoene
    const int   range = 120;
    const float tile  = 4.0f;
    const Vec3  light = {0.30f, 0.55f, 0.30f};
    const Vec3  dark  = {0.25f, 0.48f, 0.26f};

    for (int i = -range / 4; i < range / 4; ++i) {
        for (int j = -range / 4; j < range / 4; ++j) {
            const Vec3  color = ((i + j) & 1) ? light : dark;
            const float x = i * tile, z = j * tile;

            // von oben gesehen gegen den Uhrzeigersinn (vorne = groesseres z)
            const Vec3 v0 = {x,        0, z + tile}; // vorne links
            const Vec3 v1 = {x + tile, 0, z + tile}; // vorne rechts
            const Vec3 v2 = {x + tile, 0, z};        // hinten rechts
            const Vec3 v3 = {x,        0, z};        // hinten links

            triangles.push_back({v0, v1, v2, color});
            triangles.push_back({v0, v2, v3, color});
        }
    }
}
