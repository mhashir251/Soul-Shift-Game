#include "SoulShiftEngine.hpp"
#include "../GameManagers.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>

// ============================================================================
// 1. EngineWindow Implementation (Win32 GDI Double-Buffered Window)
// ============================================================================

LRESULT CALLBACK EngineWindow::WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_DESTROY || msg == WM_CLOSE) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

EngineWindow::EngineWindow(const char* title, int w, int h)
    : hwnd(nullptr), memDC(nullptr), backBitmap(nullptr), oldBitmap(nullptr),
      width(w), height(h), open(false), escapeCloses(true) {
    for (int i = 0; i < 256; i++) {
        currKeys[i] = false;
        prevKeys[i] = false;
    }

    HINSTANCE hInstance = GetModuleHandleA(nullptr);
    const char* className = "SoulShiftSimpleWindow";

    WNDCLASSA wc{};
    wc.lpfnWndProc = EngineWindow::WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = className;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassA(&wc);

    RECT wr{0, 0, width, height};
    AdjustWindowRect(&wr, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);

    hwnd = CreateWindowExA(
        0, className, title,
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT,
        wr.right - wr.left, wr.bottom - wr.top,
        nullptr, nullptr, hInstance, nullptr
    );

    if (hwnd) {
        ShowWindow(hwnd, SW_SHOW);
        HDC winDC = GetDC(hwnd);
        memDC = CreateCompatibleDC(winDC);
        backBitmap = CreateCompatibleBitmap(winDC, width, height);
        oldBitmap = static_cast<HBITMAP>(SelectObject(memDC, backBitmap));
        ReleaseDC(hwnd, winDC);
        open = true;
    }

    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&prevCounter);
}

EngineWindow::~EngineWindow() {
    if (memDC) {
        if (oldBitmap) SelectObject(memDC, oldBitmap);
        if (backBitmap) DeleteObject(backBitmap);
        DeleteDC(memDC);
    }
    if (hwnd) {
        DestroyWindow(hwnd);
    }
}

float EngineWindow::pollEventsAndDeltaTime() {
    MSG msg{};
    while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            open = false;
        }
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    for (int i = 0; i < 256; i++) {
        prevKeys[i] = currKeys[i];
        currKeys[i] = (GetAsyncKeyState(i) & 0x8000) != 0;
    }

    if (escapeCloses && justPressed(VK_ESCAPE)) {
        open = false;
    }

    LARGE_INTEGER curr{};
    QueryPerformanceCounter(&curr);
    float dt = static_cast<float>(curr.QuadPart - prevCounter.QuadPart) / static_cast<float>(freq.QuadPart);
    prevCounter = curr;

    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.04f) dt = 0.04f;
    return dt;
}

bool EngineWindow::isKeyDown(int vk) const {
    if (vk < 0 || vk >= 256) return false;
    return currKeys[vk];
}

bool EngineWindow::justPressed(int vk) const {
    if (vk < 0 || vk >= 256) return false;
    return currKeys[vk] && !prevKeys[vk];
}

void EngineWindow::clear(const GameTheme* theme) {
    if (!memDC) return;
    COLORREF bg = theme ? theme->getBgColor() : RGB(11, 19, 34);
    RECT rc{0, 0, width, height};
    HBRUSH brush = CreateSolidBrush(bg);
    FillRect(memDC, &rc, brush);
    DeleteObject(brush);
}

void EngineWindow::present() {
    if (hwnd && memDC) {
        HDC winDC = GetDC(hwnd);
        BitBlt(winDC, 0, 0, width, height, memDC, 0, 0, SRCCOPY);
        ReleaseDC(hwnd, winDC);
    }
    Sleep(16);
}

// ============================================================================
// 2. EnginePhysics Implementation (Movement, Shifting, Patrol, Collisions)
// ============================================================================

bool EnginePhysics::overlaps(const Entity& a, const Entity& b) {
    return overlaps(a, b, 0.0f);
}

bool EnginePhysics::overlaps(const Entity& a, const Entity& b, float shrink) {
    float ax = a.getX() + shrink;
    float ay = a.getY() + shrink;
    float aw = a.getW() - shrink * 2.0f;
    float ah = a.getH() - shrink * 2.0f;

    return ax < b.getX() + b.getW() &&
           ax + aw > b.getX() &&
           ay < b.getY() + b.getH() &&
           ay + ah > b.getY();
}

static bool boxHitsWall(float x, float y, float w, float h, bool isSoul, const std::vector<Wall*>& walls) {
    for (size_t i = 0; i < walls.size(); i++) {
        if (!walls[i]->blocksPlayer(isSoul)) continue;
        if (x < walls[i]->getX() + walls[i]->getW() &&
            x + w > walls[i]->getX() &&
            y < walls[i]->getY() + walls[i]->getH() &&
            y + h > walls[i]->getY()) {
            return true;
        }
    }
    return false;
}

bool EnginePhysics::shiftPlayerForm(const Position& pos, float w, float h,
                                    bool& soulForm, float energy,
                                    const std::vector<Wall*>& walls) {
    if (!soulForm) {
        if (energy < 15.0f) return false; // Not enough Soul Energy
        soulForm = true;
        return true;
    } else {
        // Prevent turning back into Human while inside a wall/barrier
        if (boxHitsWall(pos.getX(), pos.getY(), w, h, false, walls)) {
            return false;
        }
        soulForm = false;
        return true;
    }
}

