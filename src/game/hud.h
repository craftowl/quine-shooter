#pragma once

#include "render/text_renderer.h"

namespace stg {

// ゲーム中の画面の上の2行に出す値（tasks.md T23 の決定3・8）
struct HudState {
    int score = 0;
    int high_score = 0;  // 出す値（max(ハイスコア, スコア)）
    int lives = 0;
    int shot_stage = 1;  // 1 から数える
    int shot_stage_count = 1;
    bool boss_present = false;
    int boss_hp = 0;
    int boss_max_hp = 1;
};

// 表示の2行の下端（y）。自機の動ける範囲の上の端に使う（tasks.md T23 の決定4・8）
inline constexpr float HUD_BOTTOM = 36.0f;

// 1行目に SCORE、ボスのゲージ、HI を、2行目に LIVES と SHOT を描く（決定3）。背景の帯は付けない。確保しない
void draw_hud(const render::TextRenderer& text, const HudState& state);

}  // namespace stg
