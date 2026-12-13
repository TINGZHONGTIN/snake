# Snake

A grid-based snake game written in C++, built on a hand-written double-ended queue
instead of `std::deque`.

![screenshot](docs/screenshot.png)

## Why this repo exists

The point is not the game. The point is that a custom container — `deque-V2.hpp`,
my own block-based `deque` — is exercised by a program that only *works* if the
container behaves correctly. Insertion and removal happen at both ends every frame,
forward iteration drives collision checks, and rotation (`move_left`) is used to walk
the apple list without random access. If the container is wrong, the game is visibly wrong.

The container itself lives in its own repository; this one is its consumer-side test.

## Core design: two coordinate spaces

Everything in this program is split along one boundary.

| Space | Type | Contents |
|---|---|---|
| **grid** | integers | `Cell{row, col}`, the snake, the apples, `proceed()`, `check()` |
| **pixel** | floats | `CELL`, `draw()`, `DrawRectangleV()` |

Game state only ever holds grid coordinates. Pixels are computed **at draw time only**
and nothing converts back. Two consequences:

1. **Collision checks are exact integer `==`.** No epsilon, no float rounding. Two cells
   occupy the same square iff their `(row, col)` pairs are equal.
2. **Changing `CELL` or the window size cannot affect gameplay.** The scale factor lives
   entirely on the pixel side of the boundary, so it never reaches a gameplay predicate.

Direction deltas are integers (`dir[4][2]`), because a step is defined to be exactly one
cell. Keeping them integer is what stops a float truncation from entering the hot path.

## Container invariants used

* `snake.left()` is the **head**, `snake.right()` is the **tail**.
* A move = `push_left(newHead)` in `proceed()`, then `pop_right()` in `check()`.
* Eating = duplicate the tail before it is dropped, so the net length grows by one
  without a separate branch for "grew".
* The initial snake stacks extra segments at `col = -1` (off-board). As it crawls in,
  those tail segments pop one per tick — the snake "enters from the edge" and the body
  forms a continuous line for free.

## Build

Requires [raylib](https://www.raylib.com/) installed and reachable. On my machine raylib
is a global dependency, so it is passed via `-I` / `-L` rather than vendored here.

### Windows (MinGW-w64)

```
g++ -std=c++20 -Wall -Wextra "Snake_game.cpp" -o "Snake_game.exe" ^
    -I "<raylib>/include" -L "<raylib>/lib" ^
    -lraylib -lopengl32 -lgdi32 -lwinmm
```

### Linux (WSL2 / Ubuntu)

```
g++ -std=c++20 -Wall -Wextra Snake_game.cpp -o Snake_game \
    -I /usr/local/include -L /usr/local/lib \
    -lraylib -lGL -lX11 -lpthread -lm -ldl -lrt
```

Run it from PowerShell with the call operator, since the executable path may contain spaces:

```
& ".\Snake_game.exe"
```

## Controls

| Key | Action |
|---|---|
| `W` `A` `S` `D` | steer |
| `P` | pause / resume (the game starts paused) |
| `ESC` | quit after game over |

Input is read every frame but only *committed* once per step: `steer()` writes `nextDir`,
and the tick commits `curDir = nextDir`. The reversal guard compares against `curDir`,
never `nextDir` — that is what makes a 180-degree self-kill impossible.

## Known limitations

Stated on purpose; this is a work-in-progress, not a finished game.

* **No restart.** After game over you can only close the window.
* **No score.** The snake grows, nothing counts it.
* **Apple respawn is rejection sampling.** `spawn()` rerolls until it finds a free cell,
  which degrades badly as the board fills. It terminates via a `size < ROWS*COLS` guard.
* **Self-collision skips the tail.** Intentional (the tail vacates its cell this tick),
  but it means the check depends on evaluation order inside `check()`.
* **The custom `deque` is not yet complete.** Copy/move semantics are unproven and the
  reverse iterators are untested, so treat `deque-V2.hpp` as experimental.

## Roadmap

1. Decouple the game loop from the render loop into a pure `tick(state, input) -> state`,
   with a seeded RNG, so the same input sequence always produces the same result.
2. Feed that determinism into networking: two processes, same input log, compare a CRC.
3. Render pipeline: replace the per-cell rectangles with a shader path.

## Layout

```
Snake_game.cpp   game logic + entry point
deque-V2.hpp     block-based double-ended queue (the actual subject)
```