void EnginePhysics::movePlayer(const EngineWindow& win,
                               Position& pos, float w, float h,
                               float& vx, float& vy,
                               bool& soulForm, bool& onGround,
                               float& energy, float& animTimer,
                               float dt, const std::vector<Wall*>& walls) {
    // 1. Update Soul Energy
    if (soulForm) {
        energy -= 22.0f * dt;
        if (energy <= 0.0f) {
            energy = 0.0f;
            if (!boxHitsWall(pos.getX(), pos.getY(), w, h, false, walls)) {
                soulForm = false;
            }
        }
    } else {
        energy += 38.0f * dt;
        if (energy > 100.0f) energy = 100.0f;
    }

    // 2. Read horizontal input
    float moveDir = 0.0f;
    if (win.isKeyDown('A') || win.isKeyDown(VK_LEFT))  moveDir -= 1.0f;
    if (win.isKeyDown('D') || win.isKeyDown(VK_RIGHT)) moveDir += 1.0f;

    float speed = soulForm ? 310.0f : 265.0f;
    vx = moveDir * speed;

    // 3. Read jump / float input
    bool jumpDown = win.isKeyDown('W') || win.isKeyDown(VK_SPACE) || win.isKeyDown(VK_UP);
    if (soulForm) {
        if (jumpDown) {
            vy -= 820.0f * dt;
            if (vy < -255.0f) vy = -255.0f;
        } else {
            vy += 310.0f * dt;
            if (vy > 210.0f) vy = 210.0f;
        }
    } else {
        if (jumpDown && onGround) {
            vy = -545.0f;
            onGround = false;
        }
        vy += 1350.0f * dt;
        if (vy > 780.0f) vy = 780.0f;
    }

    // 4. Move X and resolve wall collisions
    float x = pos.getX() + vx * dt;
    float y = pos.getY();
    for (size_t i = 0; i < walls.size(); i++) {
        if (!walls[i]->blocksPlayer(soulForm)) continue;
        float wx = walls[i]->getX(), wy = walls[i]->getY();
        float ww = walls[i]->getW(), wh = walls[i]->getH();
        if (x < wx + ww && x + w > wx && y < wy + wh && y + h > wy) {
            if (vx > 0.0f) x = wx - w;
            else if (vx < 0.0f) x = wx + ww;
            vx = 0.0f;
        }
    }

    // 5. Move Y and resolve wall collisions
    y += vy * dt;
    onGround = false;
    for (size_t i = 0; i < walls.size(); i++) {
        if (!walls[i]->blocksPlayer(soulForm)) continue;
        float wx = walls[i]->getX(), wy = walls[i]->getY();
        float ww = walls[i]->getW(), wh = walls[i]->getH();
        if (x < wx + ww && x + w > wx && y < wy + wh && y + h > wy) {
            if (vy > 0.0f) {
                y = wy - h;
                onGround = true;
            } else if (vy < 0.0f) {
                y = wy + wh;
            }
            vy = 0.0f;
        }
    }

    pos.set(x, y);
    animTimer += dt * (std::fabs(vx) > 5.0f ? 8.0f : 3.0f);
}

void EnginePhysics::patrolEnemy(Position& pos, float& vx,
                                float minX, float maxX,
                                float& animTimer, float dt) {
    float nextX = pos.getX() + vx * dt;
    if (nextX <= minX) {
        nextX = minX;
        vx = std::fabs(vx);
    } else if (nextX >= maxX) {
        nextX = maxX;
        vx = -std::fabs(vx);
    }
    pos.set(nextX, pos.getY());
    animTimer += dt * 5.0f;
}

// ============================================================================
// 3. EngineSprites Implementation (GDI Graphics & Pixel Sprites)
// ============================================================================

static void fillBox(HDC hdc, int x, int y, int w, int h, COLORREF fill, COLORREF border) {
    HBRUSH brush = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ ob = SelectObject(hdc, brush);
    HGDIOBJ op = SelectObject(hdc, pen);
    Rectangle(hdc, x, y, x + w, y + h);
    SelectObject(hdc, ob);
    SelectObject(hdc, op);
    DeleteObject(brush);
    DeleteObject(pen);
}

static void fillSolid(HDC hdc, int x, int y, int w, int h, COLORREF fill) {
    RECT rc{x, y, x + w, y + h};
    HBRUSH brush = CreateSolidBrush(fill);
    FillRect(hdc, &rc, brush);
    DeleteObject(brush);
}

static void drawLabel(HDC hdc, int x, int y, const char* text, COLORREF color, int size, bool bold) {
    HFONT font = CreateFontA(
        size, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL,
        FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI"
    );
    HGDIOBJ of = SelectObject(hdc, font);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, color);
    TextOutA(hdc, x, y, text, static_cast<int>(lstrlenA(text)));
    SelectObject(hdc, of);
    DeleteObject(font);
}

static void drawMatrix(HDC hdc, int x, int y, int px, bool flipX,
                       const char* const rows[16], const COLORREF* palette) {
    for (int r = 0; r < 16; r++) {
        for (int c = 0; c < 12; c++) {
            char ch = rows[r][c];
            if (ch == '.') continue;
            int idx = ch - '1';
            if (idx < 0 || idx > 4) continue;
            int drawCol = flipX ? (11 - c) : c;
            fillSolid(hdc, x + drawCol * px, y + r * px, px, px, palette[idx]);
        }
    }
}

void EngineSprites::drawWall(EngineWindow& win, float x, float y, bool spiritOnly, const GameTheme* theme) {
    HDC hdc = win.getDC();
    if (!hdc) return;
    int ix = static_cast<int>(x), iy = static_cast<int>(y);

    if (spiritOnly) {
        fillBox(hdc, ix + 4, iy, 24, 32, RGB(14, 116, 144), RGB(45, 212, 191));
        fillSolid(hdc, ix + 13, iy + 4, 6, 24, RGB(153, 246, 228));
    } else {
        COLORREF fill = theme ? theme->getWallFill() : RGB(39, 53, 73);
        COLORREF border = theme ? theme->getWallBorder() : RGB(71, 85, 105);
        COLORREF accent = theme ? theme->getWallAccent() : RGB(56, 189, 248);
        fillBox(hdc, ix, iy, 32, 32, fill, border);
        fillSolid(hdc, ix + 1, iy + 1, 30, 3, accent);
    }
}

void EngineSprites::drawTrap(EngineWindow& win, float x, float y, bool astral) {
    HDC hdc = win.getDC();
    if (!hdc) return;
    int ix = static_cast<int>(x), iy = static_cast<int>(y);

    if (astral) {
        fillBox(hdc, ix + 4, iy + 4, 24, 24, RGB(88, 28, 135), RGB(217, 70, 239));
        fillSolid(hdc, ix + 12, iy + 12, 8, 8, RGB(245, 208, 254));
    } else {
        HBRUSH brush = CreateSolidBrush(RGB(226, 232, 240));
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(100, 116, 139));
        HGDIOBJ ob = SelectObject(hdc, brush);
        HGDIOBJ op = SelectObject(hdc, pen);
        for (int i = 0; i < 3; i++) {
            int sx = ix + 2 + i * 9;
            POINT pts[3] = {{sx, iy + 32}, {sx + 4, iy + 14}, {sx + 9, iy + 32}};
            Polygon(hdc, pts, 3);
        }
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(brush);
        DeleteObject(pen);
    }
}

void EngineSprites::drawSentinel(EngineWindow& win, float x, float y, bool facingRight, float animTimer) {
    HDC hdc = win.getDC();
    if (!hdc) return;
    static const char* const rows[16] = {
        "....1111....", "...122221...", "..12222221..", "..12332331..",
        "..12222221..", "...112211...", "..11444411..", ".1444444441.",
        ".1424444241.", ".1424444241.", "..11444411..", "...11..11...",
        "...11..11...", "...11..11...", "..111..111..", "............"
    };
    static const COLORREF pal[5] = {
        RGB(51, 65, 85), RGB(148, 163, 184), RGB(239, 68, 68), RGB(245, 158, 11), RGB(248, 250, 252)
    };
    int bob = (static_cast<int>(animTimer) % 2) * 1;
    drawMatrix(hdc, static_cast<int>(x) + 2, static_cast<int>(y) - bob, 2, !facingRight, rows, pal);
}

