#pragma once

#include "raylib.h"

#include <array>
#include <cstddef>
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

// ショットの段階の数と、1つの段階で一度に撃つ弾の数の上限（tasks.md T18 の決定2・4）
constexpr std::size_t MAX_SHOT_STAGES = 8;
constexpr std::size_t MAX_SHOT_BULLETS = 16;

// 段階の中の1発（tasks.md T18 の決定2）
struct ShotBullet {
    float offset_x = 0.0f;  // px（自機の中心からの横のずれ。右が正）
    float angle = 0.0f;     // 度（真上が 0、右が正）
};

// ショットの1つの段階（tasks.md T18 の決定4）。Params は値でコピーされるので、確保の起きない固定長の配列で持つ
struct ShotStage {
    std::array<ShotBullet, MAX_SHOT_BULLETS> bullets{};
    std::size_t bullet_count = 0;  // 1 以上 MAX_SHOT_BULLETS 以下
};

struct ShotParams {
    float interval = 0.0f;      // 秒（撃ってから次に撃つまで。tasks.md T14 の決定7）
    float bullet_speed = 0.0f;  // px/秒（どの弾も同じ速さで、向きだけを angle で変える。tasks.md T18 の決定2）
    std::array<ShotStage, MAX_SHOT_STAGES> stages{};
    std::size_t stage_count = 0;  // 1 以上 MAX_SHOT_STAGES 以下
};

// 敵1体ぶんの点（tasks.md T23 の決定1・8）。JSON のキーは入れ子にせず、enemies.<敵ID>.cell_score と defeat_score
struct EnemyScoreParams {
    int cell_score = 0;    // 自機の弾で文字を1つ壊したときの点
    int defeat_score = 0;  // 自機の弾で倒したときの点
};

// 仮の雑魚 zako_dummy（tasks.md T16 の決定4）。T21 からは、テスト用の台本のウェーブ定義からだけ使う（T21 の決定5）
struct ZakoDummyParams {
    float speed = 0.0f;  // px/秒（下向き）
    int hp = 0;          // 置いたときの HP（tasks.md T16 の決定11）
    EnemyScoreParams score;
};

// 雑魚A zako_straight（tasks.md T21a の決定1）。まっすぐ下へ進み、一定の間隔で真下へ1発撃つ
struct ZakoStraightParams {
    float speed = 0.0f;          // px/秒（下向き）
    int hp = 0;                  // 置いたときの HP
    float shot_interval = 0.0f;  // 秒（画面に入ってから、または撃ってから次に撃つまで）
    float bullet_speed = 0.0f;   // px/秒（真下へ撃つ弾の速さ）
    EnemyScoreParams score;
};

// 雑魚B zako_sway（tasks.md T21b の決定3・8）。左右に揺れながら下り、一定の間隔で自機を狙って1発撃つ。
// speed ＋ sway_amplitude × 2π ÷ sway_period は 150 以下（読み込みのときに確かめる）
struct ZakoSwayParams {
    float speed = 0.0f;           // px/秒（下向き）
    int hp = 0;                   // 置いたときの HP
    float sway_amplitude = 0.0f;  // px（置いた x を中心にした振れ幅。0 なら揺れない）
    float sway_period = 0.0f;     // 秒（揺れの周期）
    float shot_interval = 0.0f;   // 秒（画面に入ってから、または撃ってから次に撃つまで）
    float bullet_speed = 0.0f;    // px/秒（自機を狙って撃つ弾の速さ）
    EnemyScoreParams score;
};

// 雑魚C zako_turret（tasks.md T21b の決定4・9）。stop_y まで下りて止まり、自機を狙った3方向の扇を volley_count 回
// 撃ってから、下へ抜ける。止まる時間は volley_count × shot_interval
struct ZakoTurretParams {
    float speed = 0.0f;          // px/秒（入るときも抜けるときも下向き）
    int hp = 0;                  // 置いたときの HP
    float stop_y = 0.0f;         // px（止まる位置。体の上端）
    int volley_count = 0;        // 止まっている間に扇を撃つ回数
    float shot_interval = 0.0f;  // 秒（扇を撃つ間隔）
    float spread_angle = 0.0f;   // 度（扇の隣り合う弾の角度）
    float bullet_speed = 0.0f;   // px/秒
    EnemyScoreParams score;
};

