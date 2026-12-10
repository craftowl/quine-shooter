#pragma once

#include <array>
#include <cstddef>

#include "raylib.h"

#include "core/input.h"
#include "enemies/enemy_text.h"
#include "game/bullet_pool.h"
#include "game/enemy_pool.h"
#include "game/params.h"
#include "game/player.h"
#include "render/text_renderer.h"

#ifdef DEBUG
#include "debug/debug_overlay.h"
#include "debug/hitbox_view.h"
#endif

namespace stg {

// 自機の弾のプールの容量（tasks.md T14 の決定4）
inline constexpr std::size_t PLAYER_BULLET_CAPACITY = 256;
// 敵のプールの容量（tasks.md T16 の決定5）。雑魚は T20 で見直す。ボスは requirements.md で1体
inline constexpr std::size_t ZAKO_CAPACITY = 32;
inline constexpr std::size_t BOSS_CAPACITY = 1;
// 仮の出し方で置く雑魚の数（tasks.md T16 の決定3）
inline constexpr std::size_t ZAKO_SPAWN_COUNT = 3;
// 敵弾のプールの容量（tasks.md T17 の決定8）。T21・T22 で見直す
inline constexpr std::size_t ENEMY_BULLET_CAPACITY = 1024;

// seconds 秒が何回の update() に当たるか（tasks.md T14 の決定7、T17 の決定13）。seconds ÷ dt を、いちばん近い
// 整数に丸める（最小 1）。seconds は 0 より大きく 10 以下、dt は 0 より大きい
[[nodiscard]] int seconds_to_updates(float seconds, float dt);

// ゲームの状態と、その更新と描画（tasks.md T12a）
class Game {
public:
    // 起動時に1回だけ呼ぶ。文字の大きさから、自機の動ける範囲と弾を描く位置のずれを決め、敵のテキストを探し、
    // 雑魚を置く位置を決める（tasks.md T19 の決定6）。text は読み込み済み
    void init(const render::TextRenderer& text);
    // プレイを始めるたびに呼ぶ（タイトルで START を選んだとき）。自機を開始位置に置き、残機を最初の数にし、
    // 弾をすべて消し、敵を置き直し、撃つ間隔を数え直す（決定6）。init のあとに呼ぶ
    void reset(const Params& params);
    // ゲームオーバーの間は呼ばない（呼んだらバグ）
    void update(const InputState& input, const Params& params, float dt);
    // text.begin() と text.end() の間で呼ぶ（begin と end は main.cpp が呼ぶ。どちらも const ではないため）
    void draw(const render::TextRenderer& text) const;

    // 残機 0 で当たったか（tasks.md T19 の決定6）。reset と continue_play で false に戻る
    [[nodiscard]] bool is_game_over() const;
    // CONTINUE（requirements.md §1）。残機を最初の数に戻し、敵弾をすべて消し、開始位置から復活させて無敵にする
    // （T17 の決定6 で、やられたときにすることと同じ）。ゲームオーバーの間だけ呼ぶ
    void continue_play(const Params& params, float dt);

#ifdef DEBUG
    // デバッグ表示に出すオブジェクトの数（tasks.md T14 の決定11）
    [[nodiscard]] debug::ObjectCounts object_counts() const;
    // 当たり判定の表示に渡すもの（tasks.md T16 の決定12）。プールの中を指すので、同じフレームの描画の中だけで使う
    [[nodiscard]] debug::HitboxView hitbox_view() const;
#endif

private:
    Player player_;
    Rectangle player_movable_area_{};  // 当たり判定の中心が動ける範囲。start で、自機の文字の大きさから決める

    BulletPool<PLAYER_BULLET_CAPACITY> player_bullets_;
    int updates_since_shot_ = 0;        // 前に撃ってから呼ばれた update() の回数
    Vector2 bullet_draw_offset_{};      // 弾の文字の中心を位置に合わせて描くときの、draw_text に渡す位置のずれ
#ifdef DEBUG
    std::size_t player_bullets_dropped_ = 0;  // 満杯で撃てなかった回数の累計（tasks.md T14 の決定5）
#endif

    // 残機と復活（tasks.md T17 の決定6・7）
    int lives_ = 0;                    // 残機（0 で当たるとゲームオーバー）
    bool game_over_ = false;           // 残機 0 で当たった（tasks.md T19 の決定6）
    int invincible_updates_ = 0;       // 無敵が残っている update() の回数。0 なら当たる
    float player_hitbox_radius_ = 0.0f;  // 最後の update() で使った当たり判定の半径（当たり判定の表示に渡す）

    // 敵弾（tasks.md T17 の決定2・8・9）
    BulletPool<ENEMY_BULLET_CAPACITY> enemy_bullets_;
    int updates_since_boss_shot_ = 0;  // ボスを置いてから、または前に撃ってから呼ばれた update() の回数
    Vector2 enemy_bullet_draw_offset_{};
#ifdef DEBUG
    std::size_t enemy_bullets_dropped_ = 0;  // 満杯で撃てなかった回数の累計（決定8）
#endif

    // 敵（tasks.md T16a）。仮の出し方で置く（決定3）
    EnemyPool<ZAKO_CAPACITY> zakos_;
    EnemyPool<BOSS_CAPACITY> bosses_;
    EnemyText zako_text_{};  // 雑魚 zako_dummy の体のテキスト。start で、埋め込んだデータから探す
    EnemyText boss_text_{};  // ボス boss_dummy の体のテキスト
    std::array<Vector2, ZAKO_SPAWN_COUNT> zako_spawn_positions_{};  // 雑魚を置く左上。start で、雑魚の幅から決める

    // 自機が何に当たったか（tasks.md T17 の決定5）
    enum class PlayerHit { None, Bullet, Body };
    // ログに出す、当たったものの名前（None はバグ）
    [[nodiscard]] static const char* hit_name(PlayerHit hit);

    void spawn_zakos(int hp);
    void spawn_boss(int hp);
    // 開始位置（動ける範囲に収めたもの）に自機を置く
    void place_player_at_start(const Params& params);
    // 自機が敵弾か敵の体に当たったか（決定4・5）。敵弾を先に調べ、当たったら体は調べない。
    // player_displacement は、このフレームに自機が動いた分（敵弾の通り道の始点に足す）
    [[nodiscard]] PlayerHit find_player_hit(Vector2 player_displacement, float dt) const;
    // やられたとき（決定6）。残機が 0 ならゲームオーバーにする（T19 の決定6。復活は continue_play で）。
    // そうでなければ、残機を1減らし、敵弾をすべて消し、開始位置から復活させて無敵にする
    void defeat_player(PlayerHit hit, const Params& params, float dt);
    // 敵弾をすべて消し、開始位置から復活させて無敵にする（T17 の決定6）
    void respawn_player(const Params& params, float dt);
    // ボスが、撃つ瞬間の自機の位置へ向けて撃つ（決定2）
    void shoot_from_bosses(const Params& params, float dt);
    // bullet の通り道がいちばん手前で通る生きている文字を探し、あれば壊して HP を1減らす（判定と壊すことを1つの関数で
    // 行う。tasks.md T16 の決定9・10・11）。当たったら true（弾を消す）。zako_displacement は、このフレームに雑魚が
    // 動いた分（通り道の始点に足して、雑魚から見た弾の動きで調べる）
    [[nodiscard]] bool break_enemy_cell_hit_by(const Bullet& bullet, Vector2 zako_displacement, float dt);
    void draw_enemy(const render::TextRenderer& text, const Enemy& enemy) const;
};

}  // namespace stg