void EngineSprites::drawWraith(EngineWindow& win, float x, float y, bool facingRight, float animTimer) {
    HDC hdc = win.getDC();
    if (!hdc) return;
    static const char* const rows[16] = {
        "....1111....", "...122221...", "..12222221..", "..12322321..",
        "..12222221..", "..12211221..", ".1222222221.", ".1222442221.",
        ".1222442221.", "..12222221..", "..12122121..", "..1.1221.1..",
        "..1..11..1..", "............", "............", "............"
    };
    static const COLORREF pal[5] = {
        RGB(88, 28, 135), RGB(168, 85, 247), RGB(240, 171, 252), RGB(255, 255, 255), RGB(217, 70, 239)
    };
    int bob = static_cast<int>(std::sin(animTimer) * 3.0f);
    drawMatrix(hdc, static_cast<int>(x) + 2, static_cast<int>(y) + bob, 2, !facingRight, rows, pal);
}

void EngineSprites::drawPortal(EngineWindow& win, float x, float y, float pulseTimer) {
    HDC hdc = win.getDC();
    if (!hdc) return;
    int ix = static_cast<int>(x), iy = static_cast<int>(y);
    int pulse = (static_cast<int>(pulseTimer * 4.0f) % 2 == 0) ? 2 : 0;
    fillBox(hdc, ix + 2 - pulse, iy - 6, 28 + pulse * 2, 38, RGB(6, 78, 59), RGB(52, 211, 153));
    fillBox(hdc, ix + 8, iy + 2, 16, 26, RGB(16, 185, 129), RGB(167, 243, 208));
}

void EngineSprites::drawPlayer(EngineWindow& win, float x, float y, bool soulForm, bool facingRight, float animTimer) {
    HDC hdc = win.getDC();
    if (!hdc) return;
    static const char* const humanRows[16] = {
        "....1111....", "...122221...", "...123231...", "...122221...",
        "....1111....", "..11444411..", "..14444441..", "..14455441..",
        "...144441...", "...144441...", "...11..11...", "...11..11...",
        "...11..11...", "...11..11...", "..111..111..", "............"
    };
    static const char* const soulRows[16] = {
        "....1111....", "...122221...", "..12322321..", "..12222221..",
        "...122221...", "..12244221..", ".1222442221.", ".1222222221.",
        "..12222221..", "..12211221..", "...121121...", "...1.11.1...",
        "....1..1....", "............", "............", "............"
    };
    static const COLORREF humanPal[5] = {
        RGB(15, 23, 42), RGB(253, 230, 138), RGB(30, 41, 59), RGB(245, 158, 11), RGB(254, 243, 199)
    };
    static const COLORREF soulPal[5] = {
        RGB(15, 118, 110), RGB(94, 234, 212), RGB(255, 255, 255), RGB(204, 251, 241), RGB(45, 212, 191)
    };

    int bob = soulForm ? static_cast<int>(std::sin(animTimer) * 2.0f) : 0;
    drawMatrix(hdc, static_cast<int>(x) - 1, static_cast<int>(y) - 1 + bob, 2,
               !facingRight, soulForm ? soulRows : humanRows, soulForm ? soulPal : humanPal);
}

void EngineSprites::drawHud(EngineWindow& win, int currentLevel, int totalLevels,
                            bool soulForm, float energy, int deaths,
                            bool gameWon, const char* levelTitle) {
    HDC hdc = win.getDC();
    if (!hdc) return;

    // Top-left Level & Form bar
    fillSolid(hdc, 10, 10, 520, 32, RGB(15, 23, 42));
    char buf[160];
    std::snprintf(buf, sizeof(buf), "Level %d/%d: %s  |  Form: %s  |  Deaths: %d",
                  currentLevel, totalLevels, levelTitle ? levelTitle : "",
                  soulForm ? "SOUL" : "HUMAN", deaths);
    drawLabel(hdc, 18, 17, buf, soulForm ? RGB(94, 234, 212) : RGB(251, 191, 36), 16, true);

    // Top-right Soul Energy bar
    fillSolid(hdc, win.getWidth() - 230, 12, 210, 24, RGB(15, 23, 42));
    int fillW = static_cast<int>((energy / 100.0f) * 204.0f);
    if (fillW < 0) fillW = 0;
    if (fillW > 204) fillW = 204;
    fillSolid(hdc, win.getWidth() - 227, 15, fillW, 18,
              soulForm ? RGB(45, 212, 191) : RGB(245, 158, 11));

    // Bottom controls strip
    fillSolid(hdc, 10, win.getHeight() - 32, 620, 24, RGB(15, 23, 42));
    drawLabel(hdc, 18, win.getHeight() - 28,
              "Move: A / D   |   Jump / Float: Space / W   |   Shift Form: E or Shift   |   Restart: R",
              RGB(203, 213, 225), 14, false);

    if (gameWon) {
        fillBox(hdc, 300, 210, 424, 140, RGB(15, 23, 42), RGB(52, 211, 153));
        drawLabel(hdc, 355, 245, "ALL 5 LEVELS CLEARED!", RGB(52, 211, 153), 26, true);
        drawLabel(hdc, 370, 292, "Press R to replay or Esc to exit", RGB(226, 232, 240), 16, false);
    }
}

static void drawCard(HDC hdc, int x, int y, int w, int h) {
    fillBox(hdc, x, y, w, h, RGB(8, 13, 26), RGB(30, 41, 59));
}

