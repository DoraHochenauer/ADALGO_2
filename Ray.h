//
// Created by dorish25 on 28.11.2026.
//

#ifndef SCENE3D_RAY_H
#define SCENE3D_RAY_H

#include  "src/Geometry.h"
#include  "src/KdTree.h"
#include  <vector>

class Ray {
    Vec3 _origin; // = Kameraposition
    Vec3 _dir; // Richtung von Kamera mit Länge 1 (damit man t berechnen kann)


    // gibt true wenn Dreieck getroffen wird
    bool intersectTriangle(const Triangle &tri, float &t);


    bool intersectBox(const AABB &box, float &tEnter, float &tExit);
    int traverse(const KdNode& node, const std::vector<Triangle>& triangles,
                    float tMin, float tMax, float& tHit);
public:
    Ray(Vec3 origin, Vec3 dir) : _origin(origin), _dir(dir) {}
    int raycastKdTree(const KdNode &root, const std::vector<Triangle> &triangles, float &tHit);
    int stats_nodesVisited = 0;
    int stats_trianglesTested = 0;

};


#endif //SCENE3D_RAY_H
