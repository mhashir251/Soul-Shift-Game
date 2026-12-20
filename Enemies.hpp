#pragma once
// ============================================================================
// FILE 3 of 5  -  Enemies.hpp
// THEME: "The enemies" - moving hazards that patrol the level.
//   Enemy (abstract), IronSentinel, WraithStalker
//   (Abstraction + Inheritance + Runtime Polymorphism)
// ============================================================================

#include "Foundation.hpp"

// ----------------------------------------------------------------------------
// 5. INHERITANCE + RUNTIME POLYMORPHISM: ENEMIES
// Enemy is an abstract parent; IronSentinel & WraithStalker override behavior.
// ----------------------------------------------------------------------------
class Enemy : public Entity {
protected:
    float vx;
    float minX;
    float maxX;
    float animTimer;

public:
    Enemy(float x, float y, float speed, float leftBound, float rightBound)
        : Entity(x, y, 28.0f, 30.0f),
          vx(speed), minX(leftBound), maxX(rightBound), animTimer(0.0f) {}

    // Runtime Polymorphism: each enemy subclass decides which form it harms
    virtual bool hurtsPlayer(bool isSoul) const = 0;

    void update(float dt) override {
        // Custom library handles patrol movement & wall turnarounds
        EnginePhysics::patrolEnemy(pos, vx, minX, maxX, animTimer, dt);
    }
};

// Child Class 1: Iron Sentinel -> Harms Human Form, Soul phases safely
class IronSentinel : public Enemy {
public:
    IronSentinel(float x, float y, float leftBound, float rightBound)
        : Enemy(x, y, 80.0f, leftBound, rightBound) {}

    bool hurtsPlayer(bool isSoul) const override {
        return !isSoul; // Hurts Human only
    }

    void draw(EngineWindow& win) const override {
        EngineSprites::drawSentinel(win, getX(), getY(), vx >= 0.0f, animTimer);
    }
};

// Child Class 2: Wraith Stalker -> Harms Soul Form, safe for Human Form
class WraithStalker : public Enemy {
public:
    WraithStalker(float x, float y, float leftBound, float rightBound)
        : Enemy(x, y, 90.0f, leftBound, rightBound) {}

    bool hurtsPlayer(bool isSoul) const override {
        return isSoul;  // Hurts Soul only
    }

    void draw(EngineWindow& win) const override {
        EngineSprites::drawWraith(win, getX(), getY(), vx >= 0.0f, animTimer);
    }
};
