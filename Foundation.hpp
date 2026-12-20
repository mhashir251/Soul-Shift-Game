#pragma once
// ============================================================================
// FILE 1 of 5  -  Foundation.hpp
// THEME: "The building blocks" - the two classes every other class stands on.
//   Position : small helper class (Composition + Encapsulation)
//   Entity   : abstract base class of every game object (Abstraction + Static)
// ============================================================================

#include "lib/SoulShiftEngine.hpp"

// ----------------------------------------------------------------------------
// 1. COMPOSITION HELPER CLASS
// Every Entity owns a Position object ("has-a" Position).
// Encapsulation: x and y are private and accessed only via getters/setters.
// ----------------------------------------------------------------------------
class Position {
private:
    float x;
    float y;

public:
    Position(float startX = 0.0f, float startY = 0.0f) : x(startX), y(startY) {}

    float getX() const { return x; }
    float getY() const { return y; }
    void set(float newX, float newY) {
        x = newX;
        y = newY;
    }
};


// ----------------------------------------------------------------------------
// 2. ABSTRACTION & BASE CLASS (Inheritance + Static)
// Abstract base class for every visible game object (Player, Wall, Trap, Enemy).
// Pure virtual methods (= 0) enforce Abstraction and Runtime Polymorphism.
// ----------------------------------------------------------------------------
class Entity {
protected:
    Position pos;   // Composition: Entity owns this Position object
    float w;
    float h;

    // Static variable: shared across ALL Entity objects to track live instances
    static int activeCount;

public:
    Entity(float x, float y, float width, float height)
        : pos(x, y), w(width), h(height) {
        activeCount++; // Count every object created
    }

    virtual ~Entity() {
        activeCount--; // Subtract when object is destroyed
    }

    // Pure virtual functions -> child classes MUST implement these
    virtual void update(float dt) = 0;
    virtual void draw(EngineWindow& win) const = 0;

    // Encapsulation: read-only getters
    float getX() const { return pos.getX(); }
    float getY() const { return pos.getY(); }
    float getW() const { return w; }
    float getH() const { return h; }

    // Static method: belongs to the class, not any single object
    static int getActiveCount() { return activeCount; }
};
