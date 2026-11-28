# Assignment 2 – k-d Tree & Collision Detection

Verena Hochmayer, Doris Hochenauer

3D-Szene in C++ mit Win32 und OpenGL: k-d Tree über alle Dreiecke, Drahtgitter der k-d Zellen und Ray Casting in Blickrichtung, das das erste getroffene Dreieck gelb markiert.

## Voraussetzungen

- Windows
- CMake ≥ 3.20 und MinGW (g++), z. B. die in CLion mitgelieferten Versionen
- keine weiteren Bibliotheken nötig (OpenGL und GLU sind bei Windows/MinGW dabei)

## Bauen

**In CLion:** Projektordner öffnen, Toolchain *MinGW* wählen, Ziel `Scene3D` bauen und starten.

**Über die Kommandozeile** (MinGW `bin` muss im `PATH` sein):

```
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build
build\Scene3D.exe
```

Beim Bauen wird `libwinpthread-1.dll` neben `Scene3D.exe` kopiert. Die .exe nur zusammen mit dieser DLL weitergeben.

## Steuerung

| Eingabe | Aktion |
|---|---|
| Linksklick | Maus einfangen |
| Maus / Pfeiltasten | umsehen |
| W A S D | bewegen |
| Leertaste / Strg | hoch / runter |
| Shift | schneller |
| Mausrad | zoomen |
| Enter | Strahl schießen, Treffer wird gelb |
| Esc | Maus freigeben / beenden |
| Leiste oben (bei freier Maus) | Abbruchwerte des k-d Trees ändern, Drahtgitter ein/aus |
