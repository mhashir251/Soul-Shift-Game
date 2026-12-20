# Soulshift 2D game (C++17 / Win32 / GDI)

Soulshift is a puzzle platformer we built for CSC241 (Object Oriented
Programming). The goal is to reach the portal in each of five levels.
In Twin Guardians, for example, you can slip past the Iron Sentinel as a
Soul, but you need to turn Human again before touching the Wraith Stalker.

## Controls

| Key                   | Action                                                     |
| --------------------- | ---------------------------------------------------------- |
| A / D or Left / Right | Move or change the menu selection                          |
| W / Space / Up        | Jump as a Human or hold to float upward as a Soul          |
| Shift or E            | Switch forms                                               |
| R                     | Restart the current level                                  |
| Enter                 | Select a menu item                                         |
| C / U                 | Open the source viewer / UML diagram from the title screen |
| Esc                   | Return from either viewer, or quit from the menu or game   |

## Rules of the two forms

|                                  | Human                       | Soul                      |
| -------------------------------- | --------------------------- | ------------------------- |
| Movement                         | Run and jump                | Move faster and float     |
| Solid wall                       | Blocks you                  | Blocks you                |
| Spirit barrier                   | Blocks you                  | Pass through              |
| Spikes and Iron Sentinels        | Deadly                      | Safe                      |
| Astral traps and Wraith Stalkers | Safe                        | Deadly                    |
| Soul Energy                      | Regain 38 points per second | Lose 22 points per second |

You need at least 15 out of 100 energy points to become a Soul. At zero
energy you turn Human again. If you are inside a spirit barrier, the change
waits until you clear it.

Dying adds one to the death counter and returns you to the starting point
with full energy. Pressing R reloads the whole level, including enemy positions.

## Build

On 64-bit Windows, open `SoulShift.exe` and press Enter on Play.
Keep the source files and the `lib` folder next to the executable if you
want to read the code from the title screen.

To build from source, add MinGW-w64's `g++` to your Windows `PATH` and
double-click `build.bat`. It compiles `main.cpp` and `lib/SoulShiftEngine.cpp`
together and links against GDI32 and User32.

For the console version, run `build_debug.bat`, then `SoulShift_debug.exe`.
The console shows the object counts, both versions of `respawn()` and
which form each enemy can hurt.

## Code structure

```text
Entity (abstract)  —  Position, width, height, update(), draw()
├── Wall
├── Trap
├── GoalPortal
├── Player
└── Enemy (abstract)
    ├── IronSentinel
    └── WraithStalker
```

`GameWorld` owns the player, portal, walls, traps and enemies. It clears
the old level before loading the next one. `TitleScreen` handles the menu,
source viewer and UML diagram.

| File                      | Role                                                          |
| ------------------------- | ------------------------------------------------------------- |
| `main.cpp`                | Creates the window and runs the update and draw loop          |
| `Foundation.hpp`          | Defines Position and the abstract Entity class                |
| `Obstacles.hpp`           | Checks which walls block you and which traps hurt you         |
| `Enemies.hpp`             | Shares patrol logic and defines each enemy’s damage rule      |
| `Player.hpp`              | Handles form changes, energy, respawning and the goal portal  |
| `GameManagers.hpp`        | Manages the menu, collisions, level changes and win condition |
| `lib/SoulShiftEngine.hpp` | Declares the engine classes and their public functions        |
| `lib/SoulShiftEngine.cpp` | Implements the engine and stores all five level maps          |
| `OOP_GUIDE.txt`           | Explains the classes and OOP examples in reading order        |
| `build.bat`               | Builds the windowed game                                      |
| `build_debug.bat`         | Builds the game with a console for the OOP examples           |

## SoulShiftEngine library

We kept the Windows and drawing code in `lib` so that the game classes
could focus on the rules. For example, `Wall::blocksPlayer()` decides
whether a wall is solid for the current form. `EnginePhysics` uses that
answer to work out how far the player can move.

- `EngineWindow` opens the window, reads the keyboard and times each frame.
- `EnginePhysics` handles jumps, floating, collisions and enemy patrols.
- `EngineSprites` draws the characters, scenery, menus and energy bar.
- `GameTheme` holds the background and wall colours for each level.
- `EngineLevels` reads the map and places the player, portal and obstacles.
- `EngineSourceViewer` loads local files for browsing from the title screen.

## Levels

Each map in `EngineLevels::buildLevel()` has 32 columns and 18 rows.
Changing a map requires rebuilding the game.

| Level                | Main challenge                                             |
| -------------------- | ---------------------------------------------------------- |
| 1. The Awakening     | Cross the first spirit barrier                             |
| 2. Spikes & Barriers | Clear two spike strips and reach the raised portal         |
| 3. Astral Shadows    | Switch forms between astral traps and spikes               |
| 4. Twin Guardians    | Pass a different enemy on each side of the barrier         |
| 5. The Final Sanctum | Climb on the right and cross back to the upper-left portal |

## Project team

COMSATS University Islamabad, Department of Electrical Engineering  
CSC241 Object Oriented Programming, BEE-3A, Fall 2026  
Instructor — Dr. Riaz Hussain

| Member            | Contribution                                  |
| ----------------- | --------------------------------------------- |
| Muhammad Hashir   | Foundation and obstacles                      |
| Rehan Ali         | Enemies and player                            |
| Muhammad Ali Khan | Game management, main loop and engine library |
