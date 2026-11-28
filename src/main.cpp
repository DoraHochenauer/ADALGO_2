// Einfache 3D-Szene mit Win32 + OpenGL (ohne externe Bibliotheken).
//
// Steuerung:
//   Linksklick ins Fenster  -> Maus einfangen (Umsehen mit der Maus)
//   W A S D                 -> bewegen
//   Leertaste / Strg        -> hoch / runter
//   Shift                   -> schneller
//   Pfeiltasten             -> umsehen ohne Maus
//   Leiste oben (Buttons)   -> k-d Tree Parameter aendern (nur bei freier Maus klickbar)
//   Mausrad                 -> zoomen (Sichtfeld enger / weiter)
//   Enter                   -> Strahl in Blickrichtung schiessen (getroffenes Dreieck wird gelb)
//   Esc                     -> Maus freigeben (nochmal Esc: beenden)

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <GL/gl.h>
#include <GL/glu.h>

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>

#include "Geometry.h"
#include "Scene.h"
#include "KdTree.h"
#include "Ui.h"
#include "../Ray.h" // Ray.h liegt eine Ebene hoeher als main.cpp

#include <windowsx.h> // GET_X_LPARAM / GET_Y_LPARAM

#include <vector>

// ---------------------------------------------------------------------------
// Globaler Zustand
// ---------------------------------------------------------------------------
static HWND  g_hwnd    = nullptr;
static HDC   g_hdc     = nullptr;
static HGLRC g_glrc    = nullptr;
static bool  g_running = true;
static int   g_width   = 1280;
static int   g_height  = 720;
static bool  g_keys[256]     = {};
static bool  g_mouseCaptured = false;

static bool g_showWireframe = false;


static constexpr float PI = 3.14159265358979f;

// Zoom: Sichtfeld (vertikal, in Grad). Kleiner = naeher heran.
static float g_fov = 70.0f;
static constexpr float FOV_MIN = 15.0f;
static constexpr float FOV_MAX = 90.0f;

// ---------------------------------------------------------------------------
// k-d Tree Parameter + Leiste oben mit Buttons
// ---------------------------------------------------------------------------
static KdParams g_kdParams;            // Startwerte aus KdParams, aenderbar ueber die Buttons
static bool     g_rebuildTree = false; // per Button gesetzt -> Baum in der Hauptschleife neu bauen
static bool     g_castRay     = false; // per Enter gesetzt -> Strahl in der Hauptschleife schiessen
static int      g_hitTriangle = -1;    // Nummer des getroffenen Dreiecks (-1 = keins)

// Ergebnis des letzten Strahls, fuer die Anzeige unten links in der Szene.
struct RayInfo {
    bool  shot   = false; // schon mindestens einmal geschossen?
    bool  stale  = false; // Baum wurde seitdem neu gebaut -> Zahlen gelten fuer den alten Baum
    float t      = 0.0f;  // Abstand zum Treffer
    int   nodes  = 0;     // besuchte Knoten
    int   tested = 0;     // getestete Dreiecke
};
static RayInfo g_lastRay;

// Erlaubte Bereiche fuer die Parameter.
static constexpr int MIN_TRIANGLES_LO = 1;
static constexpr int MIN_TRIANGLES_HI = 1000;
static constexpr int MAX_DEPTH_LO     = 0;
static constexpr int MAX_DEPTH_HI     = 40;

static int clampInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Buttons der Leiste
enum ButtonId { BTN_MIN_TRIS_DEC, BTN_MIN_TRIS_INC, BTN_DEPTH_DEC, BTN_DEPTH_INC, BTN_WIREFRAME, BTN_COUNT };

static constexpr float BAR_HEIGHT = 36.0f; // Hoehe der Leiste in Pixeln
static UiRect g_buttons[BTN_COUNT];        // Positionen der Buttons (layoutToolbar)
static float  g_minTrisValueX = 0.0f;      // wo die Zahlen und Kennzahlen stehen
static float  g_depthValueX   = 0.0f;
static float  g_statsX        = 0.0f;
static float  g_mouseX = -1.0f, g_mouseY = -1.0f; // Mausposition (fuer Hover-Effekt)

