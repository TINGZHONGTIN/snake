#pragma once

namespace TING
{

template <typename type> constexpr unsigned int getUnsignedBit()
{
    type check = static_cast<type>(~0ULL);
    auto bits = 0U;
    do { ++bits; } while ((check >>= 1) > 0);
    return bits;
}

template <bool goal, typename type1, typename type2> struct type                      { using Type = type1; };
template            <typename type1, typename type2> struct type<false, type1, type2> { using Type = type2; };
template <bool goal, typename type1, typename type2> using chooseType = typename type<goal, type1, type2>::Type;





template <unsigned bit> struct getUnsignedType
{
    using Type =
        chooseType<bit == getUnsignedBit<bool>(),                   bool,
        chooseType<bit == getUnsignedBit<unsigned char>(),          unsigned char,
        chooseType<bit == getUnsignedBit<unsigned short int>(),     unsigned short int,
        chooseType<bit == getUnsignedBit<unsigned int>(),           unsigned int,
        chooseType<bit == getUnsignedBit<unsigned long int>(),      unsigned long int,
        chooseType<bit == getUnsignedBit<unsigned long long int>(), unsigned long long int,
        void>>>>>>;
};

template <typename type> struct unsignedIntoSigned           { using Type = type; };
template <> struct unsignedIntoSigned<bool>                  { using Type = bool; };
template <> struct unsignedIntoSigned<unsigned char>         { using Type = signed char; };
template <> struct unsignedIntoSigned<unsigned short>        { using Type = signed short; };
template <> struct unsignedIntoSigned<unsigned int>          { using Type = signed int; };
template <> struct unsignedIntoSigned<unsigned long int>     { using Type = signed long int; };
template <> struct unsignedIntoSigned<unsigned long long int>{ using Type = signed long long int; };





using u1  = getUnsignedType<1<<0>::Type;
using u8  = getUnsignedType<1<<3>::Type;
using u16 = getUnsignedType<1<<4>::Type;
using u32 = getUnsignedType<1<<5>::Type;
using u64 = getUnsignedType<1<<6>::Type;

using i8  = unsignedIntoSigned<u8 >::Type;
using i16 = unsignedIntoSigned<u16>::Type;
using i32 = unsignedIntoSigned<u32>::Type;
using i64 = unsignedIntoSigned<u64>::Type;


constexpr u1  operator""_u1 (unsigned long long val) { return static_cast<u1> (val); }
constexpr u8  operator""_u8 (unsigned long long val) { return static_cast<u8> (val); }
constexpr u16 operator""_u16(unsigned long long val) { return static_cast<u16>(val); }
constexpr u32 operator""_u32(unsigned long long val) { return static_cast<u32>(val); }
constexpr u64 operator""_u64(unsigned long long val) { return static_cast<u64>(val); }

constexpr i8  operator""_i8 (unsigned long long val) { return static_cast<i8> (val); }
constexpr i16 operator""_i16(unsigned long long val) { return static_cast<i16>(val); }
constexpr i32 operator""_i32(unsigned long long val) { return static_cast<i32>(val); }
constexpr i64 operator""_i64(unsigned long long val) { return static_cast<i64>(val); }


constexpr static u1  u1_min  =  0_u1;
constexpr static u1  u1_max  = ~0_u1;
constexpr static u8  u8_min  =  0_u8;
constexpr static u8  u8_max  = ~0_u8;
constexpr static u16 u16_min =  0_u16;
constexpr static u16 u16_max = ~0_u16;
constexpr static u32 u32_min =  0_u32;
constexpr static u32 u32_max = ~0_u32;
constexpr static u64 u64_min =  0_u64;
constexpr static u64 u64_max = ~0_u64;

constexpr static i8  i8_min  =  1_i8  << 8 - 1;
constexpr static i8  i8_max  = ~0_u8  >> 1;
constexpr static i16 i16_min =  1_i16 <<16 - 1;
constexpr static i16 i16_max = ~0_u16 >> 1;
constexpr static i32 i32_min =  1_i32 <<32 - 1;
constexpr static i32 i32_max = ~0_u32 >> 1;
constexpr static i64 i64_min =  1_i64 <<64 - 1;
constexpr static i64 i64_max = ~0_u64 >> 1;


#if (defined(__GNUC__) || defined(__clang__))

using i128 = __int128_t;
using u128 = __uint128_t;

#endif

}
//==================================================================================================

// Snake — a grid-based game built on a custom deque (deque-V2.hpp).
// Core design: state lives in grid coordinates (row, col); pixels are
// computed only at draw time. This is what keeps collision checks cheap:
// two cells occupy the same square iff their (row, col) pairs are equal,
// so equality is an exact integer == with no epsilon and no float rounding.
//
// The file is split along that boundary on purpose:
//   state   = Cell, deque<Cell>, proceed(), check()   -> grid space
//   output  = draw(), DrawRectangleV()                -> pixel space
// Nothing between them converts back, which is why changing CELL or the
// window size cannot affect gameplay at all.

// Fixed-width integer aliases (u16, ...) so "what size is this index" is
// written down rather than inferred from the platform.

#include "raylib.h"
#include "deque-V2.hpp"
#include <optional>



using namespace TING;

// --- Window & grid constants ---
constexpr u16 width = 1200, height = 900;
constexpr float CELL = 20;            // pixels per grid cell
constexpr u32 COLS = width / CELL;    // grid columns (60)
constexpr u32 ROWS = height / CELL;   // grid rows   (45)

// Direction enum — indices into dir[][].
constexpr const u16 up = 3, down = 2, left = 1, right = 0;
// {row_delta, col_delta} for each direction.
i32 dir[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};

// A single grid cell. row/col are integer grid coordinates, NOT pixels.
// color is per-cell so the body can carry its own shading later.
struct Cell
{
    i32 row;
    i32 col;
    Color color;

    // Equality compares position only — color is cosmetic, never a
    // gameplay predicate. This is what makes collision checks just "==".
    bool operator==(const Cell& other) const noexcept {
        return row == other.row && col == other.col;
    }

    // Membership test: is this cell occupied by anything in `subject`?
    // Used by spawn() to reject apples that land on the snake or another apple.
    // Linear scan — O(n). Acceptable at these sizes, and it is the reason a
    // deque (push/pop at both ends, no random access) is enough here: the only
    // queries gameplay makes are "any cell equal to head?" and "what's at the ends?".
    bool on(deque<Cell> &subject)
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
Cell spawn(deque<Cell> &snake, deque<Cell> &apples)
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
auto steer(bool& paused, u16 &curDir, u16& nextDir)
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
auto proceed(deque<Cell>& snake, u16 curDir)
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
    for (u16 i = 0; i < apples.size(); ++i)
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
    for (u16 i = 1; i < 10; ++i)
        snake.push_right({ROWS/2, -1, GREEN});

    u16 curDir = 0, nextDir = 0;          // start moving right
    InitWindow(width, height, "skeleton");
    SetTargetFPS(60);                     // paces the loop via EndDrawing
    bool paused = true;                   // begin on the "press P" screen

    SetRandomSeed((unsigned)GetTime());   // must precede the first spawn
    for (u16 i = 0; i < 3; ++i)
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
