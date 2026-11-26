#pragma once

#include <vector>

#include "Geometry.h"

// Haengt einen Quader als 12 Dreiecke an die Liste an.
// x, z = Mitte, y = Unterseite, sx, sy, sz = volle Kantenlaengen.
void addBox(std::vector<Triangle>& triangles, float x, float y, float z,
            float sx, float sy, float sz, Vec3 color);

// Haengt eine Pyramide als 4 Dreiecke (nur die Seiten) an die Liste an.
// Steht auf dem Boden (y = 0); x, z = Mitte, halfSize = halbe Kantenlaenge der Grundflaeche.
// Die Grundflaeche fehlt absichtlich: sie liegt auf dem Boden und kann nie getroffen werden.
void addPyramid(std::vector<Triangle>& triangles, float x, float z, float halfSize, float height,
                Vec3 color);

// Haengt eine Kugel aus vielen kleinen Dreiecken an die Liste an (UV-Kugel wie ein Globus:
// Breitenkreise = stacks, Laengenkreise = slices). center = Mittelpunkt.
// Anzahl Dreiecke = slices * (2 * stacks - 2), an den Polen je nur 1 Dreieck pro Feld.
void addSphere(std::vector<Triangle>& triangles, Vec3 center, float radius, int slices, int stacks,
               Vec3 color);

// Haengt den Boden (Schachbrett aus Kacheln, je 2 Dreiecke) an die Liste an.
void addGround(std::vector<Triangle>& triangles);
