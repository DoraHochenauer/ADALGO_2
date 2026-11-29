# Report Assignment 2 – k-d Tree & Collision Detection

Gruppe: Verena Hochmayer, Doris Hochenauer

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
| `src/main.cpp` | Fenster, OpenGL-Setup, Kamera, Eingabe, Zeichnen der Szene, Leiste oben mit Buttons, Drahtgitter der k-d Zellen, Strahl per Enter mit Hervorhebung und Anzeige unten links, Hauptschleife |
| `src/Ray.h/.cpp` | Klasse `Ray` (Ursprung, Richtung, Zähler): `intersectTriangle` (Möller-Trumbore), `intersectBox` (Slab-Test), `traverse` (rekursiv durch den k-d Tree), `raycastKdTree` (Einstieg) |
| `src/Geometry.h` | `Vec3` und Vektor-Rechenfunktionen (`+`, `-`, `*`, `cross`, `dot`, `normalize`), `Triangle` (drei Eckpunkte + Farbe), `AABB` (Kasten: kleinste und größte Ecke) |
| `src/Ui.h/.cpp` | einfache Bedienelemente über der Szene: Text (Windows-Schrift über `wglUseFontBitmaps`), Rechtecke, Buttons |
| `src/KdTree.h/.cpp` | `KdNode`: Knoten des k-d Trees (Kasten, Achse, Teilungswert, Kinder, Dreiecks-Nummern im Blatt); `computeBox`: Kasten um eine Menge von Dreiecken; `buildKdTree` (rekursiver Aufbau), `computeStats` (Kennzahlen) |
| `src/Scene.h/.cpp` | Bausteine für die Dreiecksliste: `addBox` (Quader, 12 Dreiecke), `addPyramid` (4 Dreiecke), `addSphere` (Kugel aus vielen kleinen Dreiecken), `addGround` (Boden, 2 Dreiecke pro Kachel) |

`Vec3` stand ursprünglich in `main.cpp`. Wir haben es in einen eigenen Header verschoben, damit auch Szene, k-d Tree und Ray Casting es benutzen können. Die Funktionen sind dort `inline` statt `static`, damit sie in mehreren Übersetzungseinheiten verwendet werden dürfen.


## 4. Szene und Kamera

Die Szene wird im Programm erzeugt (kein Datei-Import):

- Boden aus Schachbrett-Kacheln
- „Stadt“ aus Quadern auf einem 11 × 11 Raster, Höhe, Breite und Farbe per deterministischem Pseudo-Zufall (die Szene sieht bei jedem Start gleich aus)
- vier Pyramiden und ein Sockel in der Mitte
- eine Kugel aus 2208 kleinen Dreiecken, die über dem Sockel schwebt (ersetzt den ursprünglich rotierenden Würfel, siehe unten)

Kamera (Ego-Perspektive):

| Eingabe | Wirkung |
|---|---|
| Linksklick | Maus einfangen, mit der Maus umsehen |
| W A S D | bewegen |
| Leertaste / Strg | hoch / runter |
| Shift | schneller |
| Pfeiltasten | umsehen ohne Maus |
| Mausrad | zoomen |
| Enter | Strahl in Blickrichtung schießen, getroffenes Dreieck wird gelb (siehe Abschnitt 7) |
| Esc | Maus freigeben / beenden |
| Buttons in der Leiste oben | k-d Tree Parameter ändern (siehe Abschnitt 5) |
| Button „Drahtgitter“ in der Leiste | Zellen des k-d Trees ein- und ausblenden (siehe Abschnitt 6) |

Damit sind die drei geforderten Kamerabewegungen abgedeckt: **Rotation** (Maus / Pfeiltasten), **Pan** (Verschieben mit W A S D, Leertaste, Strg) und **Zoom** (Mausrad). Der Zoom verändert das Sichtfeld (Field of View) der Perspektive in 5°-Schritten zwischen 15° und 90° (Start: 70°), statt die Kamera zu bewegen. So bleibt die Kameraposition und damit der Ursprung des Strahls beim Zoomen gleich.

Ein Fadenkreuz in der Bildmitte zeigt die Blickrichtung, also die Richtung des Strahls.

![Szene von der Startposition](img/szene.png)

*Abbildung 1: Szene von der Startposition (0, 1.7, 12): Boden, Stadt, Pyramiden, Sockel und Kugel.*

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

Die Unterseite bleibt bei `addBox` drin, obwohl die Quader der Stadt auf dem Boden stehen: die Funktion soll auch für schwebende Quader (z. B. den Würfel, der anfangs in der Mitte schwebte) stimmen.

**Pyramide → 4 Dreiecke.** Gleiche Punkte und Reihenfolge wie `drawPyramid` (4 Ecken der Grundfläche auf y = 0 und die Spitze). Die Grundfläche wird weggelassen: sie liegt auf dem Boden, die Kamera kann nicht unter 0.5 Höhe, also kann ein Strahl sie nie treffen.

**Boden → 2 Dreiecke pro Kachel.** 60 × 60 Kacheln mit 4 Einheiten Kantenlänge, abwechselnd zwei Grüntöne, jede Kachel von oben gesehen gegen den Uhrzeigersinn in 2 Dreiecke geteilt.

**Kugel → viele kleine Dreiecke.** `addSphere` (`src/Scene.cpp`) baut eine UV-Kugel wie einen Globus: `stacks` Breitenkreise von oben nach unten und `slices` Längenkreise rundherum. Ein Punkt auf der Kugel ergibt sich aus zwei Winkeln, θ von 0 (Nordpol) bis π (Südpol) und φ von 0 bis 2π:

```
x = Mitte.x + r · sin θ · cos φ
y = Mitte.y + r · cos θ
z = Mitte.z + r · sin θ · sin φ
```

