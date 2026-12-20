#include <iostream>
#include "GameManagers.hpp"

// Initialize static class members (shared across all objects of each class)
int Entity::activeCount = 0;
int Player::deathCount = 0;

int main() {
    using namespace std;   // std:: prefix not needed inside main()

    cout << "=====================================================\n";
    cout << "  SOUL SHIFT - C++ OOP INITIALIZATION & PILLARS LOG  \n";
    cout << "=====================================================\n\n";

    // 1. STATIC MEMBERS: check count before any objects are created
    cout << "[Static] Active Entity objects before start: "
              << Entity::getActiveCount() << "\n";
    cout << "[Static] Total Player deaths so far: "
              << Player::getDeathCount() << "\n\n";

    // 2. ENCAPSULATION & FUNCTION OVERLOADING (Compile-Time Polymorphism)
    Player testPlayer(64.0f, 480.0f);
    cout << "[Object & Encapsulation] Created testPlayer at ("
              << testPlayer.getX() << ", " << testPlayer.getY()
              << "), Energy = " << testPlayer.getEnergy() << "%\n";

    testPlayer.respawn(160.0f, 416.0f); // Overloaded respawn(x, y)
    cout << "[Overloading] testPlayer.respawn(160, 416) moved player to ("
              << testPlayer.getX() << ", " << testPlayer.getY() << ")\n";

    testPlayer.respawn(); // Overloaded respawn()
    cout << "[Overloading] testPlayer.respawn() restored player to ("
              << testPlayer.getX() << ", " << testPlayer.getY() << ")\n\n";

    // 3. ABSTRACTION, INHERITANCE & RUNTIME POLYMORPHISM
    // Base-class pointers (Enemy*) holding two different child-class objects:
    Enemy* sentinel = new IronSentinel(100.0f, 480.0f, 64.0f, 320.0f);
    Enemy* wraith   = new WraithStalker(400.0f, 480.0f, 350.0f, 600.0f);

    cout << "[Inheritance & Polymorphism] Testing Enemy* pointers:\n";
    cout << "  IronSentinel hurts Human? " << (sentinel->hurtsPlayer(false) ? "YES" : "NO")
              << " | hurts Soul? " << (sentinel->hurtsPlayer(true) ? "YES" : "NO") << "\n";
    cout << "  WraithStalker hurts Human? " << (wraith->hurtsPlayer(false) ? "YES" : "NO")
              << " | hurts Soul? " << (wraith->hurtsPlayer(true) ? "YES" : "NO") << "\n";

    delete sentinel;
    delete wraith;
    cout << "[Destructor] Freed temporary test enemies. Active Entities: "
              << Entity::getActiveCount() << "\n\n";

    // 4. COMPOSITION & AGGREGATION:
    // GameWorld owns Player, GoalPortal, Walls, Traps, and Enemies,
    // and borrows a shared GameTheme* from EngineLevels (Aggregation).
    cout << "[Composition] Creating GameWorld (loads Level 1 of "
              << GameWorld::TOTAL_LEVELS << ")...\n";
    GameWorld game;
    cout << "[Composition] GameWorld ready! Active Entities in Level 1: "
              << Entity::getActiveCount() << "\n\n";

    // 5. CUSTOM ENGINE LIBRARY: open window and run the 5-level game loop
    cout << "[Library] Opening EngineWindow (1024 x 576)...\n";
    cout << "Controls: A/D = Move | Space/W = Jump or Float | E/Shift = Transform | R = Restart | Esc = Exit\n";

    EngineWindow window("Soul Shift - Pure OOP C++ (5 Levels)", 1024, 576);

    // Title screen is shown first: Play / C++ Source / UML Diagram.
    TitleScreen title;
    bool onTitle = true;

    while (window.isOpen()) {
        // Esc exits the game, except on the C++ Source / UML pages where it goes back
        window.setEscapeCloses(!(onTitle && title.isOnSubPage()));
        float dt = window.pollEventsAndDeltaTime();

        if (onTitle) {
            title.update(window, dt);
            title.draw(window);
            if (title.wantsToStart()) onTitle = false;
        } else {
            game.update(window, dt);
            game.draw(window);
        }

        window.present();
    }

    cout << "\n[Shutdown] Game closed. Total Player Deaths recorded: "
              << Player::getDeathCount() << "\n";

    return 0;
}
