#include "game/collision.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>

namespace stg {

bool segment_hits_circle(Vector2 from, Vector2 to, Vector2 center, float radius) {
    assert(radius > 0.0f);
    // 線分の上で center にいちばん近い点を求め、その点までの距離を半径と比べる
    const float segment_x = to.x - from.x;
    const float segment_y = to.y - from.y;
    const float length_squared = segment_x * segment_x + segment_y * segment_y;
    float t = 0.0f;
    if (length_squared > 0.0f) {
        t = ((center.x - from.x) * segment_x + (center.y - from.y) * segment_y) / length_squared;
        t = std::clamp(t, 0.0f, 1.0f);
    }
    const float dx = from.x + segment_x * t - center.x;
    const float dy = from.y + segment_y * t - center.y;
    return dx * dx + dy * dy <= radius * radius;
}

bool circle_hits_enemy(const Enemy& enemy, Vector2 center, float radius) {
    assert(radius > 0.0f);
    const EnemyText& body = enemy.text;
    assert(body.columns > 0 && body.rows > 0);
    // 円を囲む四角が重なりうるマスの範囲（体の外は切り詰める）
    const float left = (center.x - radius - enemy.position.x) / ENEMY_CELL_WIDTH;
    const float right = (center.x + radius - enemy.position.x) / ENEMY_CELL_WIDTH;
    const float top = (center.y - radius - enemy.position.y) / ENEMY_CELL_HEIGHT;
    const float bottom = (center.y + radius - enemy.position.y) / ENEMY_CELL_HEIGHT;
    if (right < 0.0f || bottom < 0.0f || left > static_cast<float>(body.columns) ||
        top > static_cast<float>(body.rows)) {
        return false;
    }
    // マスは端を含むので、円の端がちょうど縦（横）の線の上なら、線の左（上）のマスも調べる（ceil から 1 引く）
    const int first_column = std::max(static_cast<int>(std::ceil(left)) - 1, 0);
    const int last_column = std::min(static_cast<int>(std::floor(right)), body.columns - 1);
    const int first_row = std::max(static_cast<int>(std::ceil(top)) - 1, 0);
    const int last_row = std::min(static_cast<int>(std::floor(bottom)), body.rows - 1);
    const float radius_squared = radius * radius;
    for (int row = first_row; row <= last_row; ++row) {
        for (int column = first_column; column <= last_column; ++column) {
            const std::size_t index =
                static_cast<std::size_t>(row) * static_cast<std::size_t>(body.columns) + static_cast<std::size_t>(column);
            if (!enemy.alive_cells[index]) {
                continue;
            }
            // マスの四角の中で center にいちばん近い点までの距離を、半径と比べる
            const float cell_left = enemy.position.x + static_cast<float>(column) * ENEMY_CELL_WIDTH;
            const float cell_top = enemy.position.y + static_cast<float>(row) * ENEMY_CELL_HEIGHT;
            const float nearest_x = std::clamp(center.x, cell_left, cell_left + ENEMY_CELL_WIDTH);
            const float nearest_y = std::clamp(center.y, cell_top, cell_top + ENEMY_CELL_HEIGHT);
            const float dx = nearest_x - center.x;
            const float dy = nearest_y - center.y;
            if (dx * dx + dy * dy <= radius_squared) {
                return true;
            }
        }
    }
    return false;
}

}  // namespace stg
