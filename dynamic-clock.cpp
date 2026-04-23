#include <GL/glut.h>
#include <cmath>
#include <ctime>
#include <cstdlib>
#include <string>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// Variables for Clock and Scene
int cx = 320, cy = 240, clockR = 195;
int offsetHour = 0, offsetMin = 0, sceneMode = 0;
const char* modeNames[] = { "Auto","Always Day","Always Night" };
float cloudOffsetX = 0, birdX = -200, birdY = 80;
int animFrame = 0, windowChangeTimer = 0;
float zoomLevel = 1.0f; // Global zoom variable

struct Star { float x, y, bright; int phase; };
Star stars[40];
#define MAX_WIN 60
struct Bldg { float x, w, h; };
Bldg buildings[8];
bool windowLit[8][MAX_WIN];
int windowCount[8];
bool initialized = false;

void initScene() {
    srand(42);
    for (int i = 0; i < 40; i++) {
        stars[i].x = (rand() % 400) - 200.0f;
        stars[i].y = (rand() % 200) + 10.0f;
        stars[i].bright = 0.5f + (rand() % 50) / 100.0f;
        stars[i].phase = rand() % 100;
    }
    float bx = -180.0f;
    for (int i = 0; i < 8; i++) {
        buildings[i].w = 25.0f + rand() % 25;
        buildings[i].h = 50.0f + rand() % 80;
        buildings[i].x = bx;
        bx += buildings[i].w + 8.0f + rand() % 10;
    }
    for (int i = 0; i < 8; i++) {
        int idx = 0;
        float by = -(float)clockR;
        for (float wy = by + 8; wy < by + buildings[i].h - 8 && idx < MAX_WIN; wy += 12)
            for (float wx = buildings[i].x + 5; wx < buildings[i].x + buildings[i].w - 5 && idx < MAX_WIN; wx += 11)
                windowLit[i][idx++] = (rand() % 3 == 0);
        windowCount[i] = idx;
    }
    initialized = true;
}

// ===== LINE ALGORITHMS =====
void drawLineDDA(float x1, float y1, float x2, float y2) {
    float dx = x2 - x1, dy = y2 - y1;
    float steps = fabs(dx) > fabs(dy) ? fabs(dx) : fabs(dy);
    if (steps < 1) steps = 1;
    float xi = dx / steps, yi = dy / steps, x = x1, y = y1;
    glBegin(GL_POINTS);
    for (int i = 0; i <= (int)steps; i++) {
        glVertex2f(round(x), round(y));
        x += xi; y += yi;
    }
    glEnd();
}

void drawLineBresenham(int x1, int y1, int x2, int y2) {
    int dx = abs(x2 - x1), dy = abs(y2 - y1);
    int sx = x1 < x2 ? 1 : -1, sy = y1 < y2 ? 1 : -1, err = dx - dy;
    glBegin(GL_POINTS);
    while (true) {
        glVertex2i(x1, y1);
        if (x1 == x2 && y1 == y2) break;
        int e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x1 += sx; }
        if (e2 < dx) { err += dx; y1 += sy; }
    }
    glEnd();
}

void drawCircleBresenham(int r, int xc, int yc) {
    int x = 0, y = r, d = 3 - 2 * r;
    glBegin(GL_POINTS);
    while (y >= x) {
        glVertex2i(xc + x, yc + y); glVertex2i(xc - x, yc + y);
        glVertex2i(xc + x, yc - y); glVertex2i(xc - x, yc - y);
        glVertex2i(xc + y, yc + x); glVertex2i(xc - y, yc + x);
        glVertex2i(xc + y, yc - x); glVertex2i(xc - y, yc - x);
        if (d < 0) d += 4 * x + 6; else { d += 4 * (x - y) + 10; y--; }
        x++;
    }
    glEnd();
}

// ===== HELPERS =====
void fillCircle(float fx, float fy, float r, int seg = 20) {
    glBegin(GL_TRIANGLE_FAN); glVertex2f(fx, fy);
    for (int i = 0; i <= seg; i++) {
        float a = 2.0f * M_PI * i / seg;
        glVertex2f(fx + r * cos(a), fy + r * sin(a));
    }
    glEnd();
}

void fillRectClipped(float lx, float by, float w, float h) {
    for (float yy = by; yy < by + h; yy += 2.0f) {
        float ytop = (yy + 2 < by + h) ? yy + 2 : by + h;
        float midY = (yy + ytop) / 2.0f;
        float mx2 = (float)(clockR * clockR) - midY * midY;
        if (mx2 < 0) continue;
        float mx = sqrt(mx2);
        float clx = lx < -mx ? -mx : lx, crx = (lx + w) > mx ? mx : (lx + w);
        if (clx >= crx) continue;
        glBegin(GL_QUADS);
        glVertex2f(clx, yy); glVertex2f(crx, yy); glVertex2f(crx, ytop); glVertex2f(clx, ytop);
        glEnd();
    }
}

