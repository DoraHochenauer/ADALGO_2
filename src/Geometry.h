#pragma once

#include <cmath>

struct Vec3 {
    float x, y, z;
};

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }

inline Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

inline Vec3 normalize(Vec3 v) {
    float len = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    return len > 0.0f ? v * (1.0f / len) : v;
}

// Koordinate eines Punkts auf einer Achse: 0 = x, 1 = y, 2 = z.
inline float get(const Vec3& v, int axis) { return axis == 0 ? v.x : (axis == 1 ? v.y : v.z); }
inline void  set(Vec3& v, int axis, float value) {
    if (axis == 0) v.x = value;
    else if (axis == 1) v.y = value;
    else v.z = value;
}

// Ein Dreieck der Szene in Weltkoordinaten.
// Eckpunkte gegen den Uhrzeigersinn (von aussen gesehen), damit GL_CULL_FACE passt.
// Die Normale wird bei Bedarf aus den Eckpunkten berechnet.
struct Triangle {
    Vec3 a, b, c;
    Vec3 color; // r, g, b jeweils 0 bis 1
};

// Achsenparalleler Kasten (axis-aligned bounding box): kleinste und groesste Ecke.
// Wird fuer die Knoten des k-d Trees, das Drahtgitter und den Strahltest gebraucht.
struct AABB {
    Vec3 min, max;
};