Jedes Feld zwischen zwei Breiten- und zwei Längenkreisen wird in 2 Dreiecke geteilt, mit den Ecken a = (i, j), b = (i+1, j), c = (i+1, j+1), d = (i, j+1). Die Reihenfolge a–c–b und a–d–c läuft von außen gesehen gegen den Uhrzeigersinn (wegen `GL_CULL_FACE`). An den Polen fallen zwei Ecken eines Felds zusammen (am Nordpol a und d, am Südpol b und c); das jeweils entartete Dreieck (nur ein Strich, Fläche 0) wird weggelassen. Daraus folgen `slices · (2 · stacks − 2)` Dreiecke.

In der Szene: Mitte (0, 2.5, 0), Radius 1 (schwebt also von 1.5 bis 3.5 Höhe über dem Sockel), 48 × 24 → 48 · 46 = **2208 Dreiecke**. **Prüfung:** Ein kleines Testprogramm hat für alle 2208 Dreiecke nachgerechnet, dass die Normale `cross(b − a, c − a)` nach außen zeigt (Skalarprodukt mit „Schwerpunkt − Mitte“ > 0) und kein Dreieck die Fläche 0 hat.

Die Kugel ersetzt den Würfel, damit die Szene auch ein Objekt aus vielen kleinen, eng beieinanderliegenden Dreiecken enthält. Für den k-d Tree ist das der Gegenfall zu den großen Quadern: viele Dreiecke auf wenig Raum.

**Ganze Szene.** `buildSceneTriangles` baut beim Start dieselbe Szene wie vorher `drawScene` als Liste auf, mit denselben Pseudo-Zufallswerten. Gezeichnet wird danach nur noch die Liste, damit man genau das sieht, was auch im k-d Tree landet. Beides gleichzeitig zu zeichnen geht nicht: identische Flächen an derselben Stelle flackern (Z-Fighting). Die alten Zeichenfunktionen (`drawScene`, `drawBox`, `drawPyramid`, `drawGround`) wurden dadurch nicht mehr aufgerufen und deshalb entfernt. Der Würfel in der Mitte rotierte ursprünglich; da ein k-d Tree nur für unbewegte Geometrie gilt (sonst müsste er jedes Frame neu gebaut werden), stand er danach fest auf 1.75 bis 3.25 Höhe. Inzwischen ist er durch eine feste Kugel ersetzt (siehe „Kugel“ oben).

| Teil | Anzahl | Dreiecke |
|---|---|---|
| Boden | 3600 Kacheln | 7200 |
| Quader der Stadt | 71 | 852 |
| Pyramiden | 4 | 16 |
| Sockel | 1 | 12 |
| Kugel (48 × 24) | 1 | 2208 |
| **gesamt** | | **10288** |

Mit Würfel statt Kugel waren es 8092 Dreiecke (Sockel + Würfel = 24); die Messungen in Abschnitt 5 bis einschließlich „Verbesserung der Teilung“ stammen von dieser Szene.

Der Boden macht etwa 70 % aller Dreiecke aus, die Kugel gut 20 %. Für den k-d Tree ist das ein interessanter Fall: viele kleine, flache Dreiecke in einer Ebene, wenige große, hohe Quader und eine Kugel mit vielen kleinen Dreiecken auf engem Raum.

## 5. k-d Tree Aufbau

Der Baum wird top-down aufgebaut (vgl. Folien „Collision Detection“, Construction: Bound everything → Split-Ebene wählen → Objekte aufteilen → rekursiv weiter).

**Teilungsachse.** Laut Angabe die längste Seite der Bounding Box des Knotens (Folien: „Find minimal box, then split along longest axis“). Bei gleich langen Seiten gewinnt die erste Achse in der Reihenfolge x, y, z. Beispiel: Die ganze Szene ist 240 × ca. 16 × 240 groß (x × y × z); x und z sind gleich lang, also wird zuerst entlang x geteilt. Die y-Achse ist mit ca. 16 viel zu kurz.

**Teilungswert (Median).** Um Dreiecke entlang einer Achse zu sortieren, braucht man pro Dreieck eine einzige Zahl. Ein Dreieck hat aber drei Ecken mit drei verschiedenen Koordinaten. Wir nehmen den **Schwerpunkt** (Durchschnitt der drei Ecken, z. B. `(a.x + b.x + c.x) / 3`), weil er angibt, wo das Dreieck als Ganzes liegt. Die kleinste oder größte Ecke würde lange Dreiecke zu weit zu einer Seite verschieben. Der Median dieser Schwerpunkte ist die Teilungsebene: links und rechts davon liegt jeweils etwa die Hälfte der Dreiecke.

**Dreiecke auf der Teilungsebene.** Ein Dreieck kann über die Teilungsebene hinausragen, z. B. Schwerpunkt links, eine Ecke rechts. Würde es nur in einer Hälfte gespeichert, findet ein Strahl, der nur durch die andere Hälfte läuft, das herausragende Stück nicht. Deshalb kommt so ein Dreieck in **beide** Kinder. Das ist der typische Unterschied eines k-d Trees (Raumaufteilung, „object redundancy“) zu einer BVH (Objektaufteilung, „spatial redundancy“), vgl. Folien „BVH vs Space Subdivision“.

**Abbruchkriterien.** Die Folien („Stopping Criteria For Top-Down Creation“) nennen: Box leer, nur ein Primitiv, weniger als N Primitive, maximale Rekursionstiefe. Ein Knoten wird bei uns zum Blatt, wenn

1. er **weniger als 5 Dreiecke** enthält (deckt „leer“ und „nur ein Dreieck“ mit ab),
2. die **maximale Tiefe 20** erreicht ist (Sicherheitsgrenze), oder
3. die **Teilung nichts mehr bringt**, d. h. ein Kind wieder alle Dreiecke des Elternknotens enthält. Das ist nötig, weil Dreiecke auf der Teilungsebene in beide Kinder kommen: liegen alle Dreiecke eines Knotens auf der Ebene, würde sonst endlos ohne Fortschritt weitergeteilt.

N = 5 liegt in der Mitte zwischen einem tiefen Baum mit sehr wenigen Dreiecken pro Blatt (viele Knoten, viele Box-Tests beim Durchlaufen) und einem flachen Baum mit vielen Dreiecken pro Blatt (wenige Knoten, aber mehr Dreieckstests pro Blatt). Bei 8092 Dreiecken ergibt das grob 8092 / 5 ≈ 1600 Blätter und damit eine Tiefe um 11, also deutlich unter der Grenze von 20.