void fillClippedCircle(float fx, float fy, float r, int seg = 24) {
    glBegin(GL_TRIANGLE_FAN); glVertex2f(fx, fy);
    for (int i = 0; i <= seg; i++) {
        float a = 2.0f * M_PI * i / seg;
        float px = fx + r * cos(a), py = fy + r * sin(a);
        float d = sqrt(px * px + py * py);
        if (d > clockR - 2) { float s = (clockR - 2) / d; px *= s; py *= s; }
        glVertex2f(px, py);
    }
    glEnd();
}

void getTimeOfDay(int h24, int m, int& mode, float& blend) {
    float t = h24 + m / 60.0f;
    if (sceneMode == 1) { mode = 1; blend = 1; return; }
    if (sceneMode == 2) { mode = 0; blend = 1; return; }
    if (t >= 7 && t < 17) { mode = 1; blend = 1; }
    else if (t >= 6 && t < 7) { mode = 2; blend = t - 6; }
    else if (t >= 17 && t < 18) { mode = 2; blend = 1 - (t - 17); }
    else if (t >= 18 && t < 19) { mode = 0; blend = t - 18; }
    else { mode = 0; blend = 1; }
}

// ===== SCENE DRAWING =====
void drawSky(int todMode, float blend, float timeHour) {
    float r1, g1, b1, r2, g2, b2;
    if (todMode == 1) { r1 = 0.4f; g1 = 0.7f; b1 = 1; r2 = 0.7f; g2 = 0.9f; b2 = 1; }
    else if (todMode == 2) { r1 = 0.9f; g1 = 0.4f; b1 = 0.3f; r2 = 1; g2 = 0.7f; b2 = 0.4f; }
    else {
        float np;
        if (timeHour >= 18) np = (timeHour - 18) / 12.0f; else np = (timeHour + 6) / 12.0f;
        if (np < 0.5f) {
            float t = np * 2;
            r1 = 0.08f - 0.04f * t; g1 = 0.06f - 0.03f * t; b1 = 0.20f - 0.06f * t;
            r2 = 0.14f - 0.06f * t; g2 = 0.10f - 0.05f * t; b2 = 0.28f - 0.04f * t;
        }
        else {
            float t = (np - 0.5f) * 2;
            r1 = 0.04f + 0.04f * t; g1 = 0.03f + 0.04f * t; b1 = 0.14f + 0.08f * t;
            r2 = 0.08f + 0.05f * t; g2 = 0.05f + 0.06f * t; b2 = 0.24f + 0.06f * t;
        }
    }
    for (float y = -(float)clockR; y < (float)clockR; y += 4) {
        float t = (y + clockR) / (2.0f * clockR);
        float cr = r2 + (r1 - r2) * t, cg = g2 + (g1 - g2) * t, cb = b2 + (b1 - b2) * t;
        float mx2 = (float)(clockR * clockR) - y * y; if (mx2 <= 0) continue;
        float mx = sqrt(mx2), ytop = y + 4;
        float mx2t = (float)(clockR * clockR) - ytop * ytop;
        float mxt = mx2t > 0 ? sqrt(mx2t) : 0;
        glColor3f(cr, cg, cb);
        glBegin(GL_QUADS); glVertex2f(-mx, y); glVertex2f(mx, y);
        float tt = (ytop + clockR) / (2.0f * clockR);
        glColor3f(r2 + (r1 - r2) * tt, g2 + (g1 - g2) * tt, b2 + (b1 - b2) * tt);
        glVertex2f(mxt, ytop); glVertex2f(-mxt, ytop);
        glEnd();
    }
}

void drawSun(int todMode, float timeHour) {
    if (todMode == 0) return;
    float sunAngle = (todMode == 2) ? 0.1f : 0.3f + 0.5f * sin((timeHour - 6) / 12.0f * M_PI);
    float sunX = (timeHour - 12) * 15, sunY = sunAngle * clockR * 0.8f;
    if (todMode == 2) { glColor4f(1, 0.6f, 0.2f, 0.3f); fillClippedCircle(sunX, sunY, 40); }
    glColor3f(todMode == 2 ? 0.9f : 1, todMode == 2 ? 0.5f : 0.9f, todMode == 2 ? 0.1f : 0.2f);
    fillClippedCircle(sunX, sunY, 22);
    glColor3f(1, 1, 0.7f); fillClippedCircle(sunX, sunY, 16);
}

