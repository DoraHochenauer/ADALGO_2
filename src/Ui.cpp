#include "Ui.h"

#include <GL/gl.h>

#include <cstring>

// Schrift: fuer jedes Zeichen von 32 (Leerzeichen) bis 126 (~) legt Windows ein kleines Bild
// als OpenGL-Display-Liste an. Ein Text wird gezeichnet, indem man die Listen seiner Zeichen aufruft.
static constexpr int FIRST_CHAR = 32;
static constexpr int CHAR_COUNT = 95;

static HDC    s_hdc       = nullptr;
static GLuint s_fontBase  = 0;
static float  s_ascent    = 0.0f; // Abstand obere Kante -> Grundlinie der Schrift
static float  s_lineHeight = 0.0f;

bool uiInit(HDC hdc) {
    s_hdc = hdc;

    // Windows-Schrift "Segoe UI", 16 Pixel hoch
    HFONT font = CreateFontA(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, ANSI_CHARSET,
                             OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                             DEFAULT_PITCH | FF_SWISS, "Segoe UI");
    if (!font) return false;
    SelectObject(hdc, font); // bleibt ausgewaehlt, damit uiTextWidth messen kann

    s_fontBase = glGenLists(CHAR_COUNT);
    if (!wglUseFontBitmapsA(hdc, FIRST_CHAR, CHAR_COUNT, s_fontBase)) return false;

    TEXTMETRICA tm;
    GetTextMetricsA(hdc, &tm);
    s_ascent     = static_cast<float>(tm.tmAscent);
    s_lineHeight = static_cast<float>(tm.tmHeight);
    return true;
}

float uiTextWidth(const char* text) {
    SIZE size;
    GetTextExtentPoint32A(s_hdc, text, static_cast<int>(std::strlen(text)), &size);
    return static_cast<float>(size.cx);
}

float uiTextHeight() { return s_lineHeight; }

void uiBegin(int windowWidth, int windowHeight) {
    glPushAttrib(GL_ENABLE_BIT | GL_LINE_BIT | GL_CURRENT_BIT | GL_LIST_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_FOG);
    glDisable(GL_CULL_FACE);

    // 2D-Ansicht in Pixeln: (0,0) oben links, (Breite, Hoehe) unten rechts
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, windowWidth, windowHeight, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
}

void uiEnd() {
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopAttrib();
}

void uiFillRect(const UiRect& r, Vec3 color) {
    glColor3f(color.x, color.y, color.z);
    glBegin(GL_QUADS);
    glVertex2f(r.x, r.y);
    glVertex2f(r.x + r.w, r.y);
    glVertex2f(r.x + r.w, r.y + r.h);
    glVertex2f(r.x, r.y + r.h);
    glEnd();
}

void uiOutlineRect(const UiRect& r, Vec3 color) {
    glColor3f(color.x, color.y, color.z);
    glLineWidth(1.0f);
    // +0.5, damit die 1-Pixel-Linie genau auf einem Pixel liegt und nicht verschwimmt
    glBegin(GL_LINE_LOOP);
    glVertex2f(r.x + 0.5f, r.y + 0.5f);
    glVertex2f(r.x + r.w - 0.5f, r.y + 0.5f);
    glVertex2f(r.x + r.w - 0.5f, r.y + r.h - 0.5f);
    glVertex2f(r.x + 0.5f, r.y + r.h - 0.5f);
    glEnd();
}

void uiText(float x, float y, const char* text, Vec3 color) {
    glColor3f(color.x, color.y, color.z); // Farbe muss VOR glRasterPos gesetzt werden
    glRasterPos2f(x, y + s_ascent);       // Rasterposition = Grundlinie der Schrift
    glListBase(s_fontBase - FIRST_CHAR);  // Zeichen-Code -> passende Display-Liste
    glCallLists(static_cast<GLsizei>(std::strlen(text)), GL_UNSIGNED_BYTE, text);
}

void uiButton(const UiRect& r, const char* label, bool hover) {
    const Vec3 fill    = hover ? Vec3{0.85f, 0.88f, 0.95f} : Vec3{0.95f, 0.95f, 0.95f};
    const Vec3 border  = {0.45f, 0.45f, 0.50f};
    const Vec3 textCol = {0.10f, 0.10f, 0.10f};

    uiFillRect(r, fill);
    uiOutlineRect(r, border);

    // Beschriftung mittig
    const float tx = r.x + (r.w - uiTextWidth(label)) * 0.5f;
    const float ty = r.y + (r.h - s_lineHeight) * 0.5f;
    uiText(tx, ty, label, textCol);
}