**Datenstruktur.** Es gibt innere Knoten (wurden geteilt, haben zwei Kinder) und Blätter (werden nicht mehr geteilt, speichern Dreiecke). Beide werden mit derselben Struktur `KdNode` (`src/KdTree.h`) dargestellt:

| Feld | Wofür | innerer Knoten | Blatt |
|---|---|---|---|
| `box` (`AABB`: min, max) | Drahtgitter, Strahltest | ✔ | ✔ |
| `axis` (0 = x, 1 = y, 2 = z) | Strahl: links oder rechts weiter? | ✔ | – |
| `split` (Median) | Strahl: links oder rechts weiter? | ✔ | – |
| `left`, `right` (`std::unique_ptr`) | Kinder | ✔ | leer |
| `triangles` (`std::vector<int>`) | Dreiecke, die der Strahl testet | – | ✔ |

- Ein innerer Knoten speichert keine Dreiecke, sondern gibt sie beim Teilen an seine Kinder weiter.
- Blätter speichern nur die **Nummern** der Dreiecke in der Dreiecksliste. Ein Dreieck, das über einer Teilungsebene liegt und deshalb in mehreren Blättern vorkommt, liegt so nur einmal im Speicher.
- Ob ein Knoten ein Blatt ist, wird an den fehlenden Kindern erkannt (`left == nullptr`), nicht an den Dreiecken, weil ein Blatt auch leer sein kann.
- `std::unique_ptr` gibt die Kinder automatisch frei, wenn der Elternknoten gelöscht wird.
- `AABB` (axis-aligned bounding box, kleinste und größte Ecke) steht in `src/Geometry.h`, weil auch Drahtgitter und Strahl es brauchen.

**Kasten um eine Menge von Dreiecken (`computeBox`).** Alle Ecken aller Dreiecke werden durchgegangen; pro Achse merkt man sich den bisher kleinsten und größten Wert. Startwerte: `min` = +∞ (jede echte Zahl ist kleiner und ersetzt den Startwert), `max` = −∞ (jede echte Zahl ist größer). Aufwand O(n) für n Dreiecke.

**Rekursiver Aufbau (`buildKdTree` / `buildNode`).** Die Wurzel bekommt alle Dreiecke und den Kasten um die ganze Szene. Jeder Knoten:

1. prüft Abbruch 1 und 2 (weniger als 5 Dreiecke, Tiefe 20) → Blatt
2. wählt die Achse der längsten Seite seines Kastens
3. berechnet die Schwerpunkte seiner Dreiecke auf dieser Achse und findet davon den Median mit `std::nth_element` (sortiert nur so weit, bis der mittlere Wert an seinem Platz steht: O(n) statt O(n log n) für komplettes Sortieren)
4. teilt die Dreiecke auf: liegt ein Dreieck (auch) echt links der Ebene (`lo < split`), kommt es nach links, liegt es (auch) echt rechts (`hi > split`), nach rechts; Dreiecke über der Ebene also in beide. Ein Dreieck, das die Ebene nur berührt, kommt nur auf seine Seite; ein flaches Dreieck genau in der Ebene kommt nach links (siehe „Verbesserung“ unten)
5. prüft Abbruch 3 (ein Kind hätte wieder alle Dreiecke) → Blatt
6. teilt seinen **Kasten** an der Ebene in zwei Kästen (nicht: Kasten neu um die Dreiecke des Kindes berechnen). So zerlegen die Zellen den Raum lückenlos und ohne Überlappung, genau das zeigt später das Drahtgitter
7. baut die beiden Kinder rekursiv

**Kennzahlen der ersten Version** (Debug-Build, 8092 Dreiecke; ganze Dreiecke, `≤`/`≥` beim Aufteilen; aktuelle Werte siehe „Verbesserung“ unten):

| Kennzahl | Wert |
|---|---|
| Bauzeit | ca. 6.6 ms |
| Knoten | 1037 |
| Blätter | 519 (davon 0 leer) |
| Tiefe | 10 |
| Dreiecke in allen Blättern | 15107 (jedes Dreieck im Schnitt in 1.87 Blättern) |
| meiste Dreiecke in einem Blatt | 66 |

**Beobachtung.** Es gibt weniger Blätter als geschätzt (519 statt ca. 1600), und Blätter haben im Schnitt ca. 29 statt unter 5 Dreiecke. Grund: Die Teilungsebene liegt genau auf einem Schwerpunkt, also schneidet sie immer mindestens das Median-Dreieck selbst. Beim Boden (regelmäßiges Gitter, 90 % der Dreiecke) schneidet jede Ebene eine ganze Reihe Kacheln, diese Dreiecke landen in beiden Kindern (daher 1.87 statt 1.0). Wird eine Zelle schmal genug, ragen alle ihre Dreiecke über die Ebene, und Abbruch 3 greift, obwohl noch mehr als 5 Dreiecke drin sind.

**Einstellbare Parameter (Leiste oben).** Die Abbruchwerte stehen nicht fest im Code (Kritik aus Assignment 1), sondern in `KdParams` mit Startwerten (5 und 20). Im Programm lassen sie sich über eine Leiste am oberen Fensterrand ändern:

```
min. Dreiecke [-] 5 [+]   max. Tiefe [-] 20 [+]   [Drahtgitter: aus]   3171 Knoten | 1586 Blaetter | Tiefe 15 | max. 50 pro Blatt | 9.7 ms
```