void drawMoon(float timeHour) {
    float nt;
    if (timeHour >= 18) nt = timeHour - 18; else nt = timeHour + 6;
    float t = nt / 12.0f;
    float moonX = -clockR * 0.65f + t * clockR * 1.3f;
    float moonY = sin(t * M_PI) * clockR * 0.55f + 20;
    float glowB = 0.25f + 0.15f * sin(t * M_PI);
    glColor4f(0.25f, 0.25f, 0.45f, glowB); fillClippedCircle(moonX, moonY, 35);
    glColor3f(0.93f, 0.93f, 0.87f); fillClippedCircle(moonX, moonY, 20);
    glColor3f(1, 1, 0.95f); fillClippedCircle(moonX - 3, moonY + 3, 14);
    glColor3f(0.06f, 0.05f, 0.18f); fillClippedCircle(moonX + 8, moonY + 4, 17);
}

void drawStars(int todMode) {
    if (todMode != 0) return;
    for (int i = 0; i < 40; i++) {
        float px = stars[i].x, py = stars[i].y;
        if (px * px + py * py > clockR * clockR) continue;
        float w1 = sin(animFrame * 0.03f + stars[i].phase * 0.7f);
        float w2 = sin(animFrame * 0.05f + stars[i].phase * 1.3f);
        float twinkle = 0.65f + 0.25f * w1 + 0.10f * w2;
        float b = stars[i].bright * twinkle;
        glColor3f(b, b * 0.97f, b * 0.90f);
        glPointSize(1.2f + 0.8f * (0.5f + 0.5f * w1));
        glBegin(GL_POINTS); glVertex2f(px, py); glEnd();
    }
    glPointSize(1);
}

void drawCloud() {
    glColor4f(1, 1, 1, 0.85f);
    fillClippedCircle(0, 0, 18);
    fillClippedCircle(-15, -4, 14);
    fillClippedCircle(16, -3, 15);
}

void drawClouds(int todMode) {
    if (todMode == 0) return;
    glPushMatrix();
    glTranslatef(cloudOffsetX - 100, 120, 0); // Translation
    drawCloud();
    glPopMatrix();
    glPushMatrix();
    glTranslatef(cloudOffsetX + 50, 90, 0);   // Translation
    drawCloud();
    glPopMatrix();
}

void drawBird() {
    glColor3f(0.15f, 0.15f, 0.2f);
    glLineWidth(1.5f);
    glBegin(GL_LINES);
    glVertex2f(-6, 0); glVertex2f(0, 4);
    glVertex2f(0, 4);  glVertex2f(6, 0);
    glEnd();
    glLineWidth(1);
}

void drawBirds(int todMode) {
    if (todMode == 0) return;
    glPushMatrix();
    glTranslatef(birdX, birdY, 0); // Translation
    drawBird();
    glPopMatrix();
    glPushMatrix();
    glTranslatef(birdX - 20, birdY + 12, 0); // Translation
    drawBird();
    glPopMatrix();
}

void drawBuildings(int todMode, float timeHour) {
    float nightTint = 0;
    if (todMode == 0) {
        float np;
        if (timeHour >= 18) np = (timeHour - 18) / 12.0f;
        else np = (timeHour + 6) / 12.0f;
        nightTint = sin(np * M_PI) * 0.04f;
    }

    for (int i = 0; i < 8; i++) {
        float bx = buildings[i].x, bw = buildings[i].w, bh = buildings[i].h, by = -(float)clockR;

        // Set building body color
        if (todMode == 0) glColor3f(0.06f + nightTint, 0.06f + nightTint, 0.10f + nightTint * 2);
        else if (todMode == 2) glColor3f(0.15f, 0.1f, 0.1f);
        else glColor3f(0.3f, 0.35f, 0.4f);

        // Draw the filled building body
        fillRectClipped(bx, by, bw, bh);

        // --- ADD BRESENHAM OUTLINE HERE ---
        glColor3f(0.0f, 0.0f, 0.0f); // Black outline for contrast
        int x1 = (int)bx, x2 = (int)(bx + bw);
        int y1 = (int)by, y2 = (int)(by + bh);

        // Use Bresenham to draw the building frame
        drawLineBresenham(x1, y1, x2, y1); // Bottom
        drawLineBresenham(x2, y1, x2, y2); // Right
        drawLineBresenham(x2, y2, x1, y2); // Top
        drawLineBresenham(x1, y2, x1, y1); // Left
        // ----------------------------------

        int idx = 0;
        for (float wy = by + 8; wy < by + bh - 8; wy += 12) {
            for (float wx = bx + 5; wx < bx + bw - 5; wx += 11) {
                float wpx = wx + 2, wpy = wy + 2.5f;
                if (idx < windowCount[i] && wpx * wpx + wpy * wpy <= clockR * clockR) {
                    if (todMode == 0) {
                        if (windowLit[i][idx]) glColor3f(1, 0.88f, 0.35f);
                        else glColor3f(0.10f, 0.10f, 0.16f);
                    }
                    else glColor3f(0.5f, 0.6f, 0.75f);

                    glBegin(GL_QUADS);
                    glVertex2f(wx, wy); glVertex2f(wx + 4, wy); glVertex2f(wx + 4, wy + 5); glVertex2f(wx, wy + 5);
                    glEnd();
                }
                idx++;
            }
        }
    }
}