// Fuehrt die Aktion eines Buttons aus.
static void onButton(int id) {
    //Button für Wireframe soll kein rebuild des trees auslösen
    if (id == BTN_WIREFRAME) {
        g_showWireframe = !g_showWireframe;
        return;
    }


    switch (id) {
    case BTN_MIN_TRIS_DEC: g_kdParams.minTriangles = clampInt(g_kdParams.minTriangles - 1, MIN_TRIANGLES_LO, MIN_TRIANGLES_HI); break;
    case BTN_MIN_TRIS_INC: g_kdParams.minTriangles = clampInt(g_kdParams.minTriangles + 1, MIN_TRIANGLES_LO, MIN_TRIANGLES_HI); break;
    case BTN_DEPTH_DEC:    g_kdParams.maxDepth     = clampInt(g_kdParams.maxDepth - 1, MAX_DEPTH_LO, MAX_DEPTH_HI); break;
    case BTN_DEPTH_INC:    g_kdParams.maxDepth     = clampInt(g_kdParams.maxDepth + 1, MAX_DEPTH_LO, MAX_DEPTH_HI); break;
    }
    g_rebuildTree = true;
}

// Klick in die Leiste: Button suchen und ausfuehren.
static void onToolbarClick(float x, float y) {
    for (int i = 0; i < BTN_COUNT; ++i) {
        if (g_buttons[i].contains(x, y)) {
            onButton(i);
            return;
        }
    }
}

// Kamera: Position + Blickwinkel. yaw = 0 schaut entlang -Z.
struct Camera {
    Vec3  pos   = {0.0f, 1.7f, 12.0f};
    float yaw   = 0.0f; // links/rechts (Radiant)
    float pitch = 0.0f; // hoch/runter (Radiant)

    Vec3 lookDir() const {
        return {std::cos(pitch) * std::sin(yaw), std::sin(pitch), -std::cos(pitch) * std::cos(yaw)};
    }
    Vec3 forwardFlat() const { return {std::sin(yaw), 0.0f, -std::cos(yaw)}; }
    Vec3 rightFlat() const { return {std::cos(yaw), 0.0f, std::sin(yaw)}; }
};

static Camera g_cam;

// ---------------------------------------------------------------------------
// Maus einfangen / freigeben
// ---------------------------------------------------------------------------
static POINT windowCenterOnScreen() {
    RECT rc;
    GetClientRect(g_hwnd, &rc);
    POINT p = {(rc.right - rc.left) / 2, (rc.bottom - rc.top) / 2};
    ClientToScreen(g_hwnd, &p);
    return p;
}

static void setMouseCaptured(bool captured) {
    if (captured == g_mouseCaptured) return;
    g_mouseCaptured = captured;
    if (captured) {
        RECT rc;
        GetClientRect(g_hwnd, &rc);
        POINT tl = {rc.left, rc.top}, br = {rc.right, rc.bottom};
        ClientToScreen(g_hwnd, &tl);
        ClientToScreen(g_hwnd, &br);
        RECT clip = {tl.x, tl.y, br.x, br.y};
        ClipCursor(&clip);
        ShowCursor(FALSE);
        POINT c = windowCenterOnScreen();
        SetCursorPos(c.x, c.y);
    } else {
        ClipCursor(nullptr);
        ShowCursor(TRUE);
    }
}

// ---------------------------------------------------------------------------
// Fenster-Nachrichten
// ---------------------------------------------------------------------------
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CLOSE:
        g_running = false;
        return 0;
    case WM_SIZE:
        g_width  = LOWORD(lp);
        g_height = HIWORD(lp) > 0 ? HIWORD(lp) : 1;
        if (g_mouseCaptured) { // Clip-Bereich an neue Groesse anpassen
            setMouseCaptured(false);
            setMouseCaptured(true);
        }
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) {
            if (g_mouseCaptured) setMouseCaptured(false);
            else g_running = false;
        }
        if (wp == VK_RETURN && !(lp & (1 << 30))) { // Enter: Strahl schiessen (nicht bei Tastenwiederholung)
            g_castRay = true;
        }
        if (wp < 256) g_keys[wp] = true;
        return 0;
    case WM_KEYUP:
        if (wp < 256) g_keys[wp] = false;
        return 0;
    case WM_LBUTTONDOWN:
        // Klick in die Leiste oben bedient die Buttons und faengt die Maus nicht ein
        if (!g_mouseCaptured && GET_Y_LPARAM(lp) < BAR_HEIGHT) {
            onToolbarClick(static_cast<float>(GET_X_LPARAM(lp)), static_cast<float>(GET_Y_LPARAM(lp)));
            return 0;
        }
        setMouseCaptured(true);
        return 0;
    case WM_MOUSEMOVE:
        g_mouseX = static_cast<float>(GET_X_LPARAM(lp));
        g_mouseY = static_cast<float>(GET_Y_LPARAM(lp));
        return 0;
    case WM_MOUSEWHEEL: {
        // ein Raster am Mausrad (120) = 5 Grad Sichtfeld; nach vorne drehen = hineinzoomen
        float steps = GET_WHEEL_DELTA_WPARAM(wp) / static_cast<float>(WHEEL_DELTA);
        g_fov -= steps * 5.0f;
        if (g_fov < FOV_MIN) g_fov = FOV_MIN;
        if (g_fov > FOV_MAX) g_fov = FOV_MAX;
        return 0;
    }
    case WM_KILLFOCUS:
        setMouseCaptured(false);
        for (bool& k : g_keys) k = false;
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

