#pragma once

#ifdef DEBUG

#include <cstddef>
#include <optional>

namespace stg::debug {

// ステージスキップの飛び先（tasks.md T26 の決定6）
enum class SkipTarget { NextWave, NextStage, Boss };

// 飛び先の名前（台本の skip の to と同じ。ログに使う）
[[nodiscard]] constexpr const char* skip_target_name(SkipTarget target) {
    switch (target) {
    case SkipTarget::NextWave:
        return "next_wave";
    case SkipTarget::NextStage:
        return "next_stage";
    case SkipTarget::Boss:
        return "boss";
    }
    return "unknown";
}

// デバッグ表示で切り替える設定と、押されたボタン（tasks.md T26 の決定4・9）。main.cpp が持つ
struct DebugControls {
    bool show_hitboxes = false;      // 当たり判定の表示（tasks.md T16 の決定12）
    bool invincible = false;         // 無敵（T26 の決定2〜4）
    std::optional<SkipTarget> skip;  // 押されたボタン。次のフレームの最初に使って空に戻す（T26 の決定9）
};

// デバッグ表示に出すオブジェクトの数（tasks.md T14 の決定11）。敵や敵弾は、作るタスクで足す
struct ObjectCounts {
    std::size_t player_bullets = 0;
    std::size_t player_bullet_capacity = 0;
    std::size_t player_bullets_dropped = 0;  // 起動してから、満杯で撃てなかった弾の数の累計
    // ショットの段階と段階の数（tasks.md T18 の決定12）。どちらも 1 から数える
    std::size_t shot_stage = 0;
    std::size_t shot_stage_count = 0;
    // 敵のプールにいる数と容量（tasks.md T16 の決定14）
    std::size_t zako = 0;
    std::size_t zako_capacity = 0;
    std::size_t boss = 0;
    std::size_t boss_capacity = 0;
    // ボスの残りの HP と、置いたときの HP（決定14、T16b の着手前に決めたことの3）。boss が 0 のときは使わない
    int boss_hp = 0;
    int boss_max_hp = 0;
    // ボスの段階（tasks.md T22 の決定13）。"Entering" か "1 / 1" など。ボスがいないときと boss_dummy のときは "-"
    const char* boss_phase = "-";
    // 敵弾の数と容量、満杯で撃てなかった回数の累計、残機（tasks.md T17 の決定11）
    std::size_t enemy_bullets = 0;
    std::size_t enemy_bullet_capacity = 0;
    std::size_t enemy_bullets_dropped = 0;
    // アイテムの数と容量、満杯で出せなかった数の累計（tasks.md T18 の決定12）
    std::size_t items = 0;
    std::size_t item_capacity = 0;
    std::size_t items_dropped = 0;
    int lives = 0;
    // ステージの進行（tasks.md T20 の決定11）。番号は 1 から。wave が 0 なら、まだウェーブを出していない（「STAGE n」の表示中）
    std::size_t stage = 0;
    std::size_t stage_count = 0;
    std::size_t wave = 0;
    std::size_t wave_count = 0;
    bool boss_wave = false;
    const char* phase = "";       // 段階の名前（StageTitle、Waves、AllClear、Finished）
    int phase_updates = 0;        // 段階に入ってから（Waves ではウェーブを出してから）の update() の回数
    int phase_limit_updates = 0;  // 次へ進む回数。制限がないときは 0
    std::size_t zakos_dropped = 0;  // 起動してから、満杯で置けなかった雑魚の累計（決定7）
    // ステージスキップのボタンを押せるか（tasks.md T26 の決定8・9）。押せる画面かどうかも含めて SceneManager が書く
    bool can_skip_next_wave = false;
    bool can_skip_next_stage = false;
    bool can_skip_boss = false;
};

// rlImGui を初期化する。InitWindow の後に1回呼ぶ
void init_overlay();

// rlImGui を片付ける。CloseWindow の前に1回呼ぶ
void shutdown_overlay();

// FPS、1フレームの時間、確保の回数、今の画面の名前、オブジェクトの数、調整値の最後の読み直しの結果（reload_status。空なら
// 出さない）と、当たり判定の表示と無敵のチェックボックス、ステージスキップのボタンを ImGui で描く（controls を書き換える。
// tasks.md T16 の決定12、T26 の決定4・6・8）。scene は今の画面の名前（scene_name の結果。tasks.md T19 の決定8）。
// render() の中、EndDrawing の前に呼ぶ
void draw_overlay(const char* reload_status, const char* scene, const ObjectCounts& counts, DebugControls& controls);

}  // namespace stg::debug

#endif  // DEBUG