void drawGround(int todMode) {
    float gy = -(float)clockR, gh = 30;
    if (todMode == 0) glColor3f(0.04f, 0.06f, 0.04f);
    else if (todMode == 2) glColor3f(0.15f, 0.12f, 0.05f);
    else glColor3f(0.2f, 0.5f, 0.2f);
    for (float y = gy; y < gy + gh; y += 2) {
        float mx2 = (float)(clockR * clockR) - y * y; if (mx2 <= 0) continue;
        float mx = sqrt(mx2);
        glBegin(GL_QUADS); glVertex2f(-mx, y); glVertex2f(mx, y); glVertex2f(mx, y + 2); glVertex2f(-mx, y + 2); glEnd();
    }
}

void drawNumbers() {
    for (int i = 1; i <= 12; i++) {
        float angle = i * 30 * (M_PI / 180.0);
        float x = 170 * sin(angle) - 7, y = 170 * cos(angle) - 7;
        glColor3f(0, 0, 0); fillCircle(x + 4, y + 5, 12, 12);
        glColor3f(1, 1, 1); glRasterPos2f(x, y);
        std::string s = std::to_string(i);
        for (char c : s) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, c);
    }
}

void drawModeText() {
    glColor3f(0.8f, 0.8f, 0.8f); glRasterPos2f(-cx + 10.0f, -cy + 10.0f);
    std::string txt = "Mode: " + std::string(modeNames[sceneMode]) + "  [Q/E to switch]  [Up/Down to Zoom]";
    for (char c : txt) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, c);
}

void drawTickMarks() {
    for (int i = 0; i < 60; i++) {
        float angle = i * 6.0f * M_PI / 180.0f;
        float innerR = (i % 5 == 0) ? 180.0f : 188.0f;
        float outerR = 195.0f;
        int x1 = (int)(innerR * sin(angle)), y1 = (int)(innerR * cos(angle));
        int x2 = (int)(outerR * sin(angle)), y2 = (int)(outerR * cos(angle));
        if (i % 5 == 0) glColor3f(1, 1, 1); else glColor3f(0.7f, 0.7f, 0.7f);
        drawLineBresenham(x1, y1, x2, y2); // Bresenham Line
    }
}

