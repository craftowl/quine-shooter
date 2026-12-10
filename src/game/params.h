#pragma once

#include "raylib.h"

#include <optional>
#include <string>

#include "core/load_errors.h"

namespace stg {

// 調整値（data/params.json）。キーの単位と範囲は design.md §5 の「params.json のキー」
struct PlayerParams {
    float normal_speed = 0.0f;  // px/秒
    float slow_speed = 0.0f;    // px/秒（Shift を押している間）
    Vector2 start_position{};   // 480×640 の座標（当たり判定の中心。復活の位置も同じ）
    int lives = 0;                 // 残機の最初の数（tasks.md T17 の決定3）
    float invincible_time = 0.0f;  // 秒（復活したあとの無敵の時間）
    float hitbox_radius = 0.0f;    // px（当たり判定の円の半径）
};

struct ShotParams {
    float interval = 0.0f;      // 秒（撃ってから次に撃つまで。tasks.md T14 の決定7）
    float bullet_speed = 0.0f;  // px/秒（上向き）
};

// 仮の雑魚 zako_dummy（tasks.md T16 の決定4）。T21 で置き換えるか消す
struct ZakoDummyParams {
    float speed = 0.0f;  // px/秒（下向き）
    int hp = 0;          // 置いたときの HP（tasks.md T16 の決定11）
};

// 仮のボス boss_dummy（tasks.md T16 の決定11）。T22 で置き換える
struct BossDummyParams {
    int hp = 0;                  // 置いたときの HP
    float shot_interval = 0.0f;  // 秒（撃ってから次に撃つまで。tasks.md T17 の決定2・3）
    float bullet_speed = 0.0f;   // px/秒（自機を狙った弾の速さ）
};

// 敵ごとの値。敵 ID ごとに入れ子にする
struct EnemiesParams {
    ZakoDummyParams zako_dummy;
    BossDummyParams boss_dummy;
};

// ステージの進行（tasks.md T20 の決定9）。どれも秒で、中では update() の回数に丸める
struct ProgressParams {
    float wave_time_limit = 0.0f;   // ウェーブを出してから次のウェーブを出すまでの最長（ボスのウェーブには使わない）
    float stage_title_time = 0.0f;  // 「STAGE n」を表示する時間
    float all_clear_time = 0.0f;    // 「ALL CLEAR」を表示してからリザルトへ進むまで
};

struct Params {
    PlayerParams player;
    ShotParams shot;
    EnemiesParams enemies;
    ProgressParams progress;
};

// text（params.json の中身）の型と範囲を確かめて解釈する。失敗したら、理由（英語。キーの名前を含む）を
// error に入れ、TraceLog にも出す。知らないキーは、失敗にせず TraceLog に警告を出す。
// 確保してよい範囲の中で呼ぶ（起動時は起動の間、読み直しは AllocationAllowed の中。ADR 0007）
[[nodiscard]] std::optional<Params> parse_params(const char* text, std::string& error);

// directory + path を読んで解釈し、out に入れる（ADR 0006 §6、tasks.md T20 の決定10）。読めないか解釈に失敗したら、
// path と理由を errors に足す。読めたら、読んだテキストを text に入れる（ホットリロードの始めに渡すため）。
// 起動の終わりより前に呼ぶ（ADR 0007）
[[nodiscard]] bool load_params(const char* directory, const char* path, Params& out, LoadErrors& errors, std::string& text);

}  // namespace stg