- Ein Klick auf `-` / `+` ändert den Wert um 1 (erlaubt: min. Dreiecke 1 bis 1000, Tiefe 0 bis 40) und baut den Baum sofort neu.
- Rechts stehen die Kennzahlen des aktuellen Baums, so sieht man die Wirkung direkt ohne Konsole. Die Konsole zeigt zusätzlich alle Kennzahlen.
- Klickbar sind die Buttons nur bei freier Maus (Mauszeiger sichtbar, ggf. vorher Esc). Ein Klick in die Leiste fängt die Maus nicht ein; ein Klick in die Szene schon, wie bisher.
- Umsetzung: OpenGL kann selbst keinen Text zeichnen. `wglUseFontBitmaps` erzeugt aus einer Windows-Schrift (Segoe UI) für jedes Zeichen eine kleine Bitmap als Display-Liste; Text wird gezeichnet, indem man die Listen seiner Zeichen aufruft. Daher nur einfache Zeichen, Umlaute als ae/oe/ue. Die Leiste wird in Pixel-Koordinaten über die Szene gezeichnet (eigene Projektion, ohne Licht, Nebel und Tiefentest), so wie das Fadenkreuz.

**Test mit anderen Abbruchwerten (erste Version):**

| min. Dreiecke | max. Tiefe | Ergebnis |
|---|---|---|
| 5 (Standard) | 20 (Standard) | 1037 Knoten, 519 Blätter, Tiefe 10, 1.87 pro Dreieck, max. 66 |
| 1 | 20 | gleich wie Standard |
| 20 | 20 | gleich wie Standard |
| 2 | 30 | gleich wie Standard |
| 5 | 10 bis 30 | gleich wie Standard (getestet über die Buttons) |
| 5 | 9 | 865 Knoten, 433 Blätter, Tiefe 9, max. 66 pro Blatt, 5.2 ms |
| 5 | 5 | 63 Knoten, 32 Blätter, Tiefe 5, 1.18 pro Dreieck, max. 328 |

Die max. Tiefe hat von 10 bis 30 keine Wirkung, erst ab 9 abwärts ändert sich der Baum. Grund: Ohne Grenze endet der Baum von selbst bei Tiefe 10 (alle Blätter durch die anderen Abbruchkriterien), eine Grenze von 10 oder mehr greift also nie. Ab 9 schneidet die Grenze die untersten Ebenen ab: weniger Knoten und Blätter, kürzere Bauzeit.

**Befund aus dem Test:** Die min. Dreiecke pro Blatt haben zwischen 1 und 20 **keine Wirkung**. Das heißt: Kein Blatt entsteht durch „weniger als N Dreiecke“, alle enden durch Abbruch 3 („Teilung bringt nichts“), und zwar schon bei mindestens 20 Dreiecken. Die Tiefengrenze wirkt dagegen wie erwartet.

### Verbesserung der Teilung: Berühren ist nicht Überlappen

**Ursache.** Ist die längste Seite einer Zelle die Höhe (y), liegt der Median oft bei **y = 0**, weil die meisten Dreiecke flacher Boden sind. Mit `≤`/`≥` kam dann *jedes* Dreieck in beide Kinder: der Boden (liegt genau in der Ebene) und jede Hauswand (berührt den Boden bei y = 0 mit ihrer Unterkante). Die Teilung brachte nichts, Abbruch 3 machte die Zelle zum Blatt, obwohl sie noch viele Dreiecke hatte. Neue Regel:

- links, wenn das Dreieck echt links der Ebene liegt (`lo < split`)
- rechts, wenn es echt rechts liegt (`hi > split`)
- über der Ebene → beide (wie bisher)
- berührt es die Ebene nur mit einer Kante oder Ecke → nur auf seine Seite
- liegt es flach genau in der Ebene → links (irgendeine Seite muss es bekommen)

| Version | Knoten | Blätter | Tiefe | pro Dreieck | max. pro Blatt | Bauzeit |
|---|---|---|---|---|---|---|
| erste Version | 1037 | 519 | 10 | 1.87 | 66 | 6.6 ms |
| neue Regel (aktuell) | 3171 | 1586 | 15 | 2.45 | 50 | 9.7 ms |

Ein zusätzlicher Versuch, für den Median nur den Teil des Dreiecks innerhalb der Zelle zu verwenden, brachte allein kaum etwas (628 statt 519 Blätter) und wurde deshalb nicht übernommen.

Mit der neuen Regel passt die Zahl der Blätter zur Abschätzung (8092 / 5 ≈ 1600), und das größte Blatt hat nur noch 50 statt 66 Dreiecke. Dafür kommen Dreiecke häufiger in mehrere Blätter (2.45 statt 1.87), weil feiner geteilt wird und mehr Ebenen durch große Dreiecke gehen. Die Bauzeit steigt, liegt aber weiter unter 10 Millisekunden und fällt nur einmal beim Start bzw. beim Ändern der Parameter an.

**Test mit anderen Abbruchwerten (aktuelle Version, max. Tiefe 20):**

| min. Dreiecke | Knoten | Blätter | Tiefe | pro Dreieck | max. pro Blatt | Bauzeit |
|---|---|---|---|---|---|---|
| 1 | 3171 | 1586 | 15 | 2.45 | 50 | 9.7 ms |
| 5 | 3171 | 1586 | 15 | 2.45 | 50 | 9.7 ms |
| 10 | 3057 | 1529 | 14 | 2.44 | 50 | 9.2 ms |
| 20 | 1763 | 882 | 12 | 2.09 | 50 | 7.1 ms |
| 50 | 787 | 394 | 10 | 1.71 | 50 | 5.1 ms |

Jetzt wirkt der Parameter wie erwartet: größeres N → weniger, aber vollere Blätter, flacherer Baum, kürzere Bauzeit. Zwischen 1 und 5 ändert sich nichts, weil die Blätter dort schon vorher durch Abbruch 3 enden. Das größte Blatt bleibt bei 50 Dreiecken: Dort liegen alle Dreiecke über jeder möglichen Ebene, z. B. viele Hauswände und Bodenkacheln, die sich in einer kleinen Zelle treffen.

### Szene mit Kugel

Nach dem Austausch Würfel → Kugel (10288 statt 8092 Dreiecke, Standardwerte 5 / 20, Debug-Build, eine Messung):

