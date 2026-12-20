#pragma once
// ============================================================================
// FILE 5 of 5  -  GameManagers.hpp
// THEME: "The managers" - classes that OWN objects and run the game flow.
//   GameWorld (Composition + Aggregation), TitleScreen (Composition)
//
// This is the top file of the project: it pulls in the other four class
// files, so main.cpp and the library only need to include this one.
//   Foundation -> Obstacles -> Enemies -> Player -> GameManagers
// ============================================================================

#include "Foundation.hpp"   // Position, Entity
#include "Obstacles.hpp"    // Wall, Trap
#include "Enemies.hpp"      // Enemy, IronSentinel, WraithStalker
#include "Player.hpp"       // GoalPortal, Player
#include <vector>

// ----------------------------------------------------------------------------
// 8. GAME WORLD CLASS (Composition + Aggregation)
// Owns the Player, GoalPortal, Walls, Traps, and Enemies, and runs the 5 levels.
// ----------------------------------------------------------------------------
class GameWorld {
private:
    int currentLevel;
    bool gameWon;
    const GameTheme* theme;     // Aggregation: borrowed pointer from EngineLevels

    // Composition: GameWorld owns Player, Portal, and all dynamic entities
    Player player;
    GoalPortal portal;
    std::vector<Wall*> walls;
    std::vector<Trap*> traps;
    std::vector<Enemy*> enemies;

public:
    static const int TOTAL_LEVELS = 5;

    GameWorld() : currentLevel(1), gameWon(false), theme(nullptr) {
        loadLevel(1); // Start on Level 1
    }

    ~GameWorld() {
        clearLevel(); // Destructor frees all owned objects (no memory leaks)
    }

    void clearLevel() {
        for (size_t i = 0; i < walls.size(); i++)   delete walls[i];
        for (size_t i = 0; i < traps.size(); i++)   delete traps[i];
        for (size_t i = 0; i < enemies.size(); i++) delete enemies[i];
        walls.clear();
        traps.clear();
        enemies.clear();
    }

    void loadLevel(int levelNum) {
        clearLevel();
        currentLevel = levelNum;
        gameWon = false;

        theme = EngineLevels::getTheme(levelNum); // Aggregation
        float sx = 64.0f, sy = 480.0f;
        EngineLevels::buildLevel(levelNum, theme, walls, traps, enemies, portal, sx, sy);
        player.respawn(sx, sy); // Overloaded respawn sets new start position
    }

    void update(EngineWindow& win, float dt) {
        // Press R to restart the current level
        if (win.justPressed('R')) loadLevel(currentLevel);
        if (gameWon) return;

        // Step 1: Shift between Human and Soul form (Shift or E)
        if (win.justPressed('E') || win.justPressed(VK_SHIFT)) {
            player.transform(walls);
        }

        // Step 2: Move player using physics & wall collisions
        player.move(win, dt, walls);

        // Step 3: Update all enemies and the portal (Polymorphism)
        for (size_t i = 0; i < enemies.size(); i++) {
            enemies[i]->update(dt);
        }
        portal.update(dt);

        // Step 4: Check Traps (did player touch a trap that hurts their form?)
        for (size_t i = 0; i < traps.size(); i++) {
            if (traps[i]->hurtsPlayer(player.isSoulForm()) &&
                EnginePhysics::overlaps(player, *traps[i], 4.0f)) {
                player.die();
                return;
            }
        }

        // Step 5: Check Enemies (did player touch an enemy that hurts their form?)
        for (size_t i = 0; i < enemies.size(); i++) {
            if (enemies[i]->hurtsPlayer(player.isSoulForm()) &&
                EnginePhysics::overlaps(player, *enemies[i], 4.0f)) {
                player.die();
                return;
            }
        }

        // Step 6: Check Goal Portal (advance to next level or win after Level 5!)
        if (EnginePhysics::overlaps(player, portal)) {
            if (currentLevel < TOTAL_LEVELS) {
                loadLevel(currentLevel + 1);
            } else {
                gameWon = true;
            }
        }
    }

    void draw(EngineWindow& win) const {
        win.clear(theme);

        // Polymorphic rendering: every object draws itself
        for (size_t i = 0; i < walls.size(); i++)   walls[i]->draw(win);
        for (size_t i = 0; i < traps.size(); i++)   traps[i]->draw(win);
        for (size_t i = 0; i < enemies.size(); i++) enemies[i]->draw(win);
        portal.draw(win);
        player.draw(win);

        // Custom library renders the HUD (level title, form, energy, deaths)
        EngineSprites::drawHud(
            win, currentLevel, TOTAL_LEVELS,
            player.isSoulForm(), player.getEnergy(),
            Player::getDeathCount(), gameWon,
            EngineLevels::getLevelTitle(currentLevel)
        );
    }
};


// ----------------------------------------------------------------------------
// 11. TITLE SCREEN (Encapsulation + Composition)
// Menu with three choices: Play, C++ Source, UML Diagram.
// Owns an EngineSourceViewer (Composition) used by the "C++ Source" page.
// ----------------------------------------------------------------------------
class TitleScreen {
public:
    enum Page { PAGE_MENU, PAGE_SOURCE, PAGE_UML };

private:
    static const int MENU_COUNT = 3;   // 0 = Play, 1 = C++ Source, 2 = UML Diagram

    float timer;
    bool startRequested;
    int selected;
    Page page;
    EngineSourceViewer sourceViewer;   // Composition: the title screen owns its viewer

    void openPage(Page p) {
        page = p;
        if (p == PAGE_SOURCE) sourceViewer.loadFiles();
    }

public:
    TitleScreen() : timer(0.0f), startRequested(false), selected(0), page(PAGE_MENU) {}

    bool wantsToStart() const { return startRequested; }
    bool isOnSubPage() const { return page != PAGE_MENU; }

    void update(EngineWindow& win, float dt) {
        timer += dt;

        if (page == PAGE_MENU) {
            if (win.justPressed(VK_RIGHT) || win.justPressed('D'))
                selected = (selected + 1) % MENU_COUNT;
            if (win.justPressed(VK_LEFT) || win.justPressed('A'))
                selected = (selected + MENU_COUNT - 1) % MENU_COUNT;

            if (win.justPressed('C')) {
                openPage(PAGE_SOURCE);
            } else if (win.justPressed('U')) {
                openPage(PAGE_UML);
            } else if (win.justPressed(VK_RETURN)) {
                if (selected == 0)      startRequested = true;
                else if (selected == 1) openPage(PAGE_SOURCE);
                else                    openPage(PAGE_UML);
            }
        } else {
            if (win.justPressed(VK_ESCAPE) || win.justPressed(VK_BACK)) {
                page = PAGE_MENU;
            } else if (page == PAGE_SOURCE) {
                sourceViewer.update(win, dt);
            }
        }
    }

    void draw(EngineWindow& win) const {
        if (page == PAGE_MENU)        EngineSprites::drawTitleScreen(win, timer, selected);
        else if (page == PAGE_UML)    EngineSprites::drawUmlScreen(win);
        else                          sourceViewer.draw(win);
    }
};
