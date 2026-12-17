#include "core/input.h"

#include "raylib.h"

namespace stg {

InputState read_input() {
    InputState input;
    input.left = IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A);
    input.right = IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D);
    input.up = IsKeyDown(KEY_UP) || IsKeyDown(KEY_W);
    input.down = IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S);
    input.slow = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    input.confirm = IsKeyDown(KEY_ENTER) || IsKeyDown(KEY_SPACE) || IsKeyDown(KEY_Z);
    input.pause = IsKeyDown(KEY_ESCAPE);
    input.mute = IsKeyDown(KEY_M);
    return input;
}

}  // namespace stg
