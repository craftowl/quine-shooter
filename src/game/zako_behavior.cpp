#include "game/zako_behavior.h"

#include <cassert>
#include <cmath>

#include "core/window.h"
#include "enemies/zako_dummy.h"
#include "enemies/zako_straight.h"
#include "enemies/zako_sway.h"
#include "enemies/zako_turret.h"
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
    case EnemyKind::ZakoSway:
        return zako_sway_velocity(params.zako_sway, zako, dt);
    case EnemyKind::ZakoTurret:
        return zako_turret_velocity(params.zako_turret, zako, dt);
    case EnemyKind::BossDummy:
    case EnemyKind::BossCore:
        break;
    }
    assert(false && "Not a zako");
    return Vector2{0.0f, 0.0f};
}

// 種類ごとに撃つ弾（tasks.md T21a の決定3、T21b の決定2）。zako_dummy は撃たない
ZakoShot zako_shot(const EnemiesParams& params, const Enemy& zako, Vector2 aim_direction, float dt) {
    switch (zako.kind) {
    case EnemyKind::ZakoDummy:
        return ZakoShot{};
    case EnemyKind::ZakoStraight:
        return zako_straight_shot(params.zako_straight, zako, aim_direction, dt);
    case EnemyKind::ZakoSway:
        return zako_sway_shot(params.zako_sway, zako, aim_direction, dt);
    case EnemyKind::ZakoTurret:
        return zako_turret_shot(params.zako_turret, zako, aim_direction, dt);
    case EnemyKind::BossDummy:
    case EnemyKind::BossCore:
        break;
    }
    assert(false && "Not a zako");
    return ZakoShot{};
}

// 弾が出る点から自機への、長さ1の向き（tasks.md T21b の決定2）。自機が弾の出る点と重なって向きが求められない
// （長さが 0）ときは、真下
Vector2 aim_direction_to(Vector2 origin, Vector2 player_position) {
    const float dx = player_position.x - origin.x;
    const float dy = player_position.y - origin.y;
    const float length = std::sqrt(dx * dx + dy * dy);
    if (!(length > 0.0f)) {
        return Vector2{0.0f, 1.0f};
    }
    return Vector2{dx / length, dy / length};
}

}  // namespace

void move_zakos(const EnemiesParams& params, float dt, EnemyPool<ZAKO_CAPACITY>& zakos) {
    for (Enemy& zako : zakos.enemies()) {
        const Vector2 velocity = zako_velocity(params, zako, dt);
        const Vector2 previous = zako.position;
        zako.displacement = Vector2{velocity.x * dt, velocity.y * dt};
        zako.position.x += zako.displacement.x;
        zako.position.y += zako.displacement.y;
        // まだ止まっていない雑魚C は、stop_y で止める（tasks.md T21b の決定4）。前の y がすでに stop_y 以上なら、
        // 動かさずにその場で止める（stop_y より下に置いたときと、ホットリロードで stop_y を上へ変えたとき。上へは
        // 戻さない）。そうでなく、動いたあとの y が stop_y 以上になるなら、位置を stop_y にそろえる（速度 × dt を
        // 足すと、小数の誤差で stop_y にちょうどならないため）
        bool stopped = false;
        if (zako.kind == EnemyKind::ZakoTurret && zako.stop_age_updates < 0) {
            const float stop_y = params.zako_turret.stop_y;
            if (previous.y >= stop_y) {
                zako.position = previous;
                zako.displacement = Vector2{0.0f, 0.0f};
                stopped = true;
            } else if (zako.position.y >= stop_y) {
                zako.position.y = stop_y;
                zako.displacement.y = stop_y - previous.y;
                stopped = true;
            }
        }
        ++zako.age_updates;
        // 止まった回を、止まってからの回数の 0 にする（age_updates を増やしたあとの値。決定4）
        if (stopped) {
            zako.stop_age_updates = zako.age_updates;
        }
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
        // マスクの下端の中央から撃つ（ボスと同じ。T17 の決定2）。満杯なら撃たない（決定8）
        const Vector2 origin = {zako.position.x + static_cast<float>(zako.text.columns) * ENEMY_CELL_WIDTH / 2.0f,
                                zako.position.y + static_cast<float>(zako.text.rows) * ENEMY_CELL_HEIGHT};
        const ZakoShot shot = zako_shot(params, zako, aim_direction_to(origin, player_position), dt);
        assert(shot.count >= 0 && static_cast<std::size_t>(shot.count) <= MAX_ZAKO_SHOT_BULLETS);
        if (shot.count == 0) {
            continue;
        }
        zako.updates_since_shot = 0;
        for (int i = 0; i < shot.count; ++i) {
            if (!enemy_bullets.spawn(origin, shot.velocities[static_cast<std::size_t>(i)])) {
                ++dropped;
            }
        }
    }
    return dropped;
}

}  // namespace stg