| Szene | Knoten | Blätter | Tiefe | pro Dreieck | max. pro Blatt | Bauzeit |
|---|---|---|---|---|---|---|
| mit Würfel (8092 Dreiecke) | 3171 | 1586 | 15 | 2.45 | 50 | 9.7 ms |
| mit Kugel (10288 Dreiecke) | 7323 | 3662 (0 leer) | 19 | 3.41 | 78 | 42.2 ms |

Obwohl nur gut 2000 Dreiecke dazukommen, hat der Baum mehr als doppelt so viele Knoten und ist 4 Ebenen tiefer. Die 2208 Kugel-Dreiecke liegen auf sehr kleinem Raum, um sie bis auf wenige Dreiecke pro Blatt zu trennen, braucht es viele zusätzliche Teilungen in diesem Bereich. Jede dieser Teilungsebenen schneidet auch durch Boden- und Sockeldreiecke in der Nähe, deshalb steigt die Mehrfachspeicherung auf 3.41.

**Messungen mit Kugel (Release-Build).** Die Werte oben stammen aus dem Debug-Build mit je einer Messung. Für die endgültigen Zahlen wurde jeder Baum im Release-Build 7-mal gebaut (angegeben: Median, in Klammern kleinster und größter Wert).

| min. Dreiecke | max. Tiefe | Knoten | Blätter | Tiefe | pro Dreieck | max. pro Blatt | Bauzeit |
|---|---|---|---|---|---|---|---|
| 1 | 20 | 7353 | 3677 | 19 | 3.41 | 78 | 7.3 ms (6.8–7.8) |
| **5** | **20** | **7323** | **3662** | **19** | **3.41** | **78** | **6.7 ms (6.5–7.2)** |
| 10 | 20 | 5871 | 2936 | 19 | 3.20 | 78 | 4.7 ms (4.6–5.4) |
| 20 | 20 | 2903 | 1452 | 14 | 2.53 | 78 | 2.9 ms (2.8–3.8) |
| 50 | 20 | 1053 | 527 | 10 | 1.87 | 78 | 1.8 ms (1.7–2.1) |
| 100 | 20 | 493 | 247 | 9 | 1.57 | 98 | 1.3 ms (1.2–1.3) |
| 5 | 5 | 63 | 32 | 5 | 1.19 | 429 | 0.6 ms |
| 5 | 10 | 1803 | 902 | 10 | 2.12 | 78 | 2.2 ms (2.2–2.5) |
| 5 | 15 | 7131 | 3566 | 15 | 3.38 | 78 | 6.1 ms (5.9–7.2) |
| 5 | 25 / 30 | 7323 | 3662 | 19 | 3.41 | 78 | ca. 6.8 ms |

**Greift die Tiefengrenze 20?** Nein. Ohne Grenze endet der Baum von selbst bei Tiefe 19, alle Blätter entstehen durch die anderen beiden Abbruchkriterien. Mit Grenze 25 oder 30 entsteht genau derselbe Baum. Erst ab einer Grenze von 18 abwärts wird der Baum kleiner.

Die Bauzeit im Release-Build (6.7 ms) ist deutlich kürzer als die einmalige Debug-Messung (42.2 ms). Sie fällt nur beim Start und beim Ändern der Parameter an.

Der Parameter „min. Dreiecke“ wirkt wie in der Szene ohne Kugel: größeres N → weniger, vollere Blätter, flacherer Baum, kürzere Bauzeit. Das größte Blatt bleibt bis N = 50 bei 78 Dreiecken. Das sind Dreiecke, die über jeder möglichen Teilungsebene liegen.

## 6. Drahtgitter-Darstellung

Die Zellen des k-d Trees lassen sich als blaues Drahtgitter über der Szene einblenden. Ein- und ausgeschaltet wird es über einen Button in der Leiste oben.

### Button „Drahtgitter“

Der Button nutzt dieselbe Leiste wie die Parameter-Buttons (Abschnitt 5) und wurde an vier Stellen in `main.cpp` ergänzt:

| Stelle | Änderung |
|---|---|
| globaler Zustand | `g_showWireframe` (Start: `false`), merkt sich, ob das Drahtgitter angezeigt wird |
| `enum ButtonId` | neuer Eintrag `BTN_WIREFRAME`, **vor** `BTN_COUNT`; dadurch wird `g_buttons[BTN_COUNT]` automatisch um einen Platz größer, und die Schleifen über alle Buttons (Zeichnen, Klick) erfassen ihn ohne weitere Änderung |
| `onButton` | `BTN_WIREFRAME` schaltet nur `g_showWireframe` um (`!g_showWireframe`) und kehrt sofort zurück, ohne `g_rebuildTree` zu setzen: der Baum selbst ändert sich dabei nicht und muss nicht neu gebaut werden |
| `layoutToolbar` | Platz rechts neben `max. Tiefe [+]`, vor den Kennzahlen. Breite = Breite des längeren Texts „Drahtgitter: aus“ + Rand, damit beide Beschriftungen passen |
| `drawToolbar` | Die Beschriftungen standen als feste Liste `{"-", "+", "-", "+"}` im Code. Der neue Button bekommt dort einen leeren Eintrag; seine Beschriftung wird beim Zeichnen je nach Zustand gesetzt: „Drahtgitter: an“ / „Drahtgitter: aus“ |

```
min. Dreiecke [-] 5 [+]   max. Tiefe [-] 20 [+]   [Drahtgitter: aus]   Kennzahlen ...
```

### Was gezeichnet wird: nur die Blätter

Gezeichnet werden die Kästen (`box`) aller **Blätter**, nicht aller Knoten. Weil beim Aufbau der Kasten des Elternknotens an der Ebene zerschnitten wird (Abschnitt 5, Schritt 6), füllen die Blätter zusammen den ganzen Szenenkasten lückenlos und ohne Überlappung. Ihre Kanten enthalten damit schon alle Teilungsebenen. Würden auch die inneren Knoten gezeichnet, lägen viele Linien doppelt übereinander, ohne dass man mehr sieht.