static bool createWindowAndGL() {
    HINSTANCE inst = GetModuleHandleA(nullptr);

    WNDCLASSA wc     = {};
    wc.style         = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = inst;
    wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = "Scene3DWindow";
    if (!RegisterClassA(&wc)) return false;

    RECT r = {0, 0, g_width, g_height};
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    g_hwnd = CreateWindowA(wc.lpszClassName, "3D Szene", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                           CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
                           nullptr, nullptr, inst, nullptr);
    if (!g_hwnd) return false;

    g_hdc = GetDC(g_hwnd);

    PIXELFORMATDESCRIPTOR pfd = {};
    pfd.nSize      = sizeof(pfd);
    pfd.nVersion   = 1;
    pfd.dwFlags    = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    pfd.iLayerType = PFD_MAIN_PLANE;

    int fmt = ChoosePixelFormat(g_hdc, &pfd);
    if (!fmt || !SetPixelFormat(g_hdc, fmt, &pfd)) return false;

    g_glrc = wglCreateContext(g_hdc);
    if (!g_glrc || !wglMakeCurrent(g_hdc, g_glrc)) return false;

    // VSync einschalten, falls der Treiber es anbietet.
    using SwapIntervalFn = BOOL(WINAPI*)(int);
    auto swapInterval = reinterpret_cast<SwapIntervalFn>(wglGetProcAddress("wglSwapIntervalEXT"));
    if (swapInterval) swapInterval(1);

    return true;
}

// ---------------------------------------------------------------------------
// Zeichnen
// ---------------------------------------------------------------------------

static void triangle(Vec3 a, Vec3 b, Vec3 c) {
    Vec3 n = normalize(cross(b - a, c - a));
    glNormal3f(n.x, n.y, n.z);
    glVertex3f(a.x, a.y, a.z);
    glVertex3f(b.x, b.y, b.z);
    glVertex3f(c.x, c.y, c.z);
}

// Szene als Dreiecksliste (Grundlage fuer k-d Tree und Ray Casting).
static std::vector<Triangle> g_triangles;

// k-d Tree ueber g_triangles (Wurzel) und seine Kennzahlen.
static std::unique_ptr<KdNode> g_kdRoot;
static KdStats g_kdStats;
static float   g_kdBuildMs = 0.0f;

// Baut den k-d Tree mit den aktuellen Parametern (neu) und gibt die Kennzahlen in der Konsole aus.
static void rebuildKdTree() {
    auto start  = std::chrono::steady_clock::now();
    g_kdRoot    = buildKdTree(g_triangles, g_kdParams);
    g_kdBuildMs = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count();
    g_kdStats   = computeStats(*g_kdRoot);
    std::printf("k-d Tree (min. Dreiecke %d, max. Tiefe %d): %.2f ms, %d Knoten, %d Blaetter (%d leer), Tiefe %d,\n"
                "          %d Dreiecke in Blaettern (%.2f pro Dreieck), max. %d in einem Blatt\n",
                g_kdParams.minTriangles, g_kdParams.maxDepth, g_kdBuildMs, g_kdStats.nodes, g_kdStats.leaves,
                g_kdStats.emptyLeaves, g_kdStats.maxDepth, g_kdStats.triangleRefs,
                static_cast<double>(g_kdStats.triangleRefs) / g_triangles.size(), g_kdStats.maxInLeaf);
    std::fflush(stdout);
}

// Ordnet die Elemente der Leiste von links nach rechts an (einmal nach uiInit).
//   min. Dreiecke [-] 5 [+]  |  max. Tiefe [-] 20 [+]  |  Kennzahlen
static void layoutToolbar() {
    const float pad      = 10.0f;                 // Abstand zwischen Elementen
    const float group    = 28.0f;                 // Abstand zwischen den Gruppen
    const float btnW     = 28.0f, btnH = 24.0f;
    const float btnY     = (BAR_HEIGHT - btnH) * 0.5f;
    const float valueW   = uiTextWidth("0000");   // Platz fuer die Zahl (bis 4 Stellen)

    float x = pad;
    x += uiTextWidth("min. Dreiecke") + pad;
    g_buttons[BTN_MIN_TRIS_DEC] = {x, btnY, btnW, btnH};  x += btnW + pad;
    g_minTrisValueX = x;                                  x += valueW + pad;
    g_buttons[BTN_MIN_TRIS_INC] = {x, btnY, btnW, btnH};  x += btnW + group;

    x += uiTextWidth("max. Tiefe") + pad;
    g_buttons[BTN_DEPTH_DEC] = {x, btnY, btnW, btnH};     x += btnW + pad;
    g_depthValueX = x;                                    x += valueW + pad;
    g_buttons[BTN_DEPTH_INC] = {x, btnY, btnW, btnH};     x += btnW + group;

    const float wireW = uiTextWidth("Drahtgitter: aus") + 2 * pad;
    g_buttons[BTN_WIREFRAME] = {x, btnY, wireW, btnH};  x += wireW + group;

    g_statsX = x;
}

