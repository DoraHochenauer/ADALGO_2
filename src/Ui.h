#pragma once

// Einfache Bedienelemente (Text, Rechtecke, Buttons), die mit OpenGL ueber die 3D-Szene
// gezeichnet werden. Koordinaten in Pixeln: (0, 0) = oben links im Fenster.

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "Geometry.h"

// Rechteck in Pixeln (x, y = obere linke Ecke).
struct UiRect {
    float x, y, w, h;
    bool contains(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

// Schrift einmal nach dem Erstellen des OpenGL-Kontexts anlegen. Gibt false bei Fehler zurueck.
bool uiInit(HDC hdc);

// Breite eines Texts in Pixeln (fuer das Anordnen der Elemente).
float uiTextWidth(const char* text);

// Hoehe einer Textzeile in Pixeln.
float uiTextHeight();

// Ab hier bis uiEnd() wird in Pixel-Koordinaten ueber die Szene gezeichnet
// (ohne Licht, Nebel und Tiefentest).
void uiBegin(int windowWidth, int windowHeight);
void uiEnd();

// Zeichenfunktionen (nur zwischen uiBegin und uiEnd aufrufen).
// Farben: r, g, b jeweils 0 bis 1. Nur einfache Zeichen (keine Umlaute).
void uiFillRect(const UiRect& r, Vec3 color);
void uiOutlineRect(const UiRect& r, Vec3 color);
void uiText(float x, float y, const char* text, Vec3 color); // x, y = obere linke Ecke des Texts
void uiButton(const UiRect& r, const char* label, bool hover);
