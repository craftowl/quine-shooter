#pragma once

#include <array>
#include <cstddef>

#include "raylib.h"

#include "game/bullet_pool.h"
#include "game/enemy_pool.h"
#include "game/params.h"

namespace stg {

// 雑魚が1回に撃てる弾の数の上限（tasks.md T21a の決定3）
inline constexpr std::size_t MAX_ZAKO_SHOT_BULLETS = 8;

// 雑魚が1回に撃つ弾（tasks.md T21a の決定3）。挙動の関数（QUINE 範囲）が返す。count が 0 なら撃たない。
// QUINE 範囲には大文字の定数名を書けないので、範囲の外に置く
struct ZakoShot {
    std::array<Vector2, MAX_ZAKO_SHOT_BULLETS> velocities{};  // px/秒。前から count 個を使う
    int count = 0;                                            // 0 以上 MAX_ZAKO_SHOT_BULLETS 以下
};

// 雑魚を種類ごとの挙動の関数で動かし（tasks.md T21 の決定3、T21a の決定4）、その回に動いた分を displacement に、
// 置いてからの回数を age_updates に入れる。画面に入ったら entered にし、画面に入ったあとで外に出たか、入らないまま
// 置ける範囲の外に出た雑魚を消す（T16 の決定4、T20 の決定6）。速度は毎回 params から求めるので、ホットリロードで
// 速さを変えるとすぐ変わる
void move_zakos(const EnemiesParams& params, float dt, EnemyPool<ZAKO_CAPACITY>& zakos);

// 体が画面と重なっている雑魚の撃つ間隔を数え、種類ごとの挙動の関数が返した弾を、マスクの下端の中央から撃つ
// （T21a の決定3・4）。挙動の関数には、弾が出る点から自機への向きを渡す（T21b の決定2）。満杯で撃てなかった弾の数を返す（デバッグ表示に足す。T17 の決定8）
[[nodiscard]] int shoot_from_zakos(const EnemiesParams& params, Vector2 player_position, float dt,
                                   EnemyPool<ZAKO_CAPACITY>& zakos, BulletPool<ENEMY_BULLET_CAPACITY>& enemy_bullets);

}  // namespace stg