// Zeichnet die Leiste oben mit Buttons, aktuellen Werten und Kennzahlen.
static void drawToolbar() {
    const Vec3  barColor  = {0.97f, 0.97f, 0.97f};
    const Vec3  lineColor = {0.70f, 0.70f, 0.72f};
    const Vec3  textColor = {0.10f, 0.10f, 0.10f};
    const float textY     = (BAR_HEIGHT - uiTextHeight()) * 0.5f;
    const float pad       = 10.0f;
    const float valueW    = uiTextWidth("0000");

    uiBegin(g_width, g_height);

    uiFillRect({0.0f, 0.0f, static_cast<float>(g_width), BAR_HEIGHT}, barColor);
    uiFillRect({0.0f, BAR_HEIGHT - 1.0f, static_cast<float>(g_width), 1.0f}, lineColor); // Linie unten

    // Beschriftungen
    uiText(pad, textY, "min. Dreiecke", textColor);
    uiText(g_buttons[BTN_DEPTH_DEC].x - pad - uiTextWidth("max. Tiefe"), textY, "max. Tiefe", textColor);

    // aktuelle Werte, mittig zwischen [-] und [+]
    char buf[160];
    std::snprintf(buf, sizeof(buf), "%d", g_kdParams.minTriangles);
    uiText(g_minTrisValueX + (valueW - uiTextWidth(buf)) * 0.5f, textY, buf, textColor);
    std::snprintf(buf, sizeof(buf), "%d", g_kdParams.maxDepth);
    uiText(g_depthValueX + (valueW - uiTextWidth(buf)) * 0.5f, textY, buf, textColor);

    // Buttons (bei freier Maus heben sie sich ab, wenn der Zeiger darueber ist)
    static const char* labels[BTN_COUNT] = {"-", "+", "-", "+", ""};
    for (int i = 0; i < BTN_COUNT; ++i) {
        const char* label = labels[i];
        if (i == BTN_WIREFRAME) label = g_showWireframe ? "Drahtgitter: an" : "Drahtgitter: aus";
        bool hover = !g_mouseCaptured && g_buttons[i].contains(g_mouseX, g_mouseY);
        uiButton(g_buttons[i], label, hover);
    }



    // Kennzahlen des aktuellen Baums
    std::snprintf(buf, sizeof(buf), "%d Knoten  |  %d Blaetter  |  Tiefe %d  |  max. %d pro Blatt  |  %.1f ms",
                  g_kdStats.nodes, g_kdStats.leaves, g_kdStats.maxDepth, g_kdStats.maxInLeaf, g_kdBuildMs);
    uiText(g_statsX, textY, buf, textColor);

    uiEnd();
}

// Zeichnet unten links eine Box mit dem Ergebnis des letzten Strahls (Enter).
static void drawRayInfo() {
    const Vec3  boxColor  = {0.97f, 0.97f, 0.97f};
    const Vec3  lineColor = {0.70f, 0.70f, 0.72f};
    const Vec3  textColor = {0.10f, 0.10f, 0.10f};
    const Vec3  hintColor = {0.45f, 0.45f, 0.50f};
    const float pad       = 10.0f;
    const float lineH     = uiTextHeight() + 2.0f;

    // Inhalt: bis zu 3 Zeilen, je nach Zustand
    char lines[3][160];
    int  count = 0;
    if (!g_lastRay.shot) {
        std::snprintf(lines[count++], sizeof(lines[0]), "Strahl: Enter druecken");
    } else {
        if (g_hitTriangle < 0)
            std::snprintf(lines[count++], sizeof(lines[0]), "Strahl: kein Treffer");
        else
            std::snprintf(lines[count++], sizeof(lines[0]), "Strahl: Dreieck %d, Abstand %.2f",
                          g_hitTriangle, g_lastRay.t);

        const double percent = 100.0 * g_lastRay.tested / g_triangles.size();
        std::snprintf(lines[count++], sizeof(lines[0]),
                      "%d Knoten besucht  |  %d von %zu Dreiecken getestet (%.1f %%)",
                      g_lastRay.nodes, g_lastRay.tested, g_triangles.size(), percent);

        if (g_lastRay.stale)
            std::snprintf(lines[count++], sizeof(lines[0]), "(Baum wurde neu gebaut, Enter fuer neue Zahlen)");
    }

    // Box so breit wie die laengste Zeile
    float textW = 0.0f;
    for (int i = 0; i < count; ++i) {
        const float w = uiTextWidth(lines[i]);
        if (w > textW) textW = w;
    }
    const float  boxH = count * lineH + 2.0f * pad - 2.0f;
    const UiRect box  = {pad, g_height - pad - boxH, textW + 2.0f * pad, boxH};

    uiBegin(g_width, g_height);
    uiFillRect(box, boxColor);
    uiOutlineRect(box, lineColor);
    for (int i = 0; i < count; ++i) {
        const bool hint = !g_lastRay.shot || (g_lastRay.stale && i == count - 1); // Hinweise grau
        uiText(box.x + pad, box.y + pad + i * lineH, lines[i], hint ? hintColor : textColor);
    }
    uiEnd();
}