void EngineSprites::drawTitleScreen(EngineWindow& win, float timer, int selected) {
    HDC hdc = win.getDC();
    if (!hdc) return;

    const COLORREF teal   = RGB(45, 212, 191);
    const COLORREF tealLt = RGB(94, 234, 212);
    const COLORREF amber  = RGB(252, 211, 77);
    const COLORREF white  = RGB(241, 245, 249);
    const COLORREF grey   = RGB(148, 163, 184);
    const COLORREF line   = RGB(30, 41, 59);

    // Background (same dark navy as the web title screen)
    fillSolid(hdc, 0, 0, win.getWidth(), win.getHeight(), RGB(7, 11, 20));

    // ---- Top bar ----
    drawLabel(hdc, 48, 18, "Soul Shift", white, 28, true);
    drawLabel(hdc, 420, 26, "5 Levels  -  OOP Edition", grey, 14, false);
    fillSolid(hdc, 48, 64, win.getWidth() - 96, 1, line);

    // ---- Left: hero text ----
    drawLabel(hdc, 48, 100, "DUAL-FORM PUZZLE PLATFORMER", teal, 14, true);
    drawLabel(hdc, 48, 128, "Shift between", white, 46, true);
    drawLabel(hdc, 48, 182, "flesh and spirit.", white, 46, true);
    drawLabel(hdc, 48, 256, "Master two contrasting forms across 5 focused levels.", RGB(203, 213, 225), 16, false);
    drawLabel(hdc, 48, 280, "Walk past astral hazards as a Human, phase through", RGB(203, 213, 225), 16, false);
    drawLabel(hdc, 48, 304, "cyan Spirit Barriers and Iron Sentinels as a Soul.", RGB(203, 213, 225), 16, false);

    // Menu buttons: Play / C++ Source / UML Diagram (Left/Right chooses, Enter opens)
    const char* labels[3] = { "Play  [Enter]", "C++ Source  [C]", "UML Diagram  [U]" };
    const int bx[3] = { 48, 206, 364 };
    const int bw[3] = { 150, 150, 146 };
    bool pulse = static_cast<int>(timer * 2.0f) % 2 == 0;
    for (int i = 0; i < 3; i++) {
        bool sel = (i == selected);
        COLORREF fill, border, text;
        if (i == 0) {
            fill = pulse ? RGB(45, 212, 191) : RGB(94, 234, 212);
            border = sel ? RGB(255, 255, 255) : RGB(153, 246, 228);
            text = RGB(2, 6, 23);
        } else {
            fill = sel ? RGB(19, 78, 74) : RGB(15, 23, 42);
            border = sel ? RGB(94, 234, 212) : RGB(51, 65, 85);
            text = RGB(226, 232, 240);
        }
        fillBox(hdc, bx[i], 340, bw[i], 44, fill, border);
        drawLabel(hdc, bx[i] + 14, 351, labels[i], text, 16, true);
        if (sel) fillSolid(hdc, bx[i], 388, bw[i], 3, teal);   // selection marker
    }
    drawLabel(hdc, 48, 398, "Left / Right: choose     Enter: open     Esc: exit", grey, 12, false);

    // Controls summary
    fillSolid(hdc, 48, 428, 460, 1, line);
    const char* keys[4]  = { "A / D, Arrows", "W / Space", "Shift / E", "R" };
    const char* what[4]  = { "Move", "Jump or Float", "Human / Soul", "Restart level" };
    for (int i = 0; i < 4; i++) {
        int cx = 48 + i * 118;
        drawLabel(hdc, cx, 440, keys[i], i == 2 ? tealLt : white, 14, true);
        drawLabel(hdc, cx, 462, what[i], grey, 13, false);
    }

    // ---- Right: Forms & Guardians panel ----
    const int px = 548, py = 96, pw = 428, ph = 388;
    fillBox(hdc, px, py, pw, ph, RGB(15, 23, 42), line);
    drawLabel(hdc, px + 20, py + 14, "Forms & Guardians", white, 17, true);
    drawLabel(hdc, px + pw - 100, py + 18, "Live Sprites", grey, 13, false);
    fillSolid(hdc, px + 1, py + 48, pw - 2, 1, line);

    const int cw = 188, ch = 150;
    const int cx0 = px + 20, cx1 = px + 20 + cw + 12;
    const int cy0 = py + 64, cy1 = py + 64 + ch + 12;
    float anim = timer * 3.0f;

    // Human
    drawCard(hdc, cx0, cy0, cw, ch);
    drawPlayer(win, static_cast<float>(cx0 + 82), static_cast<float>(cy0 + 16), false, true, anim);
    drawLabel(hdc, cx0 + 12, cy0 + 60, "Human Form", amber, 16, true);
    drawLabel(hdc, cx0 + 12, cy0 + 86,  "Crisp jump, real gravity.", grey, 12, false);
    drawLabel(hdc, cx0 + 12, cy0 + 104, "Immune to astral traps", grey, 12, false);
    drawLabel(hdc, cx0 + 12, cy0 + 122, "and Wraiths.", grey, 12, false);

    // Soul
    drawCard(hdc, cx1, cy0, cw, ch);
    drawPlayer(win, static_cast<float>(cx1 + 82), static_cast<float>(cy0 + 16), true, true, anim);
    drawLabel(hdc, cx1 + 12, cy0 + 60, "Soul Form", tealLt, 16, true);
    drawLabel(hdc, cx1 + 12, cy0 + 86,  "Float up, phase through", grey, 12, false);
    drawLabel(hdc, cx1 + 12, cy0 + 104, "barriers & spikes.", grey, 12, false);
    drawLabel(hdc, cx1 + 12, cy0 + 122, "Drains Soul Energy.", grey, 12, false);

    // Iron Sentinel
    drawCard(hdc, cx0, cy1, cw, ch);
    drawSentinel(win, static_cast<float>(cx0 + 80), static_cast<float>(cy1 + 16), true, anim);
    drawLabel(hdc, cx0 + 12, cy1 + 60, "Iron Sentinel", RGB(226, 232, 240), 16, true);
    drawLabel(hdc, cx0 + 12, cy1 + 90,  "Harms Human", RGB(251, 191, 36), 13, false);
    drawLabel(hdc, cx0 + 12, cy1 + 112, "Soul phases through.", grey, 12, false);

    // Wraith Stalker
    drawCard(hdc, cx1, cy1, cw, ch);
    drawWraith(win, static_cast<float>(cx1 + 80), static_cast<float>(cy1 + 16), true, anim);
    drawLabel(hdc, cx1 + 12, cy1 + 60, "Wraith Stalker", RGB(226, 232, 240), 16, true);
    drawLabel(hdc, cx1 + 12, cy1 + 90,  "Harms Soul", RGB(232, 121, 249), 13, false);
    drawLabel(hdc, cx1 + 12, cy1 + 112, "Human is safe.", grey, 12, false);
}

