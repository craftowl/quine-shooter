#pragma once

#ifdef DEBUG

#include <span>

#include "raylib.h"

#include "game/bullet_pool.h"
#include "game/enemy_pool.h"
#include "game/item_pool.h"

namespace stg::debug {

// 当たり判定の表示に渡すもの（tasks.md T16 の決定12、T16b の着手前に決めたことの2）。すべて読み取り専用。
// span は Game のプールの中を指すので、同じフレームの描画の中だけで使う（update() のあとは hitbox_view() で取り直す）
struct HitboxView {
    std::span<const Enemy> zakos;
    std::span<const Enemy> bosses;
    std::span<const Bullet> player_bullets;
    std::span<const Bullet> enemy_bullets;  // tasks.md T17 の決定10
    Vector2 player_position{};
    float player_hitbox_radius = 0.0f;      // 自機の当たり判定の円の半径（params の値）
    std::span<const Item> items;            // tasks.md T18 の決定12
    float item_pickup_radius = 0.0f;        // アイテムの取れる範囲の円の半径（params の値）
};

// 壊れていない '#' のマスの枠を赤、'$' のマスの枠を黄色、自機の当たり判定の円の輪郭を水色（半径が 1px 以下なら塗りつぶす）、自機の弾の位置を
// マゼンタの点、敵弾の位置をオレンジの点、アイテムの取れる範囲の円の輪郭をライム色で、図形で重ねて描く。text_renderer.begin() と end() の間で、game.draw のあとに呼ぶ
void draw_hitboxes(const HitboxView& view);

}  // namespace stg::debug

#endif  // DEBUG