// Zeichnet oben rechts (unter der Leiste) eine kleine Box mit der Steuerung.
static void drawControlsHelp() {
    const Vec3  boxColor  = {0.97f, 0.97f, 0.97f};
    const Vec3  lineColor = {0.70f, 0.70f, 0.72f};
    const Vec3  keyColor  = {0.10f, 0.10f, 0.10f};
    const Vec3  descColor = {0.40f, 0.40f, 0.45f};
    const float pad       = 8.0f;
    const float gap       = 12.0f;                       // Abstand Taste -> Beschreibung
    const float lineH     = uiTextHeight(UI_SMALL) + 1.0f;

    // links die Taste, rechts was sie macht (nur einfache Zeichen, keine Umlaute)
    static const char* rows[][2] = {
        {"Linksklick",       "Maus einfangen"},
        {"Maus / Pfeile",    "umsehen"},
        {"W A S D",          "bewegen"},
        {"Leertaste / Strg", "hoch / runter"},
        {"Shift",            "schneller"},
        {"Mausrad",          "zoomen"},
        {"Enter",            "Strahl schiessen"},
        {"Esc",              "Maus freigeben / beenden"},
        {"Leiste oben",      "nur bei freier Maus"},
    };
    const int count = static_cast<int>(sizeof(rows) / sizeof(rows[0]));

    // Spaltenbreiten aus dem laengsten Eintrag
    float keyW = 0.0f, descW = 0.0f;
    for (int i = 0; i < count; ++i) {
        const float kw = uiTextWidth(rows[i][0], UI_SMALL);
        const float dw = uiTextWidth(rows[i][1], UI_SMALL);
        if (kw > keyW)  keyW  = kw;
        if (dw > descW) descW = dw;
    }
    const float  boxW = pad + keyW + gap + descW + pad;
    const float  boxH = pad + count * lineH + pad - 1.0f;
    const UiRect box  = {g_width - 10.0f - boxW, BAR_HEIGHT + 10.0f, boxW, boxH};

    uiBegin(g_width, g_height);
    uiFillRect(box, boxColor);
    uiOutlineRect(box, lineColor);
    for (int i = 0; i < count; ++i) {
        const float y = box.y + pad + i * lineH;
        uiText(box.x + pad, y, rows[i][0], keyColor, UI_SMALL);
        uiText(box.x + pad + keyW + gap, y, rows[i][1], descColor, UI_SMALL);
    }
    uiEnd();
}


// Zeichnet alle Dreiecke der Liste mit ihrer eigenen Farbe.
static void drawTriangles(const std::vector<Triangle>& triangles) {
    glBegin(GL_TRIANGLES);
    for (int i = 0; i < static_cast<int>(triangles.size()); ++i) {
        const Triangle& t = triangles[i];
        if (i == g_hitTriangle) glColor3f(1.0f, 1.0f, 0.0f); // vom Strahl getroffen: Gelb
        else                    glColor3f(t.color.x, t.color.y, t.color.z);
        triangle(t.a, t.b, t.c);
    }
    glEnd();
}

