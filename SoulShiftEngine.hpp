#pragma once

#include <windows.h>
#include <string>
#include <vector>

// Forward declarations of the simple game classes from the class files
class Position;
class Entity;
class Wall;
class Trap;
class Enemy;
class GoalPortal;

// ---------------------------------------------------------------------------
// Custom Library 1: GameTheme
// Holds the color palette for a level (borrowed by GameWorld & Wall).
// ---------------------------------------------------------------------------
class GameTheme {
private:
    COLORREF bgColor;
    COLORREF wallFill;
    COLORREF wallBorder;
    COLORREF wallAccent;

public:
    GameTheme(COLORREF bg, COLORREF fill, COLORREF border, COLORREF accent)
        : bgColor(bg), wallFill(fill), wallBorder(border), wallAccent(accent) {}

    COLORREF getBgColor() const { return bgColor; }
    COLORREF getWallFill() const { return wallFill; }
    COLORREF getWallBorder() const { return wallBorder; }
    COLORREF getWallAccent() const { return wallAccent; }
};

// ---------------------------------------------------------------------------
// Custom Library 2: EngineWindow
// Handles all Win32 window creation, double-buffered GDI graphics, & keyboard.
// ---------------------------------------------------------------------------
class EngineWindow {
private:
    HWND hwnd;
    HDC memDC;
    HBITMAP backBitmap;
    HBITMAP oldBitmap;
    int width;
    int height;
    bool open;
    bool escapeCloses;   // true = pressing Esc closes the window

    LARGE_INTEGER freq;
    LARGE_INTEGER prevCounter;
    bool currKeys[256];
    bool prevKeys[256];

    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

public:
    EngineWindow(const char* title, int w, int h);
    ~EngineWindow();

    bool isOpen() const { return open; }
    void setEscapeCloses(bool v) { escapeCloses = v; }
    float pollEventsAndDeltaTime();

    bool isKeyDown(int vk) const;
    bool justPressed(int vk) const;

    void clear(const GameTheme* theme);
    void present();

    HDC getDC() const { return memDC; }
    int getWidth() const { return width; }
    int getHeight() const { return height; }
};

// ---------------------------------------------------------------------------
// Custom Library 3: EnginePhysics
// Handles movement, jumping, floating, form shifting, enemy patrol, collisions.
// ---------------------------------------------------------------------------
class EnginePhysics {
public:
    // Function Overloading: exact AABB overlap vs. forgiving shrunken hitbox
    static bool overlaps(const Entity& a, const Entity& b);
    static bool overlaps(const Entity& a, const Entity& b, float shrink);

    static void movePlayer(const EngineWindow& win,
                           Position& pos, float w, float h,
                           float& vx, float& vy,
                           bool& soulForm, bool& onGround,
                           float& energy, float& animTimer,
                           float dt, const std::vector<Wall*>& walls);

    static bool shiftPlayerForm(const Position& pos, float w, float h,
                                bool& soulForm, float energy,
                                const std::vector<Wall*>& walls);

    static void patrolEnemy(Position& pos, float& vx,
                            float minX, float maxX,
                            float& animTimer, float dt);
};

// ---------------------------------------------------------------------------
// Custom Library 4: EngineSprites
// Draws crisp 2D GDI sprites for players, walls, traps, enemies, and HUD.
// ---------------------------------------------------------------------------
class EngineSprites {
public:
    static void drawWall(EngineWindow& win, float x, float y, bool spiritOnly, const GameTheme* theme);
    static void drawTrap(EngineWindow& win, float x, float y, bool astral);
    static void drawSentinel(EngineWindow& win, float x, float y, bool facingRight, float animTimer);
    static void drawWraith(EngineWindow& win, float x, float y, bool facingRight, float animTimer);
    static void drawPortal(EngineWindow& win, float x, float y, float pulseTimer);
    static void drawPlayer(EngineWindow& win, float x, float y, bool soulForm, bool facingRight, float animTimer);
    static void drawHud(EngineWindow& win, int currentLevel, int totalLevels,
                        bool soulForm, float energy, int deaths,
                        bool gameWon, const char* levelTitle);
    static void drawTitleScreen(EngineWindow& win, float timer, int selected);
    static void drawUmlScreen(EngineWindow& win);
};

// ---------------------------------------------------------------------------
// Custom Library 6: EngineSourceViewer
// In-game viewer for the project's .hpp/.cpp files (reads them from disk).
// ---------------------------------------------------------------------------
class EngineSourceViewer {
private:
    struct SourceFile {
        std::string path;                 // e.g. "lib/SoulShiftEngine.cpp"
        std::string role;                 // short description shown in the list
        bool found;
        std::vector<std::string> lines;
    };

    std::vector<SourceFile> files;
    int current;      // which file is shown
    int scroll;       // first visible line
    float accum;      // fractional scroll while a key is held
    bool loaded;

    static const int VISIBLE_LINES = 26;

    int maxScroll() const;
    void clampScroll();

public:
    EngineSourceViewer();

    void loadFiles();                              // reads all files once
    void update(const EngineWindow& win, float dt); // keyboard scrolling
    void draw(EngineWindow& win) const;
};

// ---------------------------------------------------------------------------
// Custom Library 5: EngineLevels
// Stores the 5 simple levels and builds all Wall, Trap, Enemy, & Portal objects.
// ---------------------------------------------------------------------------
class EngineLevels {
public:
    static const GameTheme* getTheme(int levelNum);
    static const char* getLevelTitle(int levelNum);
    static void buildLevel(int levelNum,
                           const GameTheme* theme,
                           std::vector<Wall*>& walls,
                           std::vector<Trap*>& traps,
                           std::vector<Enemy*>& enemies,
                           GoalPortal& portal,
                           float& spawnX,
                           float& spawnY);
};
