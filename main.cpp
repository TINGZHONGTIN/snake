// Snake — a grid-based game built on a custom deque (deque-V2.hpp).
// Core design: state lives in grid coordinates (row, col); pixels are
// computed only at draw time. This keeps collision checks as integer ==.

#include "raylib.h"
#include "deque-V2.hpp"
#include <optional>

// --- Window & grid constants ---
constexpr const int width = 1200, height = 900;
constexpr float CELL = 20;            // pixels per grid cell
constexpr int COLS = width / CELL;    // grid columns (60)
constexpr int ROWS = height / CELL;   // grid rows   (45)

// Direction enum — indices into dir[][].
constexpr const int up = 3, down = 2, left = 1, right = 0;
// {row_delta, col_delta} for each direction.
float dir[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};

// A single grid cell. row/col are integer grid coordinates, NOT pixels.
// color is per-cell so the body can carry its own shading later.
struct Cell
{
    int row;
    int col;
    Color color;

    // Equality compares position only — color is cosmetic, never a
    // gameplay predicate. This is what makes collision checks just "==".
    bool operator==(const Cell &other) const noexcept {
        return row == other.row && col == other.col;
    }

    // Membership test: is this cell occupied by anything in `subject`?
    // Used by spawn() to reject apples that land on the snake or another apple.
    bool on(deque<Cell>& subject)
    {
        for (auto& i : subject)
            if (i == *this)
                return true;
        return false;
    }
};

// Rejection sampling: pick a random grid cell, reroll if it collides with
// the snake body or an existing apple. The snake.size() < ROWS*COLS guard
// breaks out once the board is full (otherwise the loop could never succeed).
Cell spawn(deque<Cell>& snake, deque<Cell>& apples)
{
    Cell result;
    do {
        result = {
            GetRandomValue(0, ROWS - 1),   // row
            GetRandomValue(0, COLS - 1),   // col
            RED
        };
    } while ((result.on(snake) || result.on(apples)) && snake.size() < ROWS*COLS);

    return result;
}

// Input layer: read keys, toggle pause, record a desired direction.
// Runs EVERY FRAME (not gated by tick) so no keypress is swallowed.
// Guard compares against curDir (the direction actually in effect last step),
// never nextDir — that is what prevents a 180° reversal / self-kill.
auto steer(bool& paused, int& curDir, int& nextDir)
{
    if (IsKeyPressed(KEY_P))
        paused = !paused;
    if (paused) return;

    if (IsKeyDown(KEY_D) && curDir != left)
        nextDir = right;
    if (IsKeyDown(KEY_A) && curDir != right)
        nextDir = left;
    if (IsKeyDown(KEY_S) && curDir != up)
        nextDir = down;
    if (IsKeyDown(KEY_W) && curDir != down)
        nextDir = up;
}

// Render a deque of cells: grid coord -> pixel (col*CELL, row*CELL) at draw time.
// `override` (std::optional) lets callers temporarily recolor the whole subject
// (e.g. flash the snake red on death) without mutating the stored Cell.color.
auto draw(deque<Cell>& subject, std::optional<Color> override = {})
{
    for (auto &i : subject)
        DrawRectangleV(
            {i.col * CELL, i.row * CELL},
            (Vector2){CELL, CELL},
            override.value_or(i.color));
}

// Advance one step: read the current head, push a new head one cell along
// curDir. Deque invariant: left() == head, right() == tail. The old tail
// is removed separately in check() (unless the snake ate and grows).
auto proceed(deque<Cell>& snake, int curDir)
{
    auto cur = snake.left();          // copy current head
    cur.row += dir[curDir][0];        // step forward
    cur.col += dir[curDir][1];
    snake.push_left(cur);             // new head joins the head end
}

// Post-move validation. Returns false if the move is fatal (game over).
// Order matters: wall check -> self check -> eat -> drop old tail.
auto check(deque<Cell>& snake, deque<Cell>& apples, Color& result)
{
    // Wall collision: head (grid coord) outside the board.
    if (snake.left().col < 0
        ||
        snake.left().col >= COLS
        ||
        snake.left().row < 0
        ||
        snake.left().row >= ROWS)
            return false;

    // Self collision: compare head against body cells, skipping the head
    // (begin()+1) and the tail (i+1 != end, since the tail moves away this
    // tick and is legal to enter). Relies on the forward iterator.
    auto head = snake.left();
    for (auto i = snake.begin() + 1; i + 1 != snake.end(); ++i)
        if (head == *i) return false;

    // Eat: scan apples; on a match, consume it, grow the snake by one
    // (copy tail then keep it), and respawn a new apple. The rotation
    // (push_right(move_left())) is how we iterate the apple deque without
    // random access.
    for (int i = 0; i < apples.size(); ++i)
    {
        if (snake.left() == apples.left())
        {
            apples.pop_left();
            snake.push_right(snake.right());   // grow: duplicate tail before it's dropped
            apples.push_right(spawn(snake, apples));
            result = RED;
            break;
        }
        apples.push_right(apples.move_left()); // rotate to inspect next apple
    }

    snake.pop_right();   // normal step: drop the old tail (net length unchanged unless we ate)
    return true;
}

int main(void)
{
    // Initial snake: head at left end (ROWS/2, 0), body stacked off-screen
    // at col -1. As it crawls right, the stacked tail cells pop off one per
    // tick, so the snake "enters from the edge" and forms a continuous line.
    deque<Cell> snake, apples;
    snake.push_left({ROWS/2, 0, GREEN});
    for (int i = 1; i < 10; ++i)
        snake.push_right({ROWS/2, -1, GREEN});

    int curDir = 0, nextDir = 0;          // start moving right
    InitWindow(width, height, "skeleton");
    SetTargetFPS(60);                     // paces the loop via EndDrawing
    bool paused = true;                   // begin on the "press P" screen

    SetRandomSeed((unsigned)GetTime());   // must precede the first spawn
    for (int i = 0; i < 3; ++i)
        apples.push_right(spawn(snake, apples));

    // Tick accumulator: loop runs at 60fps, but the snake only steps when
    // moveTimer crosses moveInterval. GetFrameTime() is raylib's per-frame
    // delta; we stop adding it while paused so the snake doesn't "burst" on resume.
    float moveTimer = 0.0f;
    const float moveInterval = 0.1f;
    while (!WindowShouldClose())
    {
        steer(paused, curDir, nextDir);

        if (!paused) moveTimer += GetFrameTime();

        Color nextColor = GREEN;
        if (moveTimer > moveInterval && !paused)
        {
            moveTimer = 0.0f;
            curDir = nextDir;             // commit buffered direction, once per step
            proceed(snake, curDir);
            if (!check(snake, apples, nextColor))
                break;                    // fatal move -> leave to GAME OVER screen
        }

        // Render every frame (never inside the tick guard) so the window
        // keeps processing messages and SetTargetFPS pacing holds.
        BeginDrawing();
            ClearBackground(GRAY);
            draw(snake, nextColor);
            draw(apples);
        EndDrawing();
    }

    // GAME OVER: keep drawing (don't block), exit on ESC or window close.
    while (!WindowShouldClose() && !IsKeyPressed(KEY_ESCAPE))
    {
        BeginDrawing();
        ClearBackground(GRAY);
            draw(apples);
            draw(snake);
            DrawRectangle(0, 0, width, height, Fade(BLACK, 0.5f));   // dim overlay
            DrawText("GAME OVER", width / 2, height / 2, 80, RED);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