// Malt die 12 Kanten eines Kastens.
static void drawBoxEdges(const AABB& b) {
    const Vec3 mn = b.min, mx = b.max;

    // die 8 Ecken: 0-3 unten rundherum, 4-7 oben rundherum (gleiche Reihenfolge)
    const Vec3 c[8] = {
        {mn.x, mn.y, mn.z}, {mx.x, mn.y, mn.z}, {mx.x, mn.y, mx.z}, {mn.x, mn.y, mx.z}, // unten
        {mn.x, mx.y, mn.z}, {mx.x, mx.y, mn.z}, {mx.x, mx.y, mx.z}, {mn.x, mx.y, mx.z}, // oben
    };


    // jede Kante = zwei Ecken-Nummern
    const int edges[12][2] = {
        {0, 1}, {1, 2}, {2, 3}, {3, 0},   // unten rundherum
        {4, 5}, {5, 6}, {6, 7}, {7, 4},   // oben rundherum
        {0, 4}, {1, 5}, {2, 6}, {3, 7},   // senkrecht
    };

    glBegin(GL_LINES);                    // je 2 Punkte = 1 Linie
    for (const auto& e : edges) {
        const Vec3& p = c[e[0]];
        const Vec3& q = c[e[1]];
        glVertex3f(p.x, p.y, p.z);
        glVertex3f(q.x, q.y, q.z);
    }
    glEnd();
}


// Geht rekursiv durch den Baum und malt den Kasten jedes Blatts.
// Blätter reichen, füllen den Raum aus
static void drawLeafBoxes(const KdNode& node) {
    if (node.isLeaf()) {
        drawBoxEdges(node.box);
        return;
    }
    drawLeafBoxes(*node.left);
    drawLeafBoxes(*node.right);
}

// Zeichnet die Kanten aller Blatt-Zellen des k-d Trees in Blau.
static void drawKdWireframe(const KdNode& root) {
    glPushAttrib(GL_ENABLE_BIT | GL_LINE_BIT | GL_CURRENT_BIT); // aktuelle Einstellungen merken
    glDisable(GL_LIGHTING);           // ohne Licht: Linie hat genau die Farbe von glColor
    glColor3f(0.0f, 0.0f, 1.0f);      // Blau
    glLineWidth(1.0f);

    drawLeafBoxes(root);

    glPopAttrib();                    // Einstellungen wieder zurueck (Licht wieder an usw.)
}



// Deterministischer Pseudo-Zufall, damit die Szene jedes Mal gleich aussieht.
static float hash01(int i, int j, int salt) {
    uint32_t h = static_cast<uint32_t>(i) * 73856093u ^ static_cast<uint32_t>(j) * 19349663u ^
                 static_cast<uint32_t>(salt) * 83492791u;
    h ^= h << 13; h ^= h >> 17; h ^= h << 5;
    return (h % 10000) / 10000.0f;
}

// Baut die Szene als Dreiecksliste auf (Grundlage fuer Zeichnen, k-d Tree und Ray Casting):
// Boden, "Stadt" aus Quadern, vier Pyramiden, Sockel und Kugel in der Mitte.
// Alles steht fest (keine Bewegung), weil der k-d Tree nur fuer unbewegte Geometrie gilt.
static void buildSceneTriangles(std::vector<Triangle>& triangles) {
    triangles.clear();

    addGround(triangles);

    // "Stadt" aus Quadern rund um die Mitte.
    for (int i = -5; i <= 5; ++i) {
        for (int j = -5; j <= 5; ++j) {
            if (std::abs(i) < 2 && std::abs(j) < 2) continue; // Platz in der Mitte frei lassen
            if (hash01(i, j, 1) < 0.3f) continue;             // ein paar Luecken
            float h = 2.0f + hash01(i, j, 2) * 14.0f;
            float w = 3.0f + hash01(i, j, 3) * 3.0f;
            Vec3  color = {0.45f + hash01(i, j, 4) * 0.4f,
                           0.45f + hash01(i, j, 5) * 0.4f,
                           0.50f + hash01(i, j, 6) * 0.4f};
            addBox(triangles, i * 10.0f, 0.0f, j * 10.0f, w, h, w, color);
        }
    }

    // Pyramiden am Platz
    const Vec3 sand = {0.85f, 0.70f, 0.35f};
    addPyramid(triangles, -8.0f, -8.0f, 2.0f, 4.0f, sand);
    addPyramid(triangles, 8.0f, -8.0f, 2.0f, 4.0f, sand);
    addPyramid(triangles, -8.0f, 8.0f, 2.0f, 4.0f, sand);
    addPyramid(triangles, 8.0f, 8.0f, 2.0f, 4.0f, sand);

    // Sockel + Kugel in der Mitte (Kugel schwebt fest: Mitte auf 2.5 Hoehe, Radius 1 -> 1.5 bis 3.5)
    // 48 x 24 -> 48 * (2 * 24 - 2) = 2208 kleine Dreiecke
    addBox(triangles, 0.0f, 0.0f, 0.0f, 3.0f, 0.5f, 3.0f, {0.6f, 0.6f, 0.65f});
    addSphere(triangles, {0.0f, 2.5f, 0.0f}, 1.0f, 48, 24, {0.9f, 0.25f, 0.2f});
}

