//
// Created by dorish25 on 28.11.2026.
//

#include "Ray.h"
#include <algorithm>
#include <cmath>
#include <limits>

static constexpr float INF = std::numeric_limits<float>::infinity();

bool Ray::intersectTriangle(const Triangle& tri, float& t) {
    // liefert t und ob Strahl Dreick trifft
    // t = Abstand zum triangle in Richtung dir = Ergebnis


    //MÖLLER - TRUMBORE
    // Jedes Dreieck spannt eigene Koordinatensystem auf,
    // jeder Punkt kann beschrieben werden durch
    //
    // P = Startpunkt(Ecke von Dreieck) + u · kante1 + v · kante2
    // Punkt is im im Dreieck, wenn u ≥ 0, v ≥ 0 und u + v ≤ 1

    // Dieser Punkt kann auch beschrieben werden als
    // P = origin(Position von Kamera) + t(Abstand zum triangle in Richtung ) · dir(Richtung in die die Kamera schaut)



    const Vec3  kante1  = tri.b - tri.a;            // zwei Kanten des Dreiecks
    const Vec3  kante2  = tri.c - tri.a;

    // Prüfung ob Strahl und Dreieck paralell liegt
    const Vec3  p = cross(_dir, kante2);
    // det = Volumen des schiefen Kastens aus dir (Blick von Kamere), kante2 und kante1 = wenn 0 dann paralell
    const float det = dot(kante1, p);
    // det == 0 ist zu ungenau deswegen < 0,00000001
    if (std::fabs(det) < 1e-8f) return false; //  = Strahl parallel zur Dreiecksebene
    // wenn det zu na bei 0 gleich abbrechen weil  durch det dividiert wird

    // u berechnen
    const float inv = 1.0f / det;
    const Vec3 s = _origin - tri.a;
    const float u = dot(s, p) * inv;
    // u muss ≥ 0 und ≤ 1 sein um im Dreieck zu liegen
    if (u < 0.0f || u > 1.0f) return false;

    // v berechnen
    const Vec3 q = cross(s, kante1);
    const float v = dot(_dir, q) * inv;
    // v muss ≥ 0 und ≤ 1 sein um im Dreieck zu liegen
    if (v < 0.0f || u + v > 1.0f) return false;

    t = dot(kante2, q) * inv;
    return t > 1e-6f; // wenn t positiv dann auch vor der Kamera
}


bool Ray::intersectBox(const AABB &box, float &t_enter, float &t_exit) {
    //  liefert true wenn der Strahl den Kasten trifft

    t_enter = 0.0f;
    t_exit = std::numeric_limits<float>::infinity();

    // x y und z Richtungen durcgehen
    for (int a = 0; a < 3; ++a) {
        const float origin_achse = get(_origin, a);
        //richtung in aktuelle Achse
        const float d = get(_dir, a);
        const float box_begin = get(box.min, a);
        const float box_ende = get(box.max, a);

        //Prüfung ob Strahl parallell
        if (d == 0.0f) {
            if (origin_achse < box_begin || origin_achse > box_ende) return false;
            continue;
        }

        //Eintritt Streifen
        float t1 = (box_begin - origin_achse) / d;
        //Austritt Streifen
        float t2 = (box_ende - origin_achse) / d;
        //Tauschen wenn negativ
        if (t1 > t2) std::swap(t1, t2);

        // Eintritt Kasten
        t_enter = std::max(t_enter, t1);
        // Austritt Kasten
        t_exit = std::min(t_exit, t2);

        // Wenn t_exit > t_enter dann Überlappng und diese Achse des Kastens 'getroffen'
        if (t_enter > t_exit) return false;
    }

    // alle Achsen bestehen und Box ist relevant
    return true;
}


int Ray::traverse(const KdNode &node, const std::vector<Triangle> &triangles,
                  float tMin, float tMax, float &tHit) {

    static constexpr float EPSYLON = 1e-4f;

    ++stats_nodesVisited; // dieser Knoten wird gerade besucht

    // BLattknoten = Dreiecke durchgehen
    if (node.isLeaf()) {
        int   best  = -1;
        float bestT = tMax + EPSYLON;
        //Prüfen ob Strahl Dreieck trifft
        for (int i : node.triangles) {
            ++stats_trianglesTested; // jeder Test zaehlt, auch ohne Treffer
            float t;
            if (intersectTriangle(triangles[i], t) && t >= tMin - EPSYLON && t <= bestT) {
                bestT = t;
                best  = i;
            }
        }
        if (best >= 0) tHit = bestT;
        return best;
    }

    //innnerer Knoten
    const float origin_achse = get(_origin, node.axis);
    const float d = get(_dir, node.axis);

    // näher zur Kamera =  Seite, auf der der Strahl startet
    const bool leftFirst = origin_achse < node.split || (origin_achse == node.split && d <= 0.0f);
    const KdNode& nearNode  = leftFirst ? *node.left  : *node.right;
    const KdNode& farNode   = leftFirst ? *node.right : *node.left;


    // KIND DARF NUR MIT DEM STÜCK STRAHL ARBEITEN DAS IN IHM LIEGT!

    //Fälle abdecken

    //parallel zur Ebene = nicht teilen einfaches nähestes Kind besuchen
    if (d == 0.0f)
        return traverse(nearNode, triangles, tMin, tMax, tHit);

    float tSplit = (node.split - origin_achse) / d;

    //Ebene erst NACH diesem Abschnitt (oder hinter der Kamera): fern wird nie erreicht
    if (tSplit > tMax || tSplit <= 0.0f)
        return traverse(nearNode, triangles, tMin, tMax, tHit);

    //Ebene schon VOR diesem Abschnitt gekreuzt: der Strahl ist schon drüben
    if (tSplit < tMin)
        return traverse(farNode, triangles, tMin, tMax, tHit);

    // Ebene MITTEN im Abschnitt: Stück teilen, erst nah, dann fern
    const int hit = traverse(nearNode, triangles, tMin, tSplit, tHit);
    if (hit >= 0) return hit;
    return traverse(farNode, triangles, tSplit, tMax, tHit);
}


int Ray::raycastKdTree(const KdNode& root, const std::vector<Triangle>& triangles, float& tHit) {
    tHit = INF;

    // Check Strahl in Szene
    float t_enter, t_exit;
    if (!intersectBox(root.box, t_enter, t_exit)) return -1;

    // Nur Stük Strahl, das in der Szene liegt
    return traverse(root, triangles, t_enter, t_exit, tHit);
}