// ===== DISPLAY =====
void display() {
    if (!initialized) initScene();
    glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    time_t now = time(0); struct tm* t = localtime(&now);
    int h = (t->tm_hour + offsetHour) % 24; if (h < 0) h += 24;
    int m = (t->tm_min + offsetMin) % 60; if (m < 0) m += 60;
    int s = t->tm_sec;
    float timeHour = h + m / 60.0f;
    int todMode; float todBlend;
    getTimeOfDay(h, m, todMode, todBlend);

    glPushMatrix();
    glTranslatef((float)cx, (float)cy, 0); // Main Translation
    glScalef(zoomLevel, zoomLevel, 1.0f);   // Scaling for Zoom

    // Stencil clip
    glEnable(GL_STENCIL_TEST);
    glStencilFunc(GL_ALWAYS, 1, 0xFF); glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    glColorMask(0, 0, 0, 0);
    glBegin(GL_TRIANGLE_FAN); glVertex2f(0, 0);
    for (int i = 0; i <= 64; i++) { float a = 2 * M_PI * i / 64; glVertex2f(clockR * cos(a), clockR * sin(a)); }
    glEnd();
    glColorMask(1, 1, 1, 1); glStencilFunc(GL_EQUAL, 1, 0xFF); glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);

    drawSky(todMode, todBlend, timeHour);
    if (todMode == 0) { drawMoon(timeHour); drawStars(todMode); }
    else drawSun(todMode, timeHour);
    drawClouds(todMode); drawBirds(todMode);
    drawGround(todMode); drawBuildings(todMode, timeHour);
    glDisable(GL_STENCIL_TEST);

    // Clock frame using Bresenham Circle
    glColor3f(0.85f, 0.85f, 0.9f);
    drawCircleBresenham(clockR + 3, 0, 0);

    drawTickMarks(); drawNumbers();

    // Hands using DDA Algorithm

    glPushMatrix();
    glRotatef(-(h % 12 * 30.0f + m * 0.5f), 0, 0, 1);
    glColor3f(0.0f, 0.0f, 0.0f);
    glLineWidth(2.0f);
    drawLineBresenham(-2, 0, -2, 90); // Left offset
    drawLineBresenham(0, 0, 0, 92);   // Center (slightly longer for the tip)
    drawLineBresenham(2, 0, 2, 90);  // Right offset

    // Draw the white DDA fill inside
    glColor3f(1.0f, 1.0f, 1.0f);
    glLineWidth(2.0f);
    drawLineDDA(0, 0, 0, 88);
    glPopMatrix();


    glPushMatrix();
    glRotatef(-(m * 6.0f + s * 0.1f), 0, 0, 1);

    // Draw 3 black Bresenham lines
    glColor3f(0.0f, 0.0f, 0.0f);
    glLineWidth(2.0f);
    drawLineBresenham(-2, 0, -2, 135);
    drawLineBresenham(0, 0, 0, 137);
    drawLineBresenham(2, 0, 2, 135);

    // Draw the light blue DDA fill
    glColor3f(0.8f, 0.8f, 1.0f);
    glLineWidth(1.5f);
    drawLineDDA(0, 0, 0, 133);
    glPopMatrix();

    // --- Second hand (Single Bold Outline) ---
    glPushMatrix();
    glRotatef(-(s * 6.0f), 0, 0, 1);

    glColor3f(0, 0, 0);
    glLineWidth(3.0f);
    drawLineBresenham(0, 0, 0, 160);

    glColor3f(1.0f, 0.3f, 0.3f);
    glLineWidth(1.0f);
    drawLineDDA(0, 0, 0, 158);
    glPopMatrix();

    glLineWidth(1.0f); // Reset

    glColor3f(1, 0.3f, 0.3f); fillCircle(0, 0, 5, 16);
    glColor3f(1, 1, 1); fillCircle(0, 0, 2.5f, 12);
    drawModeText();

    glPopMatrix();
    glutSwapBuffers();
}

// ===== INPUT & TIMER =====
void myKeyboard(unsigned char key, int x, int y) {
    switch (key) {
    case 'w':case 'W': offsetHour++; break;
    case 's':case 'S': offsetHour--; break;
    case 'd':case 'D': offsetMin++; break;
    case 'a':case 'A': offsetMin--; break;
    case 'q':case 'Q': sceneMode = (sceneMode + 2) % 3; break;
    case 'e':case 'E': sceneMode = (sceneMode + 1) % 3; break;
    case 27: exit(0);
    }
    glutPostRedisplay();
}

// Special keyboard for arrow keys
void mySpecialKeyboard(int key, int x, int y) {
    switch (key) {
    case GLUT_KEY_UP:
        zoomLevel += 0.05f; // Zoom In
        break;
    case GLUT_KEY_DOWN:
        if (zoomLevel > 0.1f) zoomLevel -= 0.05f; // Zoom Out
        break;
    }
    glutPostRedisplay();
}

void timer(int v) {
    animFrame++;
    cloudOffsetX += 0.5f; if (cloudOffsetX > 250) cloudOffsetX = -250;
    birdX += 1.2f; if (birdX > 220) { birdX = -220; birdY = 60.0f + rand() % 80; }
    windowChangeTimer++;
    if (windowChangeTimer >= 60 && initialized) {
        windowChangeTimer = 0;
        int bi = animFrame % 8;
        if (windowCount[bi] > 0) {
            int wi = (animFrame / 60) % windowCount[bi];
            windowLit[bi][wi] = !windowLit[bi][wi];
        }
    }
    glutPostRedisplay();
    glutTimerFunc(50, timer, 0);
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_STENCIL);
    glutInitWindowSize(640, 480);
    glutCreateWindow("Living Analog Clock - W/S/A/D (Time) Q/E (Mode) Arrows (Zoom)");
    glClearColor(0.05f, 0.05f, 0.08f, 1);
    gluOrtho2D(0, 640, 0, 480);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glutDisplayFunc(display);
    glutKeyboardFunc(myKeyboard);
    glutSpecialFunc(mySpecialKeyboard); // Register arrow key listener
    glutTimerFunc(0, timer, 0);

    glutMainLoop();
    return 0;
}