static void setupGL() {
    const float sky[] = {0.55f, 0.75f, 0.95f, 1.0f};
    glClearColor(sky[0], sky[1], sky[2], sky[3]);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glEnable(GL_NORMALIZE); // Normalen bleiben trotz glScalef korrekt
    glShadeModel(GL_SMOOTH);

    // Beleuchtung: eine gerichtete "Sonne" + Umgebungslicht
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    const float ambient[] = {0.35f, 0.35f, 0.40f, 1.0f};
    const float diffuse[] = {0.85f, 0.80f, 0.70f, 1.0f};
    glLightfv(GL_LIGHT0, GL_AMBIENT, ambient);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, diffuse);

    // glColor bestimmt die Materialfarbe
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT, GL_AMBIENT_AND_DIFFUSE);

    // Nebel blendet die Ferne in den Himmel ueber
    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE, GL_LINEAR);
    glFogfv(GL_FOG_COLOR, sky);
    glFogf(GL_FOG_START, 30.0f);
    glFogf(GL_FOG_END, 110.0f);
}

// X in der Bildmitte = da, wohin die Kamera (und damit die Maus) zeigt.
static void drawCrosshair() {
    if (!g_mouseCaptured) return; // ohne eingefangene Maus sieht man den normalen Mauszeiger

    glPushAttrib(GL_ENABLE_BIT | GL_LINE_BIT | GL_CURRENT_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_FOG);
    glDisable(GL_CULL_FACE);

    // 2D-Ansicht in Pixeln: (0,0) oben links, (Breite, Hoehe) unten rechts
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, g_width, g_height, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    const float cx = g_width * 0.5f;
    const float cy = g_height * 0.5f;
    const float s  = 8.0f; // halbe Groesse des X in Pixeln

    auto drawX = [&]() {
        glBegin(GL_LINES);
        glVertex2f(cx - s, cy - s); glVertex2f(cx + s, cy + s);
        glVertex2f(cx - s, cy + s); glVertex2f(cx + s, cy - s);
        glEnd();
    };

    // erst dunkler Rand, dann helles X darueber -> auf hellem und dunklem Hintergrund sichtbar
    glLineWidth(4.0f);
    glColor3f(0.0f, 0.0f, 0.0f);
    drawX();
    glLineWidth(2.0f);
    glColor3f(1.0f, 1.0f, 1.0f);
    drawX();

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopAttrib();
}

static void render(float time) {
    glViewport(0, 0, g_width, g_height);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(g_fov, static_cast<double>(g_width) / g_height, 0.1, 500.0);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    Vec3 eye    = g_cam.pos;
    Vec3 target = eye + g_cam.lookDir();
    gluLookAt(eye.x, eye.y, eye.z, target.x, target.y, target.z, 0.0, 1.0, 0.0);

    // Lichtposition NACH der Kamera setzen -> liegt fest in der Welt.
    const float sunDir[] = {0.4f, 1.0f, 0.3f, 0.0f}; // w = 0 -> gerichtetes Licht
    glLightfv(GL_LIGHT0, GL_POSITION, sunDir);

    // Szene aus der Dreiecksliste (buildSceneTriangles)
    drawTriangles(g_triangles);
    if (g_showWireframe) drawKdWireframe(*g_kdRoot);
    drawCrosshair();
    drawToolbar();
    drawRayInfo();
    drawControlsHelp();

    SwapBuffers(g_hdc);


}

// ---------------------------------------------------------------------------
// Eingabe -> Kamera
// ---------------------------------------------------------------------------
static void updateCamera(float dt) {
    const float mouseSensitivity = 0.0025f; // Radiant pro Pixel
    const float turnSpeed        = 1.8f;    // Radiant pro Sekunde (Pfeiltasten)

    if (g_mouseCaptured && GetForegroundWindow() == g_hwnd) {
        POINT c = windowCenterOnScreen();
        POINT p;
        GetCursorPos(&p);
        g_cam.yaw   += (p.x - c.x) * mouseSensitivity;
        g_cam.pitch -= (p.y - c.y) * mouseSensitivity;
        SetCursorPos(c.x, c.y);
    }

    if (g_keys[VK_LEFT])  g_cam.yaw   -= turnSpeed * dt;
    if (g_keys[VK_RIGHT]) g_cam.yaw   += turnSpeed * dt;
    if (g_keys[VK_UP])    g_cam.pitch += turnSpeed * dt;
    if (g_keys[VK_DOWN])  g_cam.pitch -= turnSpeed * dt;

    const float maxPitch = 89.0f * PI / 180.0f;
    if (g_cam.pitch > maxPitch)  g_cam.pitch = maxPitch;
    if (g_cam.pitch < -maxPitch) g_cam.pitch = -maxPitch;

    float speed = g_keys[VK_SHIFT] ? 18.0f : 6.0f;
    Vec3  move  = {0, 0, 0};
    if (g_keys['W'])        move = move + g_cam.forwardFlat();
    if (g_keys['S'])        move = move - g_cam.forwardFlat();
    if (g_keys['D'])        move = move + g_cam.rightFlat();
    if (g_keys['A'])        move = move - g_cam.rightFlat();
    if (g_keys[VK_SPACE])   move.y += 1.0f;
    if (g_keys[VK_CONTROL]) move.y -= 1.0f;

    g_cam.pos = g_cam.pos + normalize(move) * (speed * dt);
    if (g_cam.pos.y < 0.5f) g_cam.pos.y = 0.5f; // nicht unter den Boden
}

