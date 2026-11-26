#pragma once

#include <memory>
#include <vector>

#include "Geometry.h"

// Ein Knoten des k-d Trees.
//
// innerer Knoten: wurde an einer Ebene geteilt und hat genau zwei Kinder.
// Blatt:          wird nicht mehr geteilt, hat keine Kinder und speichert seine Dreiecke.
struct KdNode {
    AABB box; // Kasten dieses Knotens (fuer Drahtgitter und Strahl)

    // nur bei inneren Knoten
    int   axis  = 0;    // Teilungsachse: 0 = x, 1 = y, 2 = z
    float split = 0.0f; // Teilungswert auf dieser Achse (Median der Schwerpunkte)
    std::unique_ptr<KdNode> left;  // Kind auf der Seite mit kleineren Werten
    std::unique_ptr<KdNode> right; // Kind auf der Seite mit groesseren Werten

    // nur bei Blaettern: Nummern der Dreiecke in der Dreiecksliste (nicht die Dreiecke selbst,
    // damit ein Dreieck, das in mehreren Blaettern liegt, nicht mehrfach gespeichert wird)
    std::vector<int> triangles;

    // Ein Blatt hat keine Kinder (ein Blatt kann auch leer sein, daher nicht an den Dreiecken erkennen).
    bool isLeaf() const { return left == nullptr; }
};

// Kleinster Kasten, in den alle angegebenen Dreiecke passen.
// indices = Nummern der Dreiecke in der Dreiecksliste triangles.
AABB computeBox(const std::vector<Triangle>& triangles, const std::vector<int>& indices);

// Abbruchkriterien fuer den Aufbau. Die Werte hier sind nur die Startwerte;
// im Programm lassen sie sich ueber die Buttons in der Leiste oben aendern.
struct KdParams {
    int minTriangles = 5;  // weniger Dreiecke -> Blatt
    int maxDepth     = 20; // Sicherheitsgrenze fuer die Tiefe
};

// Baut den k-d Tree fuer alle Dreiecke der Liste und gibt die Wurzel zurueck.
std::unique_ptr<KdNode> buildKdTree(const std::vector<Triangle>& triangles, const KdParams& params);

// Kennzahlen des fertigen Baums (fuer Konsole und Report).
struct KdStats {
    int nodes        = 0; // alle Knoten
    int leaves       = 0; // davon Blaetter
    int emptyLeaves  = 0; // Blaetter ohne Dreiecke
    int maxDepth     = 0; // tiefstes Blatt (Wurzel = 0)
    int triangleRefs = 0; // Summe der Dreiecke in allen Blaettern (mit Mehrfachzaehlung)
    int maxInLeaf    = 0; // meiste Dreiecke in einem Blatt
};
KdStats computeStats(const KdNode& root);
