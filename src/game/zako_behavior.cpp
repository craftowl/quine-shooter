#include "game/zako_behavior.h"

#include <cassert>

#include "core/window.h"
#include "enemies/zako_dummy.h"
#include "enemies/zako_straight.h"
#include "game/wave_data.h"

namespace stg {
namespace {

// 敵の体（マスク全体の四角形）が、画面の外に完全に出たか（tasks.md T16 の決定4）。4辺のどれから出ても true。
// false なら、体が画面と少しでも重なっている（T20 の決定6 の「入った」）
bool is_enemy_off_screen(const Enemy& enemy) {
    const float width = static_cast<float>(enemy.text.columns) * ENEMY_CELL_WIDTH;
    const float height = static_cast<float>(enemy.text.rows) * ENEMY_CELL_HEIGHT;
    return enemy.position.x + width <= 0.0f || enemy.position.y + height <= 0.0f ||
           enemy.position.x >= static_cast<float>(SCREEN_WIDTH) || enemy.position.y >= static_cast<float>(SCREEN_HEIGHT);
}

// 消す敵か（tasks.md T20 の決定6）。画面に入ったあとで外に完全に出たか、入らないまま置ける範囲の外に出たか
bool should_remove_off_screen(const Enemy& enemy) {
    if (enemy.entered) {
        return is_enemy_off_screen(enemy);
    }
    return enemy.position.x < SPAWN_MIN_X || enemy.position.x > SPAWN_MAX_X || enemy.position.y < SPAWN_MIN_Y ||
           enemy.position.y > SPAWN_MAX_Y;
}

// 種類ごとの速度（tasks.md T21a の決定3）。zako_dummy だけは、体の文字を変えないように今の形のまま呼ぶ
Vector2 zako_velocity(const EnemiesParams& params, const Enemy& zako, float dt) {
    switch (zako.kind) {
    case EnemyKind::ZakoDummy:
        return zako_dummy_velocity(params.zako_dummy.speed);
    case EnemyKind::ZakoStraight:
        return zako_straight_velocity(params.zako_straight, zako, dt);
    case EnemyKind::BossDummy:
        break;
    }
    assert(false && "Not a zako");
    return Vector2{0.0f, 0.0f};
}

// 種類ごとに撃つ弾（tasks.md T21a の決定3）。zako_dummy は撃たない
ZakoShot zako_shot(const EnemiesParams& params, const Enemy& zako, Vector2 player_position, float dt) {
    switch (zako.kind) {
    case EnemyKind::ZakoDummy:
        return ZakoShot{};
    case EnemyKind::ZakoStraight:
        return zako_straight_shot(params.zako_straight, zako, player_position, dt);
    case EnemyKind::BossDummy:
        break;
    }
    assert(false && "Not a zako");
    return ZakoShot{};
}

}  // namespace

void move_zakos(const EnemiesParams& params, float dt, EnemyPool<ZAKO_CAPACITY>& zakos) {
    for (Enemy& zako : zakos.enemies()) {
        const Vector2 velocity = zako_velocity(params, zako, dt);
        zako.displacement = Vector2{velocity.x * dt, velocity.y * dt};
        zako.position.x += zako.displacement.x;
        zako.position.y += zako.displacement.y;
        ++zako.age_updates;
        // 画面の外から出す敵は、一度画面に入るまで消さない（T20 の決定6）
        if (!zako.entered && !is_enemy_off_screen(zako)) {
            zako.entered = true;
        }
    }
    zakos.remove_if([](const Enemy& zako) { return should_remove_off_screen(zako); });
}

int shoot_from_zakos(const EnemiesParams& params, Vector2 player_position, float dt, EnemyPool<ZAKO_CAPACITY>& zakos,
                     BulletPool<ENEMY_BULLET_CAPACITY>& enemy_bullets) {
    int dropped = 0;
    for (Enemy& zako : zakos.enemies()) {
        // 撃つ間隔は、体が画面と重なっている間だけ数える。最初の1発は、画面に入ってから間隔がたってから（T21a の決定3）
        if (is_enemy_off_screen(zako)) {
            continue;
        }
        ++zako.updates_since_shot;
        const ZakoShot shot = zako_shot(params, zako, player_position, dt);
        assert(shot.count >= 0 && static_cast<std::size_t>(shot.count) <= MAX_ZAKO_SHOT_BULLETS);
        if (shot.count == 0) {
            continue;
        }
        zako.updates_since_shot = 0;
        // マスクの下端の中央から撃つ（ボスと同じ。T17 の決定2）。満杯なら撃たない（決定8）
        const Vector2 origin = {zako.position.x + static_cast<float>(zako.text.columns) * ENEMY_CELL_WIDTH / 2.0f,
                                zako.position.y + static_cast<float>(zako.text.rows) * ENEMY_CELL_HEIGHT};
        for (int i = 0; i < shot.count; ++i) {
            if (!enemy_bullets.spawn(origin, shot.velocities[static_cast<std::size_t>(i)])) {
                ++dropped;
            }
        }
    }
    return dropped;
}

}  // namespace stg
