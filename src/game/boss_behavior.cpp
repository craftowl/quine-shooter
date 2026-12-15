#include "game/boss_behavior.h"

#include <cassert>
#include <cmath>

#include "game/game.h"
#include "game/wave_data.h"

namespace stg {
namespace {

// マスクの下端の中央（ボスの弾が出る点。tasks.md T17 の決定2、T22 の決定5・7）
Vector2 bottom_center(const Enemy& boss) {
    return {boss.position.x + static_cast<float>(boss.text.columns) * ENEMY_CELL_WIDTH / 2.0f,
            boss.position.y + static_cast<float>(boss.text.rows) * ENEMY_CELL_HEIGHT};
}

// origin から target への向きの角度（ラジアン）。同じ位置なら真下（T22 の決定7、T21b の決定2）
float aim_angle(Vector2 origin, Vector2 target) {
    const float dx = target.x - origin.x;
    const float dy = target.y - origin.y;
    if (dx == 0.0f && dy == 0.0f) {
        return PI / 2.0f;
    }
    return std::atan2(dy, dx);
}

// 1発撃つ。満杯で撃てなければ 1 を返す（数えるのは呼ぶ側。T17 の決定8）
int spawn_bullet(BulletPool<ENEMY_BULLET_CAPACITY>& bullets, Vector2 origin, Vector2 velocity) {
    return bullets.spawn(origin, velocity) ? 0 : 1;
}

// boss_dummy の撃ち方（tasks.md T17 の決定2。game.cpp の shoot_from_bosses から移した）。置いた回から数え、間隔ごとに、
// マスクの下端の中央から、撃つ瞬間の自機の位置へ向けて1発撃つ。同じ位置なら真下
int shoot_from_boss_dummy(const BossDummyParams& params, BossState& state, const Enemy& boss, Vector2 player_position,
                          float dt, BulletPool<ENEMY_BULLET_CAPACITY>& bullets) {
    ++state.updates_since_shot;
    if (state.updates_since_shot < seconds_to_updates(params.shot_interval, dt)) {
        return 0;
    }
    state.updates_since_shot = 0;
    const float speed = params.bullet_speed;
    const Vector2 origin = bottom_center(boss);
    const float dx = player_position.x - origin.x;
    const float dy = player_position.y - origin.y;
    const float distance = std::sqrt(dx * dx + dy * dy);
    const Vector2 velocity =
        distance > 0.0f ? Vector2{dx / distance * speed, dy / distance * speed} : Vector2{0.0f, speed};
    return spawn_bullet(bullets, origin, velocity);
}

// boss_core の攻撃1（T22 の決定7）。止まってから間隔ごとに、マスクの下端の中央から、自機を狙った向きを中心に、
// 隣り合う間が spread_angle の way_count 発を左右対称に撃つ
int shoot_fan(const BossCoreFanParams& fan, BossState& state, const Enemy& boss, Vector2 player_position, float dt,
              BulletPool<ENEMY_BULLET_CAPACITY>& bullets) {
    ++state.updates_since_shot;
    if (state.updates_since_shot < seconds_to_updates(fan.shot_interval, dt)) {
        return 0;
    }
    state.updates_since_shot = 0;
    const Vector2 origin = bottom_center(boss);
    const float center = aim_angle(origin, player_position);
    const float middle = static_cast<float>(fan.way_count - 1) / 2.0f;
    int dropped = 0;
    for (int i = 0; i < fan.way_count; ++i) {
        const float angle = center + (static_cast<float>(i) - middle) * fan.spread_angle * DEG2RAD;
        const Vector2 velocity = {std::cos(angle) * fan.bullet_speed, std::sin(angle) * fan.bullet_speed};
        dropped += spawn_bullet(bullets, origin, velocity);
    }
    return dropped;
}

}  // namespace

const char* boss_phase_name(BossPhase phase) {
    switch (phase) {
    case BossPhase::Entering:
        return "Entering";
    case BossPhase::Attack1:
        return "1";
    case BossPhase::Attack2:
        return "2";
    case BossPhase::Attack3:
        return "3";
    }
    assert(false && "Unknown BossPhase");
    return "Unknown";
}

void move_boss(const EnemiesParams& params, BossState& state, Enemy& boss, float dt) {
    boss.displacement = {0.0f, 0.0f};
    if (boss.kind != EnemyKind::BossCore || state.phase != BossPhase::Entering) {
        // boss_dummy と、止まったあとの boss_core は動かない
        return;
    }
    // 体の下端が画面の上端に接する所から入ってくる。y は足していかず、置いてからの回数から求める（float の誤差を
    // ためないため。T22 の決定4）。この update() のあとの位置にする
    const float start_y = -static_cast<float>(boss.text.rows) * ENEMY_CELL_HEIGHT;
    const float stop_y = boss.spawn_position.y;
    float y = start_y + params.boss_core.enter_speed * (static_cast<float>(boss.age_updates + 1) * dt);
    if (y >= stop_y) {
        y = stop_y;
        state.phase = BossPhase::Attack1;
        state.updates_since_shot = 0;
        TraceLog(LOG_INFO, "BOSS: Stopped, phase %s", boss_phase_name(state.phase));
    }
    boss.displacement = {0.0f, y - boss.position.y};
    boss.position.y = y;
    ++boss.age_updates;
}

int shoot_from_boss(const EnemiesParams& params, BossState& state, const Enemy& boss, Vector2 player_position,
                    float dt, BulletPool<ENEMY_BULLET_CAPACITY>& bullets) {
    switch (boss.kind) {
    case EnemyKind::BossDummy:
        return shoot_from_boss_dummy(params.boss_dummy, state, boss, player_position, dt, bullets);
    case EnemyKind::BossCore:
        switch (state.phase) {
        case BossPhase::Entering:
            // 入ってくる間は撃たない（T22 の決定4）
            return 0;
        case BossPhase::Attack1:
        case BossPhase::Attack2:
        case BossPhase::Attack3:
            // 攻撃2・3 は T22b。それまでは攻撃1 だけを使う
            return shoot_fan(params.boss_core.fan, state, boss, player_position, dt, bullets);
        }
        break;
    case EnemyKind::ZakoDummy:
    case EnemyKind::ZakoStraight:
    case EnemyKind::ZakoSway:
    case EnemyKind::ZakoTurret:
        break;
    }
    assert(false && "Not a boss");
    return 0;
}

bool is_boss_hittable(const BossState& state, const Enemy& boss) {
    return boss.kind != EnemyKind::BossCore || state.phase != BossPhase::Entering;
}

}  // namespace stg
