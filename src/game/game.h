#pragma once

#include <cstddef>
#include <optional>

#include "raylib.h"

#include "core/input.h"
#include "core/sound_effects.h"
#include "enemies/enemy_text.h"
#include "game/boss_behavior.h"
#include "game/bullet_pool.h"
#include "game/enemy_pool.h"
#include "game/item_pool.h"
#include "game/params.h"
#include "game/player.h"
#include "game/player_shot.h"
#include "game/stage_progress.h"
#include "game/wave_data.h"
#include "render/text_renderer.h"

#ifdef DEBUG
#include "debug/debug_overlay.h"
#include "debug/hitbox_view.h"
#endif

namespace stg {


// seconds 秒が何回の update() に当たるか（tasks.md T14 の決定7、T17 の決定13）。seconds ÷ dt を、いちばん近い
// 整数に丸める（最小 1）。seconds は 0 より大きく 60 以下（T20 の決定3）、dt は 0 より大きい
[[nodiscard]] int seconds_to_updates(float seconds, float dt);

// ゲームの状態と、その更新と描画（tasks.md T12a）
class Game {
public:
    // 起動時に1回だけ呼ぶ。文字の大きさから、自機の動ける範囲と弾を描く位置のずれを決める（tasks.md T19 の決定6）。
    // ステージの進行にウェーブ定義を渡す（T20 の決定10）。text は読み込み済み。waves はプログラムが終わるまでなくならない
    void init(const render::TextRenderer& text, const WaveData& waves);
    // プレイを始めるたびに呼ぶ（タイトルで START を選んだとき）。自機を開始位置に置き、残機を最初の数にし、
    // 弾と敵とアイテムをすべて消し、撃つ間隔を数え直してショットの段階を 1 に戻し、ステージの進行を STAGE 1 の表示に戻す
    // （T19 の決定6、T20 の決定4、T18 の決定5）。点を 0 に戻す（T23 の決定2）。
    // init のあとに呼ぶ
    void reset(const Params& params);
    // ゲームオーバーの間は呼ばない（呼んだらバグ）
    void update(const InputState& input, const Params& params, float dt);
    // text.begin() と text.end() の間で呼ぶ（begin と end は main.cpp が呼ぶ。どちらも const ではないため）。
    // show_progress_text が false なら、「STAGE n」と「ALL CLEAR」を描かない（メニューの見出しと重ならないように、
    // ポーズの画面で false にする。tasks.md T20b のレビューの指摘を受けて、人が決めた）。high_score は SceneManager が
    // 持つハイスコアで、上の表示の HI には max(high_score, 今の点) を出す（tasks.md T23 の決定2・8）
    void draw(const render::TextRenderer& text, bool show_progress_text, int high_score) const;

    // 残機 0 で当たったか（tasks.md T19 の決定6）。reset と continue_play で false に戻る
    [[nodiscard]] bool is_game_over() const;
    // CONTINUE（requirements.md §1）。残機を最初の数に戻し、敵弾をすべて消し、開始位置から復活させて無敵にする
    // （T17 の決定6 で、やられたときにすることと同じ）。点を 0 に戻す（T23 の決定2）。ゲームオーバーの間だけ呼ぶ
    void continue_play(const Params& params, float dt);
    // ALL CLEAR の表示が終わったか（tasks.md T20 の決定5）。SceneManager がリザルトへ進めるのに使う
    [[nodiscard]] bool is_cleared() const;
    // その回の update() に起きた SE（tasks.md T25 の決定8）。update() の始めに空にする
    [[nodiscard]] const SoundEffects& sound_effects() const;
    // 今の点（tasks.md T23 の決定1・6）。reset と continue_play で 0 に戻す
    [[nodiscard]] int score() const;

#ifdef DEBUG
    // デバッグ表示に出すオブジェクトの数（tasks.md T14 の決定11）。params はショットの段階の数に使う（T18 の決定12）
    [[nodiscard]] debug::ObjectCounts object_counts(const Params& params) const;
    // 当たり判定の表示に渡すもの（tasks.md T16 の決定12）。プールの中を指すので、同じフレームの描画の中だけで使う
    [[nodiscard]] debug::HitboxView hitbox_view() const;
    // 台本の shot_stage を入れる（tasks.md T18 の決定13）。stage は 0 から数え、段階の数より小さい
    void set_shot_stage_for_debug(int stage);
    // デバッグの無敵（tasks.md T26 の決定2〜5）。変えるのはこの関数だけ（reset と continue_play では変えない）。
    // 変わったら「DEBUG: invincible on」か「off」をログに出す
    void set_invincible_for_debug(bool invincible);
    // 頼んだ飛び先が待っていなければ StageProgress::can_skip を返す。待っている間は false（T26 の決定9）
    [[nodiscard]] bool can_skip_for_debug(debug::SkipTarget target) const;
    // 飛び先を覚え、次の update() の中で、StageProgress::update の代わりにアイテムを消して StageProgress::skip を
    // 呼ぶ（決定9）。can_skip_for_debug が true のときだけ呼ぶ。覚えた飛び先は reset と continue_play で捨てる。
    // 飛ぶ前にゲームオーバーになった回は、捨てて警告を出す
    void request_skip_for_debug(debug::SkipTarget target);
    // 頼んだ飛び先があれば捨てて、LOG_WARNING で「DEBUG: skip to ... canceled (<reason>)」を出す（決定9）。
    // SceneManager が Pause へ移るときに呼ぶ。頼んだ飛び先がなければ何もしない
    void cancel_skip_for_debug(const char* reason);
#endif

private:
    Player player_;
    Rectangle player_movable_area_{};  // 当たり判定の中心が動ける範囲。start で、自機の文字の大きさから決める

