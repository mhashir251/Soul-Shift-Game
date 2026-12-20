#pragma once
// ============================================================================
// FILE 4 of 5  -  Player.hpp
// THEME: "The hero and the goal" - the objects the player controls / reaches.
//   GoalPortal, Player
//   (Encapsulation + Function Overloading + Static member)
// ============================================================================

#include "Foundation.hpp"
#include <vector>

// ----------------------------------------------------------------------------
// 6. GOAL PORTAL CLASS
// Touching the portal advances the player to the next level.
// ----------------------------------------------------------------------------
class GoalPortal : public Entity {
private:
    float pulseTimer;

public:
    GoalPortal(float x = 0.0f, float y = 0.0f)
        : Entity(x, y, 32.0f, 32.0f), pulseTimer(0.0f) {}

    void setPosition(float x, float y) { pos.set(x, y); }

    void update(float dt) override { pulseTimer += dt; }

    void draw(EngineWindow& win) const override {
        EngineSprites::drawPortal(win, getX(), getY(), pulseTimer);
    }
};


// ----------------------------------------------------------------------------
// 7. PLAYER CLASS
// Demonstrates Inheritance, Encapsulation, Function Overloading, and Static.
// Movement, shifting, death, and respawn delegate details to EnginePhysics.
// ----------------------------------------------------------------------------
class Player : public Entity {
private:
    float spawnX, spawnY;
    float vx, vy;
    bool soulForm;
    bool onGround;
    float energy;
    float animTimer;

    static int deathCount; // Static counter across all deaths

public:
    Player(float x = 64.0f, float y = 480.0f)
        : Entity(x, y, 22.0f, 30.0f),
          spawnX(x), spawnY(y),
          vx(0.0f), vy(0.0f),
          soulForm(false), onGround(false),
          energy(100.0f), animTimer(0.0f) {}

    // Function Overloading (Compile-Time Polymorphism):
    // 1) Respawn at the current level's saved spawn point
    void respawn() {
        pos.set(spawnX, spawnY);
        vx = 0.0f;
        vy = 0.0f;
        soulForm = false;
        energy = 100.0f;
    }

    // 2) Respawn at a brand-new spawn point (used when loading a new level)
    void respawn(float newSpawnX, float newSpawnY) {
        spawnX = newSpawnX;
        spawnY = newSpawnY;
        respawn();
    }

    // Called when player hits a Trap, Enemy, or falls off the map
    void die() {
        deathCount++; // Update static counter
        respawn();    // Immediately reset player to start of level
    }

    // Shift between Human Form and Soul Form using custom library safety check
    void transform(const std::vector<Wall*>& walls) {
        EnginePhysics::shiftPlayerForm(pos, w, h, soulForm, energy, walls);
    }

    // Move, jump/float, and collide with walls using custom physics library
    void move(const EngineWindow& win, float dt, const std::vector<Wall*>& walls) {
        EnginePhysics::movePlayer(win, pos, w, h, vx, vy, soulForm, onGround, energy, animTimer, dt, walls);
    }

    void update(float) override {}

    void draw(EngineWindow& win) const override {
        EngineSprites::drawPlayer(win, getX(), getY(), soulForm, vx >= 0.0f, animTimer);
    }

    // Encapsulated getters
    bool isSoulForm() const { return soulForm; }
    float getEnergy() const { return energy; }
    static int getDeathCount() { return deathCount; }
};
