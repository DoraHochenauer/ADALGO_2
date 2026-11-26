// Einfache 3D-Szene mit Win32 + OpenGL (ohne externe Bibliotheken).
//
// Steuerung:
//   Linksklick ins Fenster  -> Maus einfangen (Umsehen mit der Maus)
//   W A S D                 -> bewegen
//   Leertaste / Strg        -> hoch / runter
//   Shift                   -> schneller
//   Pfeiltasten             -> umsehen ohne Maus
//   Mausrad                 -> zoomen (Sichtfeld enger / weiter)
//   Esc                   -> Maus freigeben (nochmal Esc: beenden)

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

static constexpr float PI = 3.14159265358979f;

// Zoom: Sichtfeld (vertikal, in Grad). Kleiner = naeher heran.
static float g_fov = 70.0f;
static constexpr float FOV_MIN = 15.0f;
static constexpr float FOV_MAX = 90.0f;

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
        if (wp < 256) g_keys[wp] = true;
        return 0;
    case WM_KEYUP:
        if (wp < 256) g_keys[wp] = false;
        return 0;
    case WM_LBUTTONDOWN:
        setMouseCaptured(true);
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

// Quader, der mit der Unterseite auf Hoehe y steht.
static void drawBox(float x, float y, float z, float sx, float sy, float sz) {
    glPushMatrix();
    glTranslatef(x, y + sy * 0.5f, z);
    glScalef(sx * 0.5f, sy * 0.5f, sz * 0.5f);
    glBegin(GL_QUADS);
    // +Z
    glNormal3f(0, 0, 1);
    glVertex3f(-1, -1, 1); glVertex3f(1, -1, 1); glVertex3f(1, 1, 1); glVertex3f(-1, 1, 1);
    // -Z
    glNormal3f(0, 0, -1);
    glVertex3f(1, -1, -1); glVertex3f(-1, -1, -1); glVertex3f(-1, 1, -1); glVertex3f(1, 1, -1);
    // +X
    glNormal3f(1, 0, 0);
    glVertex3f(1, -1, 1); glVertex3f(1, -1, -1); glVertex3f(1, 1, -1); glVertex3f(1, 1, 1);
    // -X
    glNormal3f(-1, 0, 0);
    glVertex3f(-1, -1, -1); glVertex3f(-1, -1, 1); glVertex3f(-1, 1, 1); glVertex3f(-1, 1, -1);
    // +Y
    glNormal3f(0, 1, 0);
    glVertex3f(-1, 1, 1); glVertex3f(1, 1, 1); glVertex3f(1, 1, -1); glVertex3f(-1, 1, -1);
    // -Y
    glNormal3f(0, -1, 0);
    glVertex3f(-1, -1, -1); glVertex3f(1, -1, -1); glVertex3f(1, -1, 1); glVertex3f(-1, -1, 1);
    glEnd();
    glPopMatrix();
}

static void triangle(Vec3 a, Vec3 b, Vec3 c) {
    Vec3 n = normalize(cross(b - a, c - a));
    glNormal3f(n.x, n.y, n.z);
    glVertex3f(a.x, a.y, a.z);
    glVertex3f(b.x, b.y, b.z);
    glVertex3f(c.x, c.y, c.z);
}

// Szene als Dreiecksliste (Grundlage fuer k-d Tree und Ray Casting).
static std::vector<Triangle> g_triangles;

// Zeichnet alle Dreiecke der Liste mit ihrer eigenen Farbe.
static void drawTriangles(const std::vector<Triangle>& triangles) {
    glBegin(GL_TRIANGLES);
    for (const Triangle& t : triangles) {
        glColor3f(t.color.x, t.color.y, t.color.z);
        triangle(t.a, t.b, t.c);
    }
    glEnd();
}

static void drawPyramid(float x, float z, float halfSize, float height) {
    Vec3 p0 = {x - halfSize, 0, z + halfSize};
    Vec3 p1 = {x + halfSize, 0, z + halfSize};
    Vec3 p2 = {x + halfSize, 0, z - halfSize};
    Vec3 p3 = {x - halfSize, 0, z - halfSize};
    Vec3 top = {x, height, z};
    glBegin(GL_TRIANGLES);
    triangle(p0, p1, top);
    triangle(p1, p2, top);
    triangle(p2, p3, top);
    triangle(p3, p0, top);
    glEnd();
}

