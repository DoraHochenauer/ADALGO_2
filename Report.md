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
| `src/Geometry.h` | `Vec3` und Vektor-Rechenfunktionen (`+`, `-`, `*`, `cross`, `normalize`), `Triangle` (drei Eckpunkte + Farbe), `AABB` (Kasten: kleinste und größte Ecke) |
| `src/Ui.h/.cpp` | einfache Bedienelemente über der Szene: Text (Windows-Schrift über `wglUseFontBitmaps`), Rechtecke, Buttons |
| `src/KdTree.h/.cpp` | `KdNode`: Knoten des k-d Trees (Kasten, Achse, Teilungswert, Kinder, Dreiecks-Nummern im Blatt); `computeBox`: Kasten um eine Menge von Dreiecken |
| `src/Scene.h/.cpp` | Bausteine für die Dreiecksliste: `addBox` (Quader, 12 Dreiecke), `addPyramid` (4 Dreiecke), `addGround` (Boden, 2 Dreiecke pro Kachel) |

`Vec3` stand ursprünglich in `main.cpp`. Wir haben es in einen eigenen Header verschoben, damit auch Szene, k-d Tree und Ray Casting es benutzen können. Die Funktionen sind dort `inline` statt `static`, damit sie in mehreren Übersetzungseinheiten verwendet werden dürfen.

**TODO:** Tabelle ergänzen, sobald Drahtgitter und Ray Casting dazukommen.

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
| Buttons in der Leiste oben | k-d Tree Parameter ändern (siehe Abschnitt 5) |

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

**Ganze Szene.** `buildSceneTriangles` baut beim Start dieselbe Szene wie vorher `drawScene` als Liste auf, mit denselben Pseudo-Zufallswerten. Gezeichnet wird danach nur noch die Liste, damit man genau das sieht, was auch im k-d Tree landet. Beides gleichzeitig zu zeichnen geht nicht: identische Flächen an derselben Stelle flackern (Z-Fighting). Die alten Zeichenfunktionen (`drawScene`, `drawBox`, `drawPyramid`, `drawGround`) wurden dadurch nicht mehr aufgerufen und deshalb entfernt. Der Würfel in der Mitte rotierte ursprünglich; da ein k-d Tree nur für unbewegte Geometrie gilt (sonst müsste er jedes Frame neu gebaut werden), steht er jetzt fest auf 1.75 bis 3.25 Höhe.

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
min. Dreiecke [-] 5 [+]   max. Tiefe [-] 20 [+]   3171 Knoten | 1586 Blaetter | Tiefe 15 | max. 50 pro Blatt | 9.7 ms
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

**TODO:**
- im Fenster prüfen (Drahtgitter)

## 6. Drahtgitter-Darstellung

**TODO:** Button „Drahtgitter ein/aus“ in der Leiste oben, Linien in Blau (0, 0, 1), was genau gezeichnet wird (Blätter / alle Knoten).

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