    BulletPool<PLAYER_BULLET_CAPACITY> player_bullets_;
    PlayerShot shot_;                   // 撃つ間隔とショットの段階（tasks.md T18 の決定4）
    Vector2 bullet_draw_offset_{};      // 弾の文字の中心を位置に合わせて描くときの、draw_text に渡す位置のずれ

    // 残機と復活（tasks.md T17 の決定6・7）
    int lives_ = 0;                    // 残機（0 で当たるとゲームオーバー）
    bool game_over_ = false;           // 残機 0 で当たった（tasks.md T19 の決定6）
    int invincible_updates_ = 0;       // 無敵が残っている update() の回数。0 なら当たる
#ifdef DEBUG
    bool invincible_for_debug_ = false;  // デバッグの無敵（tasks.md T26 の決定2〜4）。true の間は当たり判定を調べない
    std::optional<debug::SkipTarget> skip_request_;  // 頼まれた飛び先（T26 の決定9）。次の update() の中で飛ぶ
#endif
    float player_hitbox_radius_ = 0.0f;  // 最後の update() で使った当たり判定の半径（当たり判定の表示に渡す）

    SoundEffects sound_effects_;  // その回の update() に起きた SE（tasks.md T25 の決定8）

    // 点と、表示に使うショットの段階の数（tasks.md T23 の決定1・8）。段階の数は draw に params が届かないので写しておく
    int score_ = 0;
    int shot_stage_count_ = 1;
    // points を足す。MAX_SCORE で止める（決定1）
    void add_score(int points);

    // 敵弾（tasks.md T17 の決定2・8・9）
    BulletPool<ENEMY_BULLET_CAPACITY> enemy_bullets_;
    BossState boss_state_;  // ボスの段階と撃つ間隔（tasks.md T22 の決定11）。ボスがいない間と reset で初めの値に戻す
    Vector2 enemy_bullet_draw_offset_{};
#ifdef DEBUG
    std::size_t enemy_bullets_dropped_ = 0;  // 満杯で撃てなかった回数の累計（決定8。雑魚の弾も足す。T21a）
#endif

    // パワーアップアイテム P（tasks.md T18 の決定6〜8・10）
    ItemPool items_;
    float item_pickup_radius_ = 0.0f;  // 最後の update() で使った取れる範囲の半径（当たり判定の表示に渡す）
#ifdef DEBUG
    std::size_t items_dropped_ = 0;  // 満杯で出せなかった数の累計（決定10）
#endif

    // 敵（tasks.md T16a）。置くのはステージの進行（T20 の決定10）
    EnemyPool<ZAKO_CAPACITY> zakos_;
    EnemyPool<BOSS_CAPACITY> bosses_;
    StageProgress progress_;

    // 自機が何に当たったか（tasks.md T17 の決定5）
    enum class PlayerHit { None, Bullet, Body };
    // ログに出す、当たったものの名前（None はバグ）
    [[nodiscard]] static const char* hit_name(PlayerHit hit);

    // 開始位置（動ける範囲に収めたもの）に自機を置く
    void place_player_at_start(const Params& params);
    // 自機が敵弾か敵の体に当たったか（決定4・5）。敵弾を先に調べ、当たったら体は調べない。
    // player_displacement は、このフレームに自機が動いた分（敵弾の通り道の始点に足す）
    [[nodiscard]] PlayerHit find_player_hit(Vector2 player_displacement, float dt) const;
    // やられたとき（決定6）。ショットの段階を1つ下げる（T18 の決定5）。残機が 0 ならゲームオーバーにする（T19 の決定6。
    // 復活は continue_play で）。そうでなければ、残機を1減らし、敵弾をすべて消し、開始位置から復活させて無敵にする
    void defeat_player(PlayerHit hit, const Params& params, float dt);
    // 敵弾をすべて消し、開始位置から復活させて無敵にする（T17 の決定6）
    void respawn_player(const Params& params, float dt);
    // bullet の通り道がいちばん手前で通る生きている文字を探し、あれば壊して HP を1減らす（判定と壊すことを1つの関数で
    // 行う。tasks.md T16 の決定9・10・11）。当たったら true（弾を消す）。雑魚は、その回に動いた分（Enemy の
    // displacement）を通り道の始点に足して、雑魚から見た弾の動きで調べる（T21 の決定3）。壊したのが '$' なら、そのマスの
    // 中心にアイテムを出す（T18 の決定6）
    [[nodiscard]] bool break_enemy_cell_hit_by(const Bullet& bullet, float dt);
    void draw_enemy(const render::TextRenderer& text, const Enemy& enemy) const;
};

}  // namespace stg