// ---------------------------------------------------------------------------
// UML diagram screen helpers
// ---------------------------------------------------------------------------
static int umlBox(HDC hdc, int x, int y, int w, const char* stereo, const char* title,
                  COLORREF color, const char* const* rows, int n, int attrCount) {
    int headerH = stereo ? 38 : 26;
    int h = headerH + n * 16 + 8;
    fillBox(hdc, x, y, w, h, RGB(15, 23, 42), color);
    fillSolid(hdc, x + 1, y + 1, w - 2, headerH - 1, RGB(22, 32, 54));
    int ty = y + 4;
    if (stereo) {
        drawLabel(hdc, x + 8, y + 3, stereo, RGB(96, 165, 250), 11, false);
        ty = y + 16;
    }
    drawLabel(hdc, x + 8, ty, title, color, 15, true);
    fillSolid(hdc, x + 1, y + headerH, w - 2, 1, color);
    for (int i = 0; i < n; i++) {
        drawLabel(hdc, x + 8, y + headerH + 4 + i * 16, rows[i], RGB(203, 213, 225), 12, false);
    }
    if (attrCount > 0 && attrCount < n) {
        fillSolid(hdc, x + 1, y + headerH + 2 + attrCount * 16, w - 2, 1, RGB(51, 65, 85));
    }
    return h;
}

static void umlLine(HDC hdc, int x1, int y1, int x2, int y2, COLORREF color, bool dashed) {
    HPEN pen = CreatePen(dashed ? PS_DASH : PS_SOLID, 1, color);
    HGDIOBJ op = SelectObject(hdc, pen);
    MoveToEx(hdc, x1, y1, nullptr);
    LineTo(hdc, x2, y2);
    SelectObject(hdc, op);
    DeleteObject(pen);
}

// Arrow head: tip at (x, y); (dx, dy) points AWAY from the tip along the line.
// diamond=false -> hollow inheritance triangle, diamond=true -> composition/aggregation diamond.
static void umlHead(HDC hdc, int x, int y, int dx, int dy, bool diamond, bool filled, COLORREF color) {
    int px = -dy, py = dx; // perpendicular
    POINT pts[4];
    int n;
    if (diamond) {
        pts[0] = { x, y };
        pts[1] = { x + dx * 8 + px * 5, y + dy * 8 + py * 5 };
        pts[2] = { x + dx * 16, y + dy * 16 };
        pts[3] = { x + dx * 8 - px * 5, y + dy * 8 - py * 5 };
        n = 4;
    } else {
        pts[0] = { x, y };
        pts[1] = { x + dx * 14 + px * 8, y + dy * 14 + py * 8 };
        pts[2] = { x + dx * 14 - px * 8, y + dy * 14 - py * 8 };
        n = 3;
    }
    HBRUSH brush = CreateSolidBrush(filled ? color : RGB(7, 11, 20));
    HPEN pen = CreatePen(PS_SOLID, 1, color);
    HGDIOBJ ob = SelectObject(hdc, brush);
    HGDIOBJ op = SelectObject(hdc, pen);
    Polygon(hdc, pts, n);
    SelectObject(hdc, ob);
    SelectObject(hdc, op);
    DeleteObject(brush);
    DeleteObject(pen);
}

void EngineSprites::drawUmlScreen(EngineWindow& win) {
    HDC hdc = win.getDC();
    if (!hdc) return;

    const COLORREF teal   = RGB(45, 212, 191);
    const COLORREF tealLt = RGB(94, 234, 212);
    const COLORREF blue   = RGB(56, 189, 248);
    const COLORREF purple = RGB(167, 139, 250);
    const COLORREF amber  = RGB(245, 158, 11);
    const COLORREF pink   = RGB(232, 121, 249);
    const COLORREF green  = RGB(52, 211, 153);
    const COLORREF red    = RGB(248, 113, 113);
    const COLORREF grey   = RGB(148, 163, 184);

    fillSolid(hdc, 0, 0, win.getWidth(), win.getHeight(), RGB(7, 11, 20));
    drawLabel(hdc, 20, 6, "UML Class Diagram", RGB(241, 245, 249), 18, true);
    drawLabel(hdc, 850, 10, "Esc / Backspace: back to menu", grey, 12, false);

    // ---- Row 1 ----
    const char* posRows[] = { "- x : float", "- y : float", "+ Position(x, y)", "+ getX() / getY()", "+ set(newX, newY)" };
    umlBox(hdc, 20, 34, 170, nullptr, "Position", teal, posRows, 5, 2);

    const char* entRows[] = {
        "# pos : Position  [Composition]", "# w, h : float", "# activeCount : int  (static)",
        "+ update(dt) = 0", "+ draw(win) = 0", "+ getX(), getY(), getW(), getH()", "+ getActiveCount()  (static)"
    };
    umlBox(hdc, 300, 34, 250, "<<abstract>>", "Entity", teal, entRows, 7, 3);

    const char* gwRows[] = {
        "- currentLevel : int, gameWon : bool", "- theme : const GameTheme*  [Aggreg.]",
        "- player : Player, portal : GoalPortal", "- walls / traps / enemies : vector<T*>",
        "+ TOTAL_LEVELS : const int = 5  (static)", "+ loadLevel(n) / clearLevel()", "+ update(win, dt) / draw(win)"
    };
    umlBox(hdc, 700, 34, 300, nullptr, "GameWorld", purple, gwRows, 7, 5);

    // Composition links (filled diamond at the owner's side)
    umlLine(hdc, 190, 70, 284, 70, teal, false);
    umlHead(hdc, 300, 70, -1, 0, true, true, green);
    drawLabel(hdc, 214, 50, "owns (1)", teal, 11, false);
    umlLine(hdc, 684, 70, 550, 70, teal, false);
    umlHead(hdc, 700, 70, -1, 0, true, true, green);
    drawLabel(hdc, 582, 50, "owns 1..*", teal, 11, false);

    // ---- Row 2: Entity children ----
    const int r2 = 232;
    const char* plRows[] = {
        "- soulForm, energy : ...", "- deathCount : int  (static)", "+ respawn()  [overload]",
        "+ respawn(x, y)  [overload]", "+ transform() / move()", "+ die()"
    };
    umlBox(hdc, 12, r2, 190, nullptr, "Player", amber, plRows, 6, 2);

    const char* waRows[] = { "- spiritOnly : bool", "- theme : const GameTheme*", "+ blocksPlayer(isSoul)", "+ update / draw override" };
    umlBox(hdc, 214, r2, 190, nullptr, "Wall", tealLt, waRows, 4, 2);

    const char* trRows[] = { "- astral : bool", "+ hurtsPlayer(isSoul)", "+ update / draw override" };
    umlBox(hdc, 416, r2, 190, nullptr, "Trap", pink, trRows, 3, 1);

    const char* gpRows[] = { "- pulseTimer : float", "+ setPosition(x, y)", "+ update / draw override" };
    umlBox(hdc, 618, r2, 190, nullptr, "GoalPortal", green, gpRows, 3, 1);

    const char* enRows[] = { "# vx, minX, maxX : float", "# animTimer : float", "+ hurtsPlayer(s) = 0", "+ update(dt) override" };
    umlBox(hdc, 820, r2, 190, "<<abstract>>", "Enemy", red, enRows, 4, 2);

    // Inheritance: Entity -> children
    umlHead(hdc, 425, 192, 0, 1, false, false, blue);
    umlLine(hdc, 425, 206, 425, 220, blue, false);
    umlLine(hdc, 107, 220, 915, 220, blue, false);
    const int cx2[5] = { 107, 309, 511, 713, 915 };
    for (int i = 0; i < 5; i++) umlLine(hdc, cx2[i], 220, cx2[i], r2, blue, false);

    // ---- Row 3 ----
    const int r3 = 410;
    const char* maRows[] = { "Shows TitleScreen, then game loop", "Owns EngineWindow & GameWorld", "Tests static, overload, Enemy*" };
    umlBox(hdc, 20, r3, 270, nullptr, "main()  -  main.cpp", grey, maRows, 3, 0);
    umlLine(hdc, 107, 362, 107, r3, grey, true);   // main uses Player (dashed)

    const char* thRows[] = { "- bgColor, wallFill : COLORREF", "- wallBorder, wallAccent", "+ getBgColor() / getWallFill()" };
    umlBox(hdc, 330, r3, 210, nullptr, "GameTheme (library)", amber, thRows, 3, 2);

    // Aggregation: Wall uses theme*
    umlHead(hdc, 309, 330, 0, 1, true, false, amber);
    umlLine(hdc, 309, 346, 309, 392, amber, false);
    umlLine(hdc, 309, 392, 435, 392, amber, false);
    umlLine(hdc, 435, 392, 435, r3, amber, false);
    drawLabel(hdc, 316, 374, "uses theme*", amber, 11, false);

    const char* isRows[] = { "+ hurtsPlayer(s) -> !s", "+ draw(win) override", "Harms Human only" };
    umlBox(hdc, 700, r3, 150, nullptr, "IronSentinel", amber, isRows, 3, 0);
    const char* wsRows[] = { "+ hurtsPlayer(s) -> s", "+ draw(win) override", "Harms Soul only" };
    umlBox(hdc, 860, r3, 150, nullptr, "WraithStalker", pink, wsRows, 3, 0);

    // Inheritance: Enemy -> sentinels
    umlHead(hdc, 915, 342, 0, 1, false, false, blue);
    umlLine(hdc, 915, 356, 915, 372, blue, false);
    umlLine(hdc, 775, 372, 935, 372, blue, false);
    umlLine(hdc, 775, 372, 775, r3, blue, false);
    umlLine(hdc, 935, 372, 935, r3, blue, false);

    // TitleScreen (not an Entity): menu that owns an EngineSourceViewer
    const char* tsRows[] = { "- page, selected", "- sourceViewer", "+ update / draw" };
    umlBox(hdc, 550, r3, 142, nullptr, "TitleScreen", purple, tsRows, 3, 2);

    // ---- Library band ----
    {
        HPEN pen = CreatePen(PS_DASH, 1, RGB(71, 85, 105));
        HGDIOBJ op = SelectObject(hdc, pen);
        HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, 12, 506, 1012, 570);
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(pen);
    }
    drawLabel(hdc, 24, 508, "CUSTOM ENGINE LIBRARY  (lib/SoulShiftEngine.hpp + .cpp)", grey, 11, true);
    const char* libName[4] = { "EngineWindow", "EnginePhysics  (static)", "EngineSprites  (static)", "EngineLevels  (static)" };
    const char* libText[4] = {
        "Win32 window, keyboard, double buffer", "movement, collisions, form shifting",
        "pixel sprites, HUD, title & UML", "5 level maps + color themes"
    };
    for (int i = 0; i < 4; i++) {
        int x = 24 + i * 246;
        fillBox(hdc, x, 524, 234, 40, RGB(15, 23, 42), RGB(51, 65, 85));
        drawLabel(hdc, x + 8, 526, libName[i], RGB(226, 232, 240), 13, true);
        drawLabel(hdc, x + 8, 545, libText[i], grey, 11, false);
    }
}