// ---------------------------------------------------------------------------
// Hauptprogramm
// ---------------------------------------------------------------------------
int main() {
    std::printf("3D Szene\n"
                "  Linksklick   Maus einfangen\n"
                "  WASD         bewegen\n"
                "  Leertaste    hoch\n"
                "  Strg         runter\n"
                "  Shift        schneller\n"
                "  Pfeiltasten  umsehen\n"
                "  Mausrad      zoomen\n"
                "  Enter        Strahl schiessen\n"
                "  Esc          Maus freigeben / beenden\n");

    if (!createWindowAndGL()) {
        MessageBoxA(nullptr, "Fenster oder OpenGL-Kontext konnte nicht erstellt werden.", "Fehler",
                    MB_ICONERROR);
        return 1;
    }
    std::printf("OpenGL: %s (%s)\n", reinterpret_cast<const char*>(glGetString(GL_VERSION)),
                reinterpret_cast<const char*>(glGetString(GL_RENDERER)));

    setupGL();

    buildSceneTriangles(g_triangles);
    std::printf("Dreiecke in der Liste: %zu\n", g_triangles.size());

    // k-d Tree bauen und Kennzahlen ausgeben
    rebuildKdTree();

    // Schrift und Leiste oben vorbereiten
    if (!uiInit(g_hdc)) {
        MessageBoxA(nullptr, "Schrift fuer die Leiste konnte nicht erstellt werden.", "Fehler", MB_ICONERROR);
        return 1;
    }
    layoutToolbar();

    using Clock     = std::chrono::steady_clock;
    auto start      = Clock::now();
    auto last       = start;
    auto fpsTimer   = start;
    int  frameCount = 0;

    while (g_running) {
        MSG msg;
        while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        if (!g_running) break;

        auto  now = Clock::now();
        float dt  = std::chrono::duration<float>(now - last).count();
        last      = now;
        if (dt > 0.1f) dt = 0.1f; // grosse Spruenge vermeiden (z.B. beim Fenster ziehen)

        if (g_rebuildTree) { // Parameter wurden ueber einen Button geaendert
            g_rebuildTree = false;
            rebuildKdTree();
            g_lastRay.stale = g_lastRay.shot; // angezeigte Strahl-Zahlen stammen vom alten Baum
        }

        if (g_castRay) { // Enter wurde gedrueckt
            g_castRay = false;
            Ray   ray(g_cam.pos, g_cam.lookDir()); // neuer Strahl -> Zaehler starten bei 0
            float t;
            g_hitTriangle = ray.raycastKdTree(*g_kdRoot, g_triangles, t);
            g_lastRay = {true, false, t, ray.stats_nodesVisited, ray.stats_trianglesTested}; // fuer die Anzeige

            if (g_hitTriangle < 0) std::printf("Strahl: kein Treffer");
            else                   std::printf("Strahl: Dreieck %d, Abstand %.2f", g_hitTriangle, t);
            std::printf(" | %d Knoten besucht, %d von %zu Dreiecken getestet\n",
                        ray.stats_nodesVisited, ray.stats_trianglesTested, g_triangles.size());
            std::fflush(stdout);
        }

        updateCamera(dt);
        render(std::chrono::duration<float>(now - start).count());

        // FPS im Fenstertitel anzeigen
        ++frameCount;
        if (std::chrono::duration<float>(now - fpsTimer).count() >= 1.0f) {
            char title[160];
            std::snprintf(title, sizeof(title), "3D Szene  |  %d FPS  |  Pos (%.1f, %.1f, %.1f)%s",
                          frameCount, g_cam.pos.x, g_cam.pos.y, g_cam.pos.z,
                          g_mouseCaptured ? "" : "  |  Klick ins Fenster zum Umsehen");
            SetWindowTextA(g_hwnd, title);
            frameCount = 0;
            fpsTimer   = now;
        }
    }

    setMouseCaptured(false);
    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(g_glrc);
    ReleaseDC(g_hwnd, g_hdc);
    DestroyWindow(g_hwnd);
    return 0;
}
