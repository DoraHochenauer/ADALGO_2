# Report Assignment 2 – k-d Tree & Collision Detection

Gruppe: Verena Hochmayer, Doris Hochenauer

> Entwurf, wird während der Umsetzung laufend ergänzt. Am Ende als PDF abgeben.
> Offene Stellen sind mit **TODO** markiert.

## 1. Aufgabenstellung

Laut Angabe sollen wir einen 3D k-d Tree aus Szenengeometrie aufbauen, die Szene und die Zellen des Baums interaktiv darstellen und mit einem Strahl in Blickrichtung das erste getroffene Dreieck finden.

Anforderungen:

- k-d Tree rekursiv aufbauen, Teilung am Median der Primitive des Knotens
- Teilungsachse = längste Seite der Bounding Box des Knotens
- Dreiecke werden in den Blättern gespeichert
- 3D-Szene mit mehreren Dreiecken/Meshes, freie Kamera (Rotation, Pan, Zoom)
- Drahtgitter der k-d Tree Zellen ein- und ausblendbar
- Strahl in Blickrichtung durch den Baum, nur relevante Zellen besuchen
- erstes getroffenes Dreieck farbig hervorheben

## 2. Sprache und Framework

- C++17, Build mit CMake
- Fenster und Eingabe direkt über die Win32-API, Darstellung mit OpenGL (Fixed Function) und GLU
- keine externen Bibliotheken; OpenGL/GLU sind bei Windows/MinGW bereits dabei
- **Warum:** kein Download von Abhängigkeiten nötig, das Projekt baut sofort in CLion, und die `.exe` läuft ohne Installation (statisch gelinkt, nur `libwinpthread-1.dll` liegt daneben)

## 3. Codestruktur

| Datei | Inhalt |
|---|---|
| `src/main.cpp` | Fenster, OpenGL-Setup, Kamera, Eingabe, Zeichnen der Szene, Hauptschleife |
| `src/Geometry.h` | `Vec3` und Vektor-Rechenfunktionen (`+`, `-`, `*`, `cross`, `normalize`) |

`Vec3` stand ursprünglich in `main.cpp`. Wir haben es in einen eigenen Header verschoben, damit auch Szene, k-d Tree und Ray Casting es benutzen können. Die Funktionen sind dort `inline` statt `static`, damit sie in mehreren Übersetzungseinheiten verwendet werden dürfen.

**TODO:** Tabelle ergänzen, sobald Scene, KdTree und Raycast dazukommen.

## 4. Szene und Kamera

Die Szene wird im Programm erzeugt (kein Datei-Import):

- Boden aus Schachbrett-Kacheln
- „Stadt“ aus Quadern auf einem 11 × 11 Raster, Höhe, Breite und Farbe per deterministischem Pseudo-Zufall (die Szene sieht bei jedem Start gleich aus)
- vier Pyramiden und ein Sockel in der Mitte
- ein rotierender Würfel in der Mitte

Kamera (Ego-Perspektive):

| Eingabe | Wirkung |
|---|---|
| Linksklick | Maus einfangen, mit der Maus umsehen |
| W A S D | bewegen |
| Leertaste / Strg | hoch / runter |
| Shift | schneller |
| Pfeiltasten | umsehen ohne Maus |
| Esc | Maus freigeben / beenden |

Ein Fadenkreuz in der Bildmitte zeigt die Blickrichtung, also die Richtung des Strahls.

**TODO:**
- Szene als Dreiecksliste in Weltkoordinaten (Grundlage für Baum und Strahl), Anzahl der Dreiecke angeben
- Umgang mit dem rotierenden Würfel (bewegte Geometrie passt nicht zu einem statischen Baum)
- Zoom ergänzen (Angabe verlangt Rotation, Pan, Zoom)

## 5. k-d Tree Aufbau

**TODO**, geplante Punkte:

- Datenstruktur der Knoten (Box, Achse, Teilungswert, Kinder, Dreiecks-Indizes im Blatt)
- Achsenwahl: längste Seite der Bounding Box (vgl. Folien „Collision Detection“, Top-down mit AABB)
- Teilungswert: Median der Dreiecks-Schwerpunkte auf dieser Achse
- Umgang mit Dreiecken, die die Teilungsebene schneiden (kommen in beide Kinder, „object redundancy“ bei Space Subdivision)
- Abbruchkriterien (max. Dreiecke pro Blatt, max. Tiefe, Teilung bringt nichts mehr) und warum diese Werte
- Kennzahlen: Knoten, Blätter, Tiefe, Dreiecke pro Blatt, Bauzeit

## 6. Drahtgitter-Darstellung

**TODO:** Taste zum Umschalten, was genau gezeichnet wird (Blätter / alle Knoten, Farbe nach Tiefe).

## 7. Ray Casting

**TODO**, geplante Punkte:

- Strahl: Ursprung = Kameraposition, Richtung = Blickrichtung
- Strahl gegen Box (Slab-Test) und Strahl gegen Dreieck (Möller-Trumbore)
- Traversierung: nahes Kind zuerst, fernes nur wenn nötig, nicht getroffene Zellen überspringen
- Treffer im Blatt nur gültig, wenn er innerhalb des Strahlabschnitts der Zelle liegt (wegen doppelt gespeicherter Dreiecke)
- Hervorhebung des getroffenen Dreiecks

## 8. Korrektheit

**TODO:** Vergleich mit Brute Force über alle Dreiecke (viele zufällige Strahlen, gleiches Ergebnis?).

## 9. Performance und Beobachtungen

**TODO:** Bauzeit, besuchte Knoten und getestete Dreiecke pro Strahl im Vergleich zu Brute Force, Einfluss der Blattgröße / Tiefe.

## 10. Build

**TODO:** Anleitung in README übernehmen (CLion mit MinGW, CMake ≥ 3.20).