// ============================================================================
// 3b. EngineSourceViewer Implementation (in-game C++ source browser)
// ============================================================================

static bool readTextFile(const std::string& path, std::vector<std::string>& out) {
    // Look next to the exe first, then in a few likely folders, then the current directory.
    std::string exeDir;
    char exe[MAX_PATH];
    DWORD n = GetModuleFileNameA(nullptr, exe, MAX_PATH);
    if (n > 0 && n < MAX_PATH) {
        exeDir = exe;
        size_t slash = exeDir.find_last_of("\\/");
        exeDir = (slash == std::string::npos) ? "" : exeDir.substr(0, slash + 1);
    }
    const char* prefixes[] = { "", "cpp/", "../", "../cpp/" };
    std::vector<std::string> candidates;
    for (int i = 0; i < 4; i++) candidates.push_back(exeDir + prefixes[i] + path);
    for (int i = 0; i < 4; i++) candidates.push_back(std::string(prefixes[i]) + path);

    for (size_t c = 0; c < candidates.size(); c++) {
        FILE* f = std::fopen(candidates[c].c_str(), "rb");
        if (!f) continue;
        std::string line;
        int ch;
        while ((ch = std::fgetc(f)) != EOF) {
            if (ch == '\r') continue;
            if (ch == '\n') { out.push_back(line); line.clear(); }
            else if (ch == '\t') line += "    ";
            else line += static_cast<char>(ch);
        }
        if (!line.empty()) out.push_back(line);
        std::fclose(f);
        return true;
    }
    return false;
}

EngineSourceViewer::EngineSourceViewer() : current(0), scroll(0), accum(0.0f), loaded(false) {}

int EngineSourceViewer::maxScroll() const {
    if (files.empty()) return 0;
    int total = static_cast<int>(files[current].lines.size());
    return total > VISIBLE_LINES ? total - VISIBLE_LINES : 0;
}

void EngineSourceViewer::clampScroll() {
    if (scroll > maxScroll()) scroll = maxScroll();
    if (scroll < 0) scroll = 0;
}

void EngineSourceViewer::loadFiles() {
    if (loaded) return;
    static const char* names[10] = {
        "Foundation.hpp", "Obstacles.hpp", "Enemies.hpp", "Player.hpp", "GameManagers.hpp",
        "main.cpp", "OOP_GUIDE.txt",
        "lib/SoulShiftEngine.hpp", "lib/SoulShiftEngine.cpp", "build.bat"
    };
    static const char* roles[10] = {
        "Position, Entity", "Wall, Trap", "Enemy, IronSentinel, WraithStalker", "GoalPortal, Player",
        "GameWorld, TitleScreen",
        "main() & game loop", "Talking points for each OOP idea",
        "Custom library header", "Custom library code", "Windows g++ compile script"
    };
    for (int i = 0; i < 10; i++) {
        SourceFile f;
        f.path = names[i];
        f.role = roles[i];
        f.found = readTextFile(f.path, f.lines);
        files.push_back(f);
    }
    current = 0;
    scroll = 0;
    loaded = true;
}