// 仮のボス boss_dummy（tasks.md T16 の決定11）。T22 からは、テスト用のウェーブ定義からだけ使う（T22 の決定3）
struct BossDummyParams {
    int hp = 0;                  // 置いたときの HP
    float shot_interval = 0.0f;  // 秒（撃ってから次に撃つまで。tasks.md T17 の決定2・3）
    float bullet_speed = 0.0f;   // px/秒（自機を狙った弾の速さ）
    EnemyScoreParams score;
};

// ボス boss_core の攻撃1 の扇（tasks.md T22 の決定7・10）。自機を狙った向きを中心に、左右対称に並べる
struct BossCoreFanParams {
    float shot_interval = 0.0f;  // 秒（止まってから、または撃ってから次に撃つまで）
    int way_count = 0;           // 扇の弾の数
    float spread_angle = 0.0f;   // 度（隣り合う弾の間の角度）
    float bullet_speed = 0.0f;   // px/秒
};

// ボス boss_core の攻撃2 の渦（tasks.md T22 の決定7・10、T22b の決定2）。下端の中央から、回り続ける腕の向きに撃つ
struct BossCoreSpiralParams {
    float shot_interval = 0.0f;   // 秒
    int arm_count = 0;            // 腕の数（等しい角度で並べる）
    float rotation_speed = 0.0f;  // 度/秒（時計回り）
    float bullet_speed = 0.0f;    // px/秒
};

// ボス boss_core の攻撃3 の輪と狙い撃ち（tasks.md T22 の決定7・10、T22b の決定3）
struct BossCoreRingParams {
    float shot_interval = 0.0f;       // 秒（左右の点から交互に輪を撃つ間隔）
    int bullet_count = 0;             // 1つの輪の弾の数
    float bullet_speed = 0.0f;        // px/秒（輪の弾）
    float emitter_offset_x = 0.0f;    // px（左右の点の、下端の中央からの距離）
    float aimed_interval = 0.0f;      // 秒（中央からの狙い撃ちの間隔）
    float aimed_bullet_speed = 0.0f;  // px/秒（狙い撃ちの弾）
};

// ボス boss_core（tasks.md T22 の決定4・6・8・10）。上から入ってきてウェーブ定義の位置に止まり、HP が割合を下回るたびに
// 次の攻撃に変わる
struct BossCoreParams {
    int hp = 0;                       // 置いたときの HP
    float enter_speed = 0.0f;         // px/秒（入ってくる速さ。下向き）
    float phase2_hp_ratio = 0.0f;     // 攻撃2 に変わる HP の割合
    float phase3_hp_ratio = 0.0f;     // 攻撃3 に変わる HP の割合（phase2_hp_ratio より小さい）
    float phase_change_pause = 0.0f;  // 秒（段階が変わるときに撃たない時間）
    BossCoreFanParams fan;
    BossCoreSpiralParams spiral;
    BossCoreRingParams ring;
    EnemyScoreParams score;
};

// 敵ごとの値。敵 ID ごとに入れ子にする
struct EnemiesParams {
    ZakoDummyParams zako_dummy;
    ZakoStraightParams zako_straight;
    ZakoSwayParams zako_sway;
    ZakoTurretParams zako_turret;
    BossDummyParams boss_dummy;
    BossCoreParams boss_core;
};

// ステージの進行（tasks.md T20 の決定9）。どれも秒で、中では update() の回数に丸める
struct ProgressParams {
    float wave_time_limit = 0.0f;   // ウェーブを出してから次のウェーブを出すまでの最長（ボスのウェーブには使わない）
    float stage_title_time = 0.0f;  // 「STAGE n」を表示する時間
    float all_clear_time = 0.0f;    // 「ALL CLEAR」を表示してからリザルトへ進むまで
};

// パワーアップアイテム P（tasks.md T18 の決定7・8）
struct ItemParams {
    float fall_speed = 0.0f;     // px/秒（真下へ落ちる速さ）
    float pickup_radius = 0.0f;  // px（アイテムの中心のまわりの、取れる範囲の円の半径）
    int max_stage_score = 0;     // ショットの段階が上限のときに取ったときの点（tasks.md T23 の決定1）
};

// 音（tasks.md T25 の決定4）
struct AudioParams {
    float bgm_volume = 0.0f;    // BGM の音量（0 以上 1 以下）
    float se_volume = 0.0f;     // SE の音量（0 以上 1 以下）
    float message_time = 0.0f;  // 秒（「SOUND OFF」「SOUND ON」を出す長さ）
};

struct Params {
    PlayerParams player;
    ShotParams shot;
    EnemiesParams enemies;
    ProgressParams progress;
    ItemParams item;
    AudioParams audio;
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
