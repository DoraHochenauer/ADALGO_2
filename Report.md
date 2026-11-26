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
| `src/Geometry.h` | `Vec3` und Vektor-Rechenfunktionen (`+`, `-`, `*`, `cross`, `normalize`), `Triangle` (drei Eckpunkte + Farbe) |
| `src/Scene.h/.cpp` | Bausteine für die Dreiecksliste: `addBox` (Quader, 12 Dreiecke), `addPyramid` (4 Dreiecke), `addGround` (Boden, 2 Dreiecke pro Kachel) |

`Vec3` stand ursprünglich in `main.cpp`. Wir haben es in einen eigenen Header verschoben, damit auch Szene, k-d Tree und Ray Casting es benutzen können. Die Funktionen sind dort `inline` statt `static`, damit sie in mehreren Übersetzungseinheiten verwendet werden dürfen.

**TODO:** Tabelle ergänzen, sobald Scene, KdTree und Raycast dazukommen.

## 4. Szene und Kamera

Die Szene wird im Programm erzeugt (kein Datei-Import):

- Boden aus Schachbrett-Kacheln
- „Stadt“ aus Quadern auf einem 11 × 11 Raster, Höhe, Breite und Farbe per deterministischem Pseudo-Zufall (die Szene sieht bei jedem Start gleich aus)
- vier Pyramiden und ein Sockel in der Mitte
- ein Würfel, der über dem Sockel schwebt (ursprünglich rotierend, jetzt fest, siehe unten)

Kamera (Ego-Perspektive):

| Eingabe | Wirkung |
|---|---|
| Linksklick | Maus einfangen, mit der Maus umsehen |
| W A S D | bewegen |
| Leertaste / Strg | hoch / runter |
| Shift | schneller |
| Pfeiltasten | umsehen ohne Maus |
| Mausrad | zoomen |
| Esc | Maus freigeben / beenden |

Damit sind die drei geforderten Kamerabewegungen abgedeckt: **Rotation** (Maus / Pfeiltasten), **Pan** (Verschieben mit W A S D, Leertaste, Strg) und **Zoom** (Mausrad). Der Zoom verändert das Sichtfeld (Field of View) der Perspektive in 5°-Schritten zwischen 15° und 90° (Start: 70°), statt die Kamera zu bewegen. So bleibt die Kameraposition und damit der Ursprung des Strahls beim Zoomen gleich.

Ein Fadenkreuz in der Bildmitte zeigt die Blickrichtung, also die Richtung des Strahls.

### Szene als Dreiecksliste

Für den k-d Tree und das Ray Casting braucht man alle Dreiecke der Szene in Weltkoordinaten. Die ursprüngliche Szene wurde aber direkt mit `glTranslatef`/`glScalef` gezeichnet, ohne die Dreiecke irgendwo zu speichern. Deshalb wird die Szene zusätzlich als Liste von `Triangle` (drei Eckpunkte + Farbe, Farbwerte r, g, b jeweils 0 bis 1) aufgebaut. Die Normale fürs Licht wird beim Zeichnen aus den Eckpunkten berechnet (`normalize(cross(b - a, c - a))`) und nicht gespeichert.

**Quader → 12 Dreiecke.** Ein Quader ist durch `x, y, z, sx, sy, sz` gegeben (wie in `drawBox`): `x` und `z` sind die Mitte, `y` ist die Unterseite, `sx, sy, sz` die vollen Kantenlängen. Daraus folgen die kleinste und die größte Ecke:

| | x | y | z |
|---|---|---|---|
| kleinste Ecke | `x - sx/2` | `y` | `z - sz/2` |
| größte Ecke | `x + sx/2` | `y + sy` | `z + sz/2` |

Jede der 8 Ecken nimmt pro Achse entweder den kleinsten oder den größten Wert. Die Ecken sind so nummeriert, dass 0–1–2–3 rundherum um die Rückseite (min z) und 4–5–6–7 rundherum um die Vorderseite (max z) laufen:

| Ecke | x | y | z |
|---|---|---|---|
| 0 | min | min | min |
| 1 | max | min | min |
| 2 | max | max | min |
| 3 | min | max | min |
| 4 | min | min | max |
| 5 | max | min | max |
| 6 | max | max | max |
| 7 | min | max | max |

Jede der 6 Seitenflächen besteht aus 4 dieser Ecken und wird entlang einer Diagonale in 2 Dreiecke geteilt. Wegen `GL_CULL_FACE` muss jedes Dreieck, von außen auf die Fläche gesehen, gegen den Uhrzeigersinn laufen; sonst gilt es als Rückseite und wird nicht gezeichnet. Dafür schaut man jede Fläche von ihrer Außenseite an (bei Rückseite, Unterseite und linker Seite vertauschen sich dabei links und rechts) und geht von der Ecke unten links aus:

| Fläche | von außen gesehen | Dreieck 1 | Dreieck 2 |
|---|---|---|---|
| Vorderseite (max z) | von vorne | 4, 5, 6 | 4, 6, 7 |
| Rückseite (min z) | von hinten | 1, 0, 3 | 1, 3, 2 |
| Oberseite (max y) | von oben | 7, 6, 2 | 7, 2, 3 |
| Unterseite (min y) | von unten | 5, 4, 0 | 5, 0, 1 |
| rechte Seite (max x) | von rechts | 5, 1, 2 | 5, 2, 6 |
| linke Seite (min x) | von links | 0, 4, 7 | 0, 7, 3 |

**Prüfung:** Die Dreiecksliste wird mit `drawTriangles` gezeichnet (für jedes Dreieck Farbe setzen, dann Normale berechnen und die drei Ecken zeichnen). Ein schwebender Test-Quader (12 Dreiecke) wurde von allen 6 Seiten angeschaut: alle Flächen sind sichtbar, keine ist durch `GL_CULL_FACE` verschwunden. Damit stimmt die Reihenfolge der Ecken.

Die Unterseite bleibt bei `addBox` drin, obwohl die Quader der Stadt auf dem Boden stehen: die Funktion soll auch für schwebende Quader (z. B. den Würfel in der Mitte) stimmen.

**Pyramide → 4 Dreiecke.** Gleiche Punkte und Reihenfolge wie `drawPyramid` (4 Ecken der Grundfläche auf y = 0 und die Spitze). Die Grundfläche wird weggelassen: sie liegt auf dem Boden, die Kamera kann nicht unter 0.5 Höhe, also kann ein Strahl sie nie treffen.

**Boden → 2 Dreiecke pro Kachel.** 60 × 60 Kacheln mit 4 Einheiten Kantenlänge, abwechselnd zwei Grüntöne, jede Kachel von oben gesehen gegen den Uhrzeigersinn in 2 Dreiecke geteilt.

**Ganze Szene.** `buildSceneTriangles` baut beim Start dieselbe Szene wie vorher `drawScene` als Liste auf, mit denselben Pseudo-Zufallswerten. Gezeichnet wird danach nur noch die Liste, damit man genau das sieht, was auch im k-d Tree landet. Der Würfel in der Mitte rotierte ursprünglich; da ein k-d Tree nur für unbewegte Geometrie gilt (sonst müsste er jedes Frame neu gebaut werden), steht er jetzt fest auf 1.75 bis 3.25 Höhe.

| Teil | Anzahl | Dreiecke |
|---|---|---|
| Boden | 3600 Kacheln | 7200 |
| Quader der Stadt | 71 | 852 |
| Pyramiden | 4 | 16 |
| Sockel + Würfel | 2 | 24 |
| **gesamt** | | **8092** |

Der Boden macht fast 90 % aller Dreiecke aus. Für den k-d Tree ist das ein interessanter Fall: viele kleine, flache Dreiecke in einer Ebene und wenige große, hohe Quader.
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
