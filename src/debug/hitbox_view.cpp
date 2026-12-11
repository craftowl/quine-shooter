#include "debug/hitbox_view.h"

#ifdef DEBUG

#include <algorithm>
#include <cstddef>

namespace stg::debug {
namespace {

// 色と大きさ（tasks.md T16 の決定12、T17 の決定10）。大きさは 480×640 の座標
constexpr Color BODY_CELL_COLOR = RED;
constexpr Color WEAK_POINT_CELL_COLOR = YELLOW;
constexpr Color PLAYER_HITBOX_COLOR = SKYBLUE;
constexpr Color PLAYER_BULLET_POINT_COLOR = MAGENTA;
constexpr Color ENEMY_BULLET_POINT_COLOR = ORANGE;
constexpr Color ITEM_PICKUP_COLOR = LIME;  // 自機の当たり判定の円とゲームの P が空色なので、違う色にする（tasks.md T18 の決定12）
constexpr float CELL_LINE_THICKNESS = 1.0f;
constexpr float BULLET_POINT_RADIUS = 1.0f;
// 自機の当たり判定の輪の太さと分割数。太さはマスの枠と同じく 480×640 の座標で 1px にし、拡大率に合わせて太くする。
// 分割数を 0 にすると raylib が半径から決め、半径 3px では六角形になるので、定数にする
constexpr float PLAYER_HITBOX_LINE_THICKNESS = 1.0f;
constexpr int PLAYER_HITBOX_SEGMENTS = 36;

// 壊れていないマスの枠を描く。マスの幅は 5.5px で、整数の座標に丸めると文字とずれるので、float の四角形で描く
void draw_enemy_cells(const Enemy& enemy) {
    const EnemyText& body = enemy.text;
    for (int row = 0; row < body.rows; ++row) {
        for (int column = 0; column < body.columns; ++column) {
            const std::size_t index = static_cast<std::size_t>(row) * static_cast<std::size_t>(body.columns) +
                                      static_cast<std::size_t>(column);
            if (!enemy.alive_cells[index]) {
                continue;
            }
            const Rectangle cell = {enemy.position.x + static_cast<float>(column) * ENEMY_CELL_WIDTH,
                                    enemy.position.y + static_cast<float>(row) * ENEMY_CELL_HEIGHT, ENEMY_CELL_WIDTH,
                                    ENEMY_CELL_HEIGHT};
            const Color color = body.mask[index] == '$' ? WEAK_POINT_CELL_COLOR : BODY_CELL_COLOR;
            DrawRectangleLinesEx(cell, CELL_LINE_THICKNESS, color);
        }
    }
}

}  // namespace

void draw_hitboxes(const HitboxView& view) {
    for (const Enemy& boss : view.bosses) {
        draw_enemy_cells(boss);
    }
    for (const Enemy& zako : view.zakos) {
        draw_enemy_cells(zako);
    }
    for (const Bullet& bullet : view.player_bullets) {
        DrawCircleV(bullet.position, BULLET_POINT_RADIUS, PLAYER_BULLET_POINT_COLOR);
    }
    for (const Bullet& bullet : view.enemy_bullets) {
        DrawCircleV(bullet.position, BULLET_POINT_RADIUS, ENEMY_BULLET_POINT_COLOR);
    }
    // アイテムの取れる範囲（縁を含む）の円の輪郭
    for (const Item& item : view.items) {
        DrawCircleLinesV(item.position, view.item_pickup_radius, ITEM_PICKUP_COLOR);
    }
    // 自機の当たり判定は輪だけを描き、中の赤い '.'（ゲームの当たり判定の点）を隠さない。半径が太さ以下なら塗りつぶす。
    // 輪は拡大率に合わせて太くなるが、拡大率 1 に近いと画素が抜けて切れるので、閉じた輪郭（実際の画面で 1 ピクセル）も重ねる
    const float inner_radius = std::max(view.player_hitbox_radius - PLAYER_HITBOX_LINE_THICKNESS, 0.0f);
    DrawRing(view.player_position, inner_radius, view.player_hitbox_radius, 0.0f, 360.0f, PLAYER_HITBOX_SEGMENTS,
             PLAYER_HITBOX_COLOR);
    DrawCircleLinesV(view.player_position, view.player_hitbox_radius, PLAYER_HITBOX_COLOR);
}

}  // namespace stg::debug

#endif  // DEBUG
