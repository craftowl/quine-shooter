#pragma once

namespace stg {

// 1フレームの最初に読んだ入力（design.md §1）。update() にはこれを渡し、update() の中ではキーを読まない
struct InputState {
    bool left = false;
    bool right = false;
    bool up = false;
    bool down = false;
    bool slow = false;     // Shift
    bool confirm = false;  // Enter、Space、Z（メニューで決める。requirements.md §1、tasks.md T19 の決定4）
    bool pause = false;    // Esc（ポーズと再開）
    bool mute = false;     // M（消音と解除。requirements.md §1、tasks.md T25 の決定3）
};

// キーボードを読む（矢印キーと WASD、左右の Shift、Enter・Space・Z、Esc、M。requirements.md §1）
[[nodiscard]] InputState read_input();

}  // namespace stg