Da das Drahtgitter in jedem Bild aus `g_kdRoot` gezeichnet wird, zeigt es nach einem Neuaufbau über die Parameter-Buttons sofort den neuen Baum.

### Umsetzung

Drei kleine Funktionen in `main.cpp`, direkt unter `drawTriangles`:

1. **`drawBoxEdges(const AABB&)`** zeichnet die 12 Kanten eines Kastens. Aus `min` und `max` entstehen die 8 Ecken (pro Achse entweder der kleinste oder der größte Wert). Die Nummerierung ist hier anders als bei `addBox`: 0–3 laufen rundherum um die **Unterseite**, 4–7 in derselben Reihenfolge um die **Oberseite**. Damit lassen sich die Kanten einfach aufschreiben:

   | Kanten | Ecken-Paare |
   |---|---|
   | unten rundherum | 0–1, 1–2, 2–3, 3–0 |
   | oben rundherum | 4–5, 5–6, 6–7, 7–4 |
   | senkrecht | 0–4, 1–5, 2–6, 3–7 |

   Gezeichnet wird mit `GL_LINES`: je zwei Punkte ergeben eine Linie.

2. **`drawLeafBoxes(const KdNode&)`** läuft rekursiv durch den Baum (wie `collectStats`): bei einem Blatt den Kasten zeichnen, sonst für beide Kinder weitermachen.

3. **`drawKdWireframe(const KdNode&)`** stellt die Zeichen-Einstellungen für Linien ein, zeichnet und stellt sie wieder her:
   - `glPushAttrib` / `glPopAttrib` merken sich die aktuellen Einstellungen und setzen sie danach zurück, damit für die Szene im nächsten Bild wieder alles wie vorher ist.
   - Licht aus (`glDisable(GL_LIGHTING)`): mit Licht würden die Linien schattiert und hätten nicht genau die gewünschte Farbe.
   - Farbe Blau (0, 0, 1), Linienbreite 1.
   - Tiefentest bleibt an: Linien hinter Häusern werden verdeckt, so sieht man, welche Zelle wo im Raum liegt. Der Nebel bleibt ebenfalls an, entfernte Linien verblassen wie die Szene.

**Reihenfolge in `render`.** Der Aufruf `if (g_showWireframe) drawKdWireframe(*g_kdRoot);` steht direkt nach `drawTriangles`: Das Drahtgitter ist 3D und braucht die Kamera aus `gluLookAt`; danach folgen Fadenkreuz und Leiste, die auf 2D umschalten und oben drauf liegen.

![Drahtgitter von vorne](img/drahtgitter.png)

*Abbildung 2: Drahtgitter der k-d Zellen (Blätter) von der Startposition. Um die Kugel liegen die Zellen sehr dicht, im freien Raum sind sie groß.*

![Drahtgitter von oben](img/drahtgitter_oben.png)

*Abbildung 3: Drahtgitter von schräg oben. Man sieht die ersten Teilungen entlang x und z durch die Mitte der Szene und die feine Unterteilung um Kugel und Sockel.*

Die Bilder zeigen das erwartete Verhalten des Median-Splits: Wo viele Dreiecke liegen (Kugel mit 2208 Dreiecken), wird oft geteilt und die Zellen werden klein. Leerer Raum bleibt in großen Zellen.

**Performance.** Bei 3662 Blättern sind es 3662 · 12 ≈ 44 000 Linien pro Bild im Immediate Mode. Das Programm läuft mit und ohne Drahtgitter mit 60 FPS. Diese Grenze kommt vermutlich von VSync (Bildwiederholrate des Monitors), deshalb lässt sich ein Unterschied so nicht messen. Auf dem Testrechner (Intel Iris Xe) kostet das Drahtgitter also nicht spürbar Bildrate.

## 7. Ray Casting

Mit **Enter** wird ein Strahl von der Kamera in Blickrichtung (durch das Fadenkreuz) geschossen. Der k-d Tree liefert das erste getroffene Dreieck, das danach gelb gezeichnet wird.

### Der Strahl und der Parameter t

Der Strahl steht in der Klasse `Ray` (`Ray.h` / `Ray.cpp`): Ursprung `_origin` = Kameraposition, Richtung `_dir` = Blickrichtung `g_cam.lookDir()`. Jeder Punkt auf dem Strahl ist

```
P(t) = origin + t · dir
```

`dir` gibt nur die Richtung an, `t` wie weit man ihr folgt. Weil `lookDir()` nur aus `sin`/`cos` gebaut ist, hat `dir` die Länge 1, und `t` ist genau der Abstand von der Kamera. Alle Teile des Ray Castings (Kasten-Test, Teilungsebenen, Dreieckstest) rechnen in diesem t; deshalb lassen sich ihre Ergebnisse direkt vergleichen. Der erste Treffer ist der mit dem **kleinsten positiven t**.

Ablauf beim Drücken von Enter:

```
Enter → raycastKdTree
          ├─ intersectBox(Kasten der Wurzel)   → Stück [t_enter, t_exit] in der Szene
          └─ traverse(Wurzel, t_enter, t_exit)  → rekursiv, von vorne nach hinten
                └─ im Blatt: intersectTriangle für jedes Dreieck des Blatts
      → kleinstes t = erstes Dreieck → gelb zeichnen
```

### Strahl gegen Dreieck: Möller-Trumbore (`intersectTriangle`)

Der Treffpunkt lässt sich auf zwei Arten beschreiben: als Punkt auf dem Strahl, `origin + t · dir`, und als Punkt im Dreieck, `a + u · kante1 + v · kante2` mit `kante1 = b − a`, `kante2 = c − a`. Er liegt im Dreieck, wenn `u ≥ 0`, `v ≥ 0` und `u + v ≤ 1`. Gleichsetzen ergibt mit `s = origin − a`:

```
s = u · kante1 + v · kante2 − t · dir
```

Das sind 3 Gleichungen (x, y, z) mit den 3 Unbekannten u, v, t. Möller-Trumbore löst sie mit der Cramerschen Regel. Die dabei auftretenden Determinanten sind Volumen schiefer Kästen aus drei Pfeilen (Skalarprodukt mit einem Kreuzprodukt):

