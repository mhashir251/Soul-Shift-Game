#pragma once
// ============================================================================
// FILE 2 of 5  -  Obstacles.hpp
// THEME: "The level's obstacles" - fixed objects that block or hurt the player.
//   Wall (Aggregation + Polymorphism), Trap (Inheritance + Polymorphism)
// ============================================================================

#include "Foundation.hpp"

// ----------------------------------------------------------------------------
// 3. INHERITANCE + AGGREGATION + POLYMORPHISM: WALL
// Solid walls block both forms; Spirit Barriers block Human but let Soul pass.
// ----------------------------------------------------------------------------
class Wall : public Entity {
private:
    bool spiritOnly;            // True = cyan Spirit Barrier, False = solid stone
    const GameTheme* theme;     // Aggregation: borrows shared theme (does NOT own it)

public:
    Wall(float x, float y, bool isSpirit, const GameTheme* sharedTheme)
        : Entity(x, y, 32.0f, 32.0f), spiritOnly(isSpirit), theme(sharedTheme) {}

    // Decide whether this wall blocks the player based on current form
    bool blocksPlayer(bool isSoul) const {
        if (spiritOnly) {
            return !isSoul;     // Spirit Barrier blocks Human, lets Soul phase through
        }
        return true;            // Normal stone wall blocks everyone
    }

    void update(float) override {} // Walls do not move

    void draw(EngineWindow& win) const override {
        EngineSprites::drawWall(win, getX(), getY(), spiritOnly, theme);
    }
};


// ----------------------------------------------------------------------------
// 4. INHERITANCE + POLYMORPHISM: TRAP
// Floor spikes hurt Human Form; Astral traps hurt Soul Form.
// ----------------------------------------------------------------------------
class Trap : public Entity {
private:
    bool astral; // False = Steel Spike, True = Purple Astral Trap

public:
    Trap(float x, float y, bool isAstral)
        : Entity(x, y, 32.0f, 32.0f), astral(isAstral) {}

    // Match hazard against player's current form
    bool hurtsPlayer(bool isSoul) const {
        if (astral) {
            return isSoul;      // Astral traps harm Soul Form only
        }
        return !isSoul;         // Spikes harm Human Form only
    }

    void update(float) override {}

    void draw(EngineWindow& win) const override {
        EngineSprites::drawTrap(win, getX(), getY(), astral);
    }
};