void EngineSourceViewer::update(const EngineWindow& win, float dt) {
    if (files.empty()) return;

    // Switch file: Left / Right / Tab / number keys 1-9 and 0
    int next = current;
    int count = static_cast<int>(files.size());
    if (win.justPressed(VK_RIGHT) || win.justPressed(VK_TAB)) next = (current + 1) % count;
    if (win.justPressed(VK_LEFT)) next = (current + count - 1) % count;
    for (int i = 0; i < count; i++) {
        if (win.justPressed(i < 9 ? '1' + i : '0')) next = i;
    }
    if (next != current) {
        current = next;
        scroll = 0;
        accum = 0.0f;
    }

    // Scroll: tap = one line, hold = keeps scrolling
    int dir = 0;
    if (win.isKeyDown(VK_DOWN)) dir += 1;
    if (win.isKeyDown(VK_UP))   dir -= 1;
    if (dir != 0) accum += dir * dt * 30.0f;
    else accum = 0.0f;
    int whole = static_cast<int>(accum);
    if (whole != 0) {
        scroll += whole;
        accum -= static_cast<float>(whole);
    }
    if (win.justPressed(VK_DOWN)) scroll += 1;
    if (win.justPressed(VK_UP))   scroll -= 1;

    if (win.justPressed(VK_NEXT))  scroll += VISIBLE_LINES - 2;
    if (win.justPressed(VK_PRIOR)) scroll -= VISIBLE_LINES - 2;
    if (win.justPressed(VK_HOME))  scroll = 0;
    if (win.justPressed(VK_END))   scroll = maxScroll();
    clampScroll();
}

void EngineSourceViewer::draw(EngineWindow& win) const {
    HDC hdc = win.getDC();
    if (!hdc || files.empty()) return;

    const COLORREF grey = RGB(148, 163, 184);
    const COLORREF line = RGB(30, 41, 59);

    fillSolid(hdc, 0, 0, win.getWidth(), win.getHeight(), RGB(7, 11, 20));
    drawLabel(hdc, 24, 10, "C++ Source", RGB(241, 245, 249), 22, true);
    drawLabel(hdc, 24, 42, "Up / Down / PgUp / PgDn: scroll     Left / Right or 1-0: switch file     Esc: back",
              grey, 12, false);

    // ---- File list ----
    fillBox(hdc, 16, 66, 252, 494, RGB(15, 23, 42), line);
    for (size_t i = 0; i < files.size(); i++) {
        int y = 74 + static_cast<int>(i) * 46;
        bool sel = (static_cast<int>(i) == current);
        fillBox(hdc, 24, y, 236, 40, sel ? RGB(19, 78, 74) : RGB(10, 16, 30),
                sel ? RGB(94, 234, 212) : line);
        char num[8];
        std::snprintf(num, sizeof(num), "%d", static_cast<int>(i) + 1);
        drawLabel(hdc, 32, y + 4, num, grey, 13, true);
        drawLabel(hdc, 50, y + 4, files[i].path.c_str(), sel ? RGB(94, 234, 212) : RGB(226, 232, 240), 13, true);
        drawLabel(hdc, 50, y + 22, files[i].found ? files[i].role.c_str() : "(file not found)",
                  files[i].found ? grey : RGB(248, 113, 113), 11, false);
    }

    // ---- Code panel ----
    fillBox(hdc, 280, 66, 728, 494, RGB(6, 10, 20), line);
    const SourceFile& f = files[current];
    drawLabel(hdc, 294, 72, ("cpp/" + f.path).c_str(), grey, 13, true);
    fillSolid(hdc, 281, 98, 726, 1, line);

    if (!f.found) {
        drawLabel(hdc, 294, 120, "Could not find this file.", RGB(248, 113, 113), 16, true);
        drawLabel(hdc, 294, 148, "Keep SoulShift.exe in the same folder as the .cpp / .hpp files", grey, 14, false);
        drawLabel(hdc, 294, 168, "(the cpp folder) so the source can be shown here.", grey, 14, false);
        return;
    }

    int total = static_cast<int>(f.lines.size());
    char info[64];
    int lastShown = scroll + VISIBLE_LINES < total ? scroll + VISIBLE_LINES : total;
    std::snprintf(info, sizeof(info), "Lines %d-%d of %d", total ? scroll + 1 : 0, lastShown, total);
    drawLabel(hdc, 860, 74, info, grey, 12, false);

    int saved = SaveDC(hdc);
    IntersectClipRect(hdc, 282, 100, 996, 558);
    HFONT font = CreateFontA(
        15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        FIXED_PITCH | FF_MODERN, "Consolas"
    );
    SelectObject(hdc, font);
    SetBkMode(hdc, TRANSPARENT);
    for (int i = 0; i < VISIBLE_LINES; i++) {
        int ln = scroll + i;
        if (ln >= total) break;
        int y = 104 + i * 17;

        char num[16];
        std::snprintf(num, sizeof(num), "%4d", ln + 1);
        SetTextColor(hdc, RGB(71, 85, 105));
        TextOutA(hdc, 292, y, num, static_cast<int>(std::strlen(num)));

        const std::string& text = f.lines[ln];
        size_t first = text.find_first_not_of(' ');
        COLORREF color = RGB(226, 232, 240);
        if (first != std::string::npos) {
            if (text.compare(first, 2, "//") == 0) color = RGB(110, 160, 120);
            else if (text[first] == '#') color = RGB(244, 114, 182);
        }
        SetTextColor(hdc, color);
        TextOutA(hdc, 338, y, text.c_str(), static_cast<int>(text.size()));
    }
    RestoreDC(hdc, saved);
    DeleteObject(font);

    // Scrollbar
    const int trackY = 102, trackH = 454;
    fillSolid(hdc, 1000, trackY, 4, trackH, RGB(15, 23, 42));
    int ms = maxScroll();
    if (ms > 0) {
        int thumbH = trackH * VISIBLE_LINES / total;
        if (thumbH < 24) thumbH = 24;
        int thumbY = trackY + (trackH - thumbH) * scroll / ms;
        fillSolid(hdc, 1000, thumbY, 4, thumbH, RGB(94, 234, 212));
    }
}

// ============================================================================
// 4. EngineLevels Implementation (The 5 Simple Levels)
// ============================================================================