- `p = cross(dir, kante2)` steht senkrecht auf `dir` und `kante2`, seine Länge ist die Fläche des Parallelogramms aus beiden.
- `det = dot(kante1, p)` = Fläche × Höhe von `kante1` = Volumen des Kastens aus `kante1`, `dir`, `kante2`.
- Ein Volumen ist 0 für alles, was in der Ebene der beiden anderen Pfeile liegt. Damit blendet es zwei Richtungen aus: `u = dot(s, p) / det` misst nur den Anteil von `kante1` in `s`, die Anteile von `kante2` und `dir` fallen heraus. Für `v` und `t` geht man genauso vor, mit `q = cross(s, kante1)`: `v = dot(dir, q) / det`, `t = dot(kante2, q) / det`.
- `p` und `q` werden je zweimal verwendet, das macht das Verfahren schnell (2 Kreuz- und 4 Skalarprodukte).

Abbrüche, in dieser Reihenfolge:

| Prüfung | Bedeutung |
|---|---|
| `fabs(det) < 1e-8` | Kasten (fast) platt → Strahl parallel zum Dreieck, kein Treffer; außerdem würde danach durch `det` geteilt |
| `u < 0` oder `u > 1` | Treffpunkt außerhalb des Dreiecks |
| `v < 0` oder `u + v > 1` | Treffpunkt außerhalb des Dreiecks |
| `t > 1e-6` | nur Treffer vor der Kamera zählen |

**Warum `< 1e-8` statt `== 0`:** Durch Rundung ist `det` bei einem parallelen Strahl fast nie exakt 0, und ein winziges `det` ergibt beim Teilen riesige, ungenaue Werte bzw. `inf`/`NaN`. Die Schwelle muss aber deutlich kleiner sein als das `det` der kleinsten Dreiecke (Kugel, Kantenlänge ca. 0.13, am Pol noch schmaler), sonst würden echte Treffer verworfen.

Durch `fabs(det)` zählen Vorder- und Rückseite eines Dreiecks; das Vorzeichen von `det` gibt an, von welcher Seite der Strahl kommt. Das Ergebnis kommt doppelt zurück: Rückgabewert `true`/`false` (getroffen?) und `t` über eine Referenz (wie weit?); `t` ist nur bei `true` gültig.

### Strahl gegen Kasten: Slab-Test (`intersectBox`)

Ein achsenparalleler Kasten ist der Bereich, in dem der Strahl gleichzeitig in drei „Streifen“ liegt: zwischen `min.x` und `max.x`, zwischen `min.y` und `max.y` und zwischen `min.z` und `max.z`. Die Schleife geht die drei Achsen durch und berechnet pro Achse, wann der Strahl die beiden Wände des Streifens erreicht:

```
t1 = (box_begin − origin_achse) / d       t2 = (box_ende − origin_achse) / d
```

- Läuft der Strahl auf dieser Achse rückwärts (`d < 0`), erreicht er `box_ende` zuerst → `t1` und `t2` tauschen, damit `t1` immer der Eintritt und `t2` der Austritt ist.
- `t_enter = max(t_enter, t1)`: im Kasten ist man erst, wenn man in **jeden** Streifen hineingekommen ist (spätester Eintritt).
- `t_exit = min(t_exit, t2)`: draußen ist man, sobald man **einen** Streifen verlässt (frühester Austritt).
- `t_enter > t_exit`: es gibt keine Zeit, in der der Strahl in allen Streifen gleichzeitig ist → Kasten verfehlt.
- `d == 0`: der Strahl bewegt sich auf dieser Achse nicht. Liegt der Ursprung außerhalb des Streifens, trifft er den Kasten nie, sonst ist diese Achse immer erfüllt.
- `t_enter` startet bei 0, `t_exit` bei unendlich: steht die Kamera im Kasten (bei uns der Normalfall), beginnt das Stück bei der Kamera.

Beispiel Startposition (Kamera (0, 1.7, 12), Blick (0, 0, −1), Szene von (−120, 0, −120) bis (120, ca. 16, 120)): x und y parallel und innerhalb, z ergibt [−108, 132] → Stück [0, 132], der Strahl verlässt die Szene an der hinteren Wand.

### Traversierung (`traverse`)

`traverse` bekommt einen Knoten und das Stück Strahl [tMin, tMax], das in diesem Knoten liegt, und gibt das nächste getroffene Dreieck in diesem Stück zurück (−1 = keins).

**Blatt:** alle Dreiecke des Blatts testen, das kleinste t gewinnt. Ein Treffer zählt nur, wenn `tMin ≤ t ≤ tMax`. Grund: Ein Dreieck, das über einer Teilungsebene liegt, ist in mehreren Blättern gespeichert. Würde ein Treffer akzeptiert, der in Wirklichkeit hinter dieser Zelle liegt, hört die Suche zu früh auf und ein näheres Dreieck in einer anderen Zelle wird übersehen. Die Toleranz `EPSYLON = 1e-4` fängt Rundungsfehler bei Treffern genau auf einer Zellgrenze ab (z. B. Boden bei y = 0, wo t als 11.99999 statt 12 herauskommen kann).

**Innerer Knoten:** Das nahe Kind ist das auf der Seite der Teilungsebene, auf der der Strahl startet (`origin_achse < split`; liegt der Ursprung genau auf der Ebene, entscheidet die Richtung). Dann wird berechnet, wann der Strahl die Teilungsebene kreuzt, `tSplit = (split − origin_achse) / d`, und es gibt vier Fälle:

| Fall | Bedingung | was passiert | ohne diesen Fall … |
|---|---|---|---|
| a | `d == 0` | parallel zur Ebene, nur nah | bei Ursprung genau auf der Ebene: `0 / 0 = NaN`, alle Vergleiche falsch, im Blatt wird nichts gefunden |
| b | `tSplit > tMax` oder `tSplit <= 0` | Ebene erst nach dem Stück bzw. hinter der Kamera, nur nah | Stück des nahen Kinds zu lang (Treffer aus fremden Zellen) bzw. bei `tSplit <= 0` würde Fall c greifen und nur die Seite **hinter** der Kamera durchsucht |
| c | `tSplit < tMin` | Ebene schon vor dem Stück gekreuzt, nur fern | Stück des fernen Kinds beginnt außerhalb des Knotens, nahes Kind mit rückwärts laufendem Stück |
| d | sonst | erst nah mit [tMin, tSplit], nur ohne Treffer dann fern mit [tSplit, tMax] | (Normalfall) |

Fall b muss vor Fall c geprüft werden. In Fall d liegt der eigentliche Gewinn des Baums: Alles im fernen Kind hat ein größeres t als alles im nahen, ein Treffer vorne ist also garantiert der nächste, und das ferne Kind wird gar nicht mehr besucht. Jeder Aufruf geht eine Ebene tiefer, die Rekursion endet in den Blättern.

### Einstieg (`raycastKdTree`)

`raycastKdTree` setzt `tHit` auf unendlich (traverse setzt es nur bei einem Treffer), testet den Strahl gegen den Kasten der Wurzel und startet `traverse` mit dem Stück [t_enter, t_exit]. Verfehlt der Strahl die ganze Szene (z. B. schräg in den Himmel), ist er sofort fertig. Mit [0, ∞] statt [t_enter, t_exit] wäre schon das Stück der Wurzel zu lang (wie Fall b).

### Einbindung in `main.cpp`

- **Enter** setzt in `WM_KEYDOWN` nur den Merker `g_castRay`. Bit 30 von `lParam` gibt an, ob die Taste vorher schon gedrückt war; damit wird bei gedrückter Taste (automatische Tastenwiederholung) nur einmal geschossen.
- **Hauptschleife:** wie bei `g_rebuildTree` wird dort geschossen, nach einem eventuellen Neuaufbau des Baums, also immer mit dem aktuellen Baum und der aktuellen Kamera. Pro Enter wird ein neues `Ray`-Objekt angelegt, damit starten seine Zähler bei 0.
- **Ergebnis:** `g_hitTriangle` = Nummer des getroffenen Dreiecks in der Dreiecksliste (−1 = kein Treffer). Die Nummer bleibt auch nach einem Neuaufbau des Baums gültig, weil sie sich auf die Liste bezieht, nicht auf den Baum.
- **Hervorhebung:** `drawTriangles` läuft mit einer Zählschleife über die Liste und zeichnet das Dreieck mit der Nummer `g_hitTriangle` gelb (1, 1, 0). Es bleibt gelb bis zum nächsten Enter; ein Schuss in den Himmel hebt die Hervorhebung auf.
- **Konsole:** pro Schuss eine Zeile mit Dreieck, Abstand, besuchten Knoten und getesteten Dreiecken.

### Zähler und Anzeige in der Szene

`Ray` zählt in `traverse` mit: `stats_nodesVisited` (jeder Aufruf von `traverse` = ein besuchter Knoten, ganz oben in der Funktion) und `stats_trianglesTested` (jeder Aufruf von `intersectTriangle` im Blatt, vor dem Test, damit auch Tests ohne Treffer zählen).

Unten links in der Szene zeigt `drawRayInfo` das Ergebnis des letzten Strahls in einer Box im Stil der Leiste (gemerkt in `g_lastRay`):

```
Strahl: Dreieck 9879, Abstand 11.40
43 Knoten besucht  |  57 von 10288 Dreiecken getestet (0.6 %)
```

Vor dem ersten Schuss steht dort „Strahl: Enter druecken“, bei einem Fehlschuss „Strahl: kein Treffer“. Wurde der Baum seit dem letzten Schuss über die Buttons neu gebaut, erscheint zusätzlich ein grauer Hinweis, dass die Zahlen noch vom alten Baum stammen.

![Treffer auf der Kugel](img/treffer.png)

*Abbildung 4: Strahl von der Startposition geradeaus (zum Fotografieren hineingezoomt). Das getroffene Dreieck 9879 ist gelb, unten links stehen Abstand 11.40, 43 besuchte Knoten und 57 von 10288 getesteten Dreiecken.*

## 8. Korrektheit

**Erste Prüfung (ein Strahl).** Von der Startposition (0, 1.7, 12) geradeaus (0, 0, −1) wurde Dreieck 9879 bei t = 11.40 getroffen. Das passt zur Rechnung von Hand: Der Strahl auf Höhe 1.7 trifft die Kugel (Mitte (0, 2.5, 0), Radius 1) dort, wo z² + (1.7 − 2.5)² = 1, also bei z = 0.6 → t = 12 − 0.6 = 11.4. Die Kugel-Dreiecke sind die letzten 2208 der Liste (Nummern 8080 bis 10287), Dreieck 9879 gehört also wirklich zur Kugel. Dieser Strahl liegt außerdem genau in der Ebene x = 0, an der die Wurzel geteilt wird; damit ist auch der Sonderfall „Ursprung genau auf der Teilungsebene“ durchlaufen.

## 9. Performance und Beobachtungen

**Erste Messung (ein Strahl, Standardwerte 5 / 20).** Der Strahl von der Startposition auf die Kugel besuchte 43 Knoten und testete 57 von 10288 Dreiecken (0.6 %). Ohne Baum (Brute Force) wären es immer alle 10288 Tests.

## 10. Build

Voraussetzungen: Windows, CMake ≥ 3.20 und MinGW (g++), z. B. die in CLion mitgelieferten Versionen. Weitere Bibliotheken sind nicht nötig.

- **CLion:** Projektordner öffnen, Toolchain *MinGW* wählen, Ziel `Scene3D` bauen und starten.
- **Kommandozeile:**

```
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build
build\Scene3D.exe
```

Beim Bauen wird `libwinpthread-1.dll` neben `Scene3D.exe` kopiert. Die .exe nur zusammen mit dieser DLL weitergeben. Die Zahlen in diesem Report stammen aus dem Release-Build mit dem MinGW 15.2 aus CLion 2026.3.