static void drawGround() {
    const int   range = 120;
    const float tile  = 4.0f;
    glBegin(GL_QUADS);
    glNormal3f(0, 1, 0);
    for (int i = -range / 4; i < range / 4; ++i) {
        for (int j = -range / 4; j < range / 4; ++j) {
            if ((i + j) & 1) glColor3f(0.30f, 0.55f, 0.30f);
            else             glColor3f(0.25f, 0.48f, 0.26f);
            float x = i * tile, z = j * tile;
            glVertex3f(x, 0, z + tile);
            glVertex3f(x + tile, 0, z + tile);
            glVertex3f(x + tile, 0, z);
            glVertex3f(x, 0, z);
        }
    }
    glEnd();
}

// Deterministischer Pseudo-Zufall, damit die Szene jedes Mal gleich aussieht.
static float hash01(int i, int j, int salt) {
    uint32_t h = static_cast<uint32_t>(i) * 73856093u ^ static_cast<uint32_t>(j) * 19349663u ^
                 static_cast<uint32_t>(salt) * 83492791u;
    h ^= h << 13; h ^= h >> 17; h ^= h << 5;
    return (h % 10000) / 10000.0f;
}

static void drawScene(float time) {
    drawGround();

    // "Stadt" aus Quadern rund um die Mitte.
    for (int i = -5; i <= 5; ++i) {
        for (int j = -5; j <= 5; ++j) {
            if (std::abs(i) < 2 && std::abs(j) < 2) continue; // Platz in der Mitte frei lassen
            if (hash01(i, j, 1) < 0.3f) continue;             // ein paar Luecken
            float h = 2.0f + hash01(i, j, 2) * 14.0f;
            float w = 3.0f + hash01(i, j, 3) * 3.0f;
            glColor3f(0.45f + hash01(i, j, 4) * 0.4f,
                      0.45f + hash01(i, j, 5) * 0.4f,
                      0.50f + hash01(i, j, 6) * 0.4f);
            drawBox(i * 10.0f, 0.0f, j * 10.0f, w, h, w);
        }
    }

    // Pyramiden am Platz
    glColor3f(0.85f, 0.70f, 0.35f);
    drawPyramid(-8.0f, -8.0f, 2.0f, 4.0f);
    drawPyramid(8.0f, -8.0f, 2.0f, 4.0f);
    drawPyramid(-8.0f, 8.0f, 2.0f, 4.0f);
    drawPyramid(8.0f, 8.0f, 2.0f, 4.0f);

    // Sockel + schwebender, rotierender Wuerfel in der Mitte
    glColor3f(0.6f, 0.6f, 0.65f);
    drawBox(0.0f, 0.0f, 0.0f, 3.0f, 0.5f, 3.0f);

    glPushMatrix();
    glTranslatef(0.0f, 2.5f + 0.4f * std::sin(time * 2.0f), 0.0f);
    glRotatef(time * 45.0f, 0.0f, 1.0f, 0.0f);
    glRotatef(time * 30.0f, 1.0f, 0.0f, 0.0f);
    glColor3f(0.9f, 0.25f, 0.2f);
    drawBox(0.0f, -0.75f, 0.0f, 1.5f, 1.5f, 1.5f);
    glPopMatrix();
}

// Baut dieselbe Szene wie drawScene als Dreiecksliste auf (Grundlage fuer k-d Tree und Ray Casting).
// Der Wuerfel in der Mitte steht hier fest (keine Rotation), weil der k-d Tree nur fuer
// unbewegte Geometrie gilt.
static void buildSceneTriangles(std::vector<Triangle>& triangles) {
    triangles.clear();

    addGround(triangles);

    // "Stadt" aus Quadern rund um die Mitte (gleiche Werte wie in drawScene).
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

    // Sockel + Wuerfel in der Mitte (Wuerfel schwebt fest auf 1.75 bis 3.25 Hoehe)
    addBox(triangles, 0.0f, 0.0f, 0.0f, 3.0f, 0.5f, 3.0f, {0.6f, 0.6f, 0.65f});
    addBox(triangles, 0.0f, 1.75f, 0.0f, 1.5f, 1.5f, 1.5f, {0.9f, 0.25f, 0.2f});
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

    // Die Szene kommt jetzt aus der Dreiecksliste (buildSceneTriangles) statt aus drawScene.
    drawTriangles(g_triangles);
    drawCrosshair();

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