const GameTheme* EngineLevels::getTheme(int levelNum) {
    static const GameTheme themes[5] = {
        GameTheme(RGB(11, 19, 34), RGB(39, 53, 73), RGB(71, 85, 105), RGB(56, 189, 248)),
        GameTheme(RGB(11, 17, 30), RGB(40, 52, 72), RGB(71, 85, 105), RGB(94, 234, 212)),
        GameTheme(RGB(13, 20, 28), RGB(45, 55, 72), RGB(82, 96, 113), RGB(251, 191, 36)),
        GameTheme(RGB(16, 18, 34), RGB(47, 53, 78), RGB(86, 95, 130), RGB(129, 140, 248)),
        GameTheme(RGB(13, 12, 29), RGB(43, 40, 72), RGB(85, 79, 133), RGB(45, 212, 191))
    };
    int idx = levelNum - 1;
    if (idx < 0) idx = 0;
    if (idx > 4) idx = 4;
    return &themes[idx];
}

const char* EngineLevels::getLevelTitle(int levelNum) {
    static const char* titles[5] = {
        "The Awakening",
        "Spikes & Barriers",
        "Astral Shadows",
        "Twin Guardians",
        "The Final Sanctum"
    };
    int idx = levelNum - 1;
    if (idx < 0) idx = 0;
    if (idx > 4) idx = 4;
    return titles[idx];
}

void EngineLevels::buildLevel(int levelNum,
                              const GameTheme* theme,
                              std::vector<Wall*>& walls,
                              std::vector<Trap*>& traps,
                              std::vector<Enemy*>& enemies,
                              GoalPortal& portal,
                              float& spawnX,
                              float& spawnY) {
    static const char* maps[5][18] = {
        // Level 1: The Awakening
        {
            "################################",
            "#...........#..................#",
            "#...........#..................#",
            "#...........#..................#",
            "#...........#..................#",
            "#...........#..................#",
            "#...........#..................#",
            "#...........#..................#",
            "#...........#..................#",
            "#...........#..................#",
            "#...........#..................#",
            "#...........B..................#",
            "#...........B........###.......#",
            "#...........B..................#",
            "#.....###...B..................#",
            "#.P.........B................G.#",
            "################################",
            "################################"
        },
        // Level 2: Spikes & Barriers
        {
            "################################",
            "#...............#..............#",
            "#...............#..............#",
            "#...............#..............#",
            "#...............#..............#",
            "#...............#..............#",
            "#...............#..............#",
            "#...............#..............#",
            "#...............#..............#",
            "#...............#..............#",
            "#...............#.......####..G#",
            "#...............B.......########",
            "#...............B..............#",
            "#.........####..B..............#",
            "#...............B..............#",
            "#.P...^^^.......B...^^^........#",
            "################################",
            "################################"
        },
        // Level 3: Astral Shadows
        {
            "################################",
            "#..........#.........#.........#",
            "#..........#.........#.........#",
            "#..........#.........#.........#",
            "#..........#.........#.........#",
            "#..........#.........#.........#",
            "#..........#.........#.........#",
            "#..........#.........#.........#",
            "#..........#.........#.........#",
            "#..........#.........#.........#",
            "#..........#.........B.........#",
            "#..........B.........B.........#",
            "#..........B.........B........G#",
            "#..........B.........B....######",
            "#..........B.........B.........#",
            "#.P..A.A...B..A..^^..B..A.A....#",
            "################################",
            "################################"
        },
        // Level 4: Twin Guardians
        {
            "################################",
            "#..............#...............#",
            "#..............#...............#",
            "#..............#...............#",
            "#..............#...............#",
            "#..............#...............#",
            "#..............#...............#",
            "#..............#...............#",
            "#..............#...............#",
            "#..............#...............#",
            "#..............#...............#",
            "#..............B...............#",
            "#..............B...............#",
            "#..............B...............#",
            "#..............B...............#",
            "#.P.....S......B.......W......G#",
            "################################",
            "################################"
        },
        // Level 5: The Final Sanctum
        {
            "################################",
            "#.............#................#",
            "#.............#................#",
            "#.............#................#",
            "#.............#................#",
            "#.............#................#",
            "#.............#................#",
            "#.............B................#",
            "#.............B................#",
            "#.G....A......B......W.........#",
            "##########################.....#",
            "#...............B..............#",
            "#...............B.........####.#",
            "#...............B..............#",
            "#...............B...####.......#",
            "#.P...S..^^^....B..............#",
            "################################",
            "################################"
        }
    };

    int idx = levelNum - 1;
    if (idx < 0) idx = 0;
    if (idx > 4) idx = 4;

    const float T = 32.0f;
    for (int r = 0; r < 18; r++) {
        for (int c = 0; c < 32; c++) {
            char ch = maps[idx][r][c];
            float tx = c * T;
            float ty = r * T;

            if (ch == '#') {
                walls.push_back(new Wall(tx, ty, false, theme));
            } else if (ch == 'B') {
                walls.push_back(new Wall(tx, ty, true, theme));
            } else if (ch == '^') {
                traps.push_back(new Trap(tx, ty, false));
            } else if (ch == 'A') {
                traps.push_back(new Trap(tx, ty, true));
            } else if (ch == 'P') {
                spawnX = tx + 5.0f;
                spawnY = ty + 2.0f;
            } else if (ch == 'G') {
                portal.setPosition(tx, ty);
            } else if (ch == 'S') {
                int lc = c, rc = c;
                while (lc - 1 >= 0 && maps[idx][r][lc - 1] != '#' && maps[idx][r][lc - 1] != 'B' &&
                       maps[idx][r][lc - 1] != '^' && maps[idx][r + 1][lc - 1] == '#') lc--;
                while (rc + 1 < 32 && maps[idx][r][rc + 1] != '#' && maps[idx][r][rc + 1] != 'B' &&
                       maps[idx][r][rc + 1] != '^' && maps[idx][r + 1][rc + 1] == '#') rc++;
                enemies.push_back(new IronSentinel(tx + 2.0f, ty + 2.0f, lc * T + 2.0f, rc * T + 2.0f));
            } else if (ch == 'W') {
                int lc = c, rc = c;
                while (lc - 1 >= 0 && maps[idx][r][lc - 1] != '#' && maps[idx][r][lc - 1] != 'B' && c - (lc - 1) <= 4) lc--;
                while (rc + 1 < 32 && maps[idx][r][rc + 1] != '#' && maps[idx][r][rc + 1] != 'B' && (rc + 1) - c <= 4) rc++;
                enemies.push_back(new WraithStalker(tx + 2.0f, ty + 2.0f, lc * T + 2.0f, rc * T + 2.0f));
            }
        }
    }
}
