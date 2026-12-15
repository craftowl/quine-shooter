#include "game/boss_behavior.h"

#include <cassert>
#include <cmath>
#include <limits>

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

// angle（ラジアン）の向きに speed で1発撃つ。満杯で撃てなければ 1 を返す
int spawn_bullet_at_angle(BulletPool<ENEMY_BULLET_CAPACITY>& bullets, Vector2 origin, float angle, float speed) {
    return spawn_bullet(bullets, origin, {std::cos(angle) * speed, std::sin(angle) * speed});
}

// HP から決まる boss_core の段階（T22 の決定6、T22b の決定1）。「置いたときの HP × 割合」より今の HP が小さければ
// 下回ったとし、float で比べる（650 × 0.34 は float でちょうど 221.0 になり、HP 221 は下回らない）
BossPhase phase_for_hp(const BossCoreParams& params, const Enemy& boss) {
    const float hp = static_cast<float>(boss.hp);
    const float max_hp = static_cast<float>(boss.max_hp);
    if (hp < max_hp * params.phase3_hp_ratio) {
        return BossPhase::Attack3;
    }
    if (hp < max_hp * params.phase2_hp_ratio) {
        return BossPhase::Attack2;
    }
    return BossPhase::Attack1;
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

// boss_core の攻撃2（T22 の決定7、T22b の決定2）。撃たない時間が明けてから間隔ごとに、下端の中央から、腕の数だけ
// 等しい角度で並べた向きに撃つ。1本目の腕は最初の弾で真下を向き、撃つたびに時計回りに進む
int shoot_spiral(const BossCoreSpiralParams& spiral, BossState& state, const Enemy& boss, float dt,
                 BulletPool<ENEMY_BULLET_CAPACITY>& bullets) {
    ++state.updates_since_shot;
    if (state.updates_since_shot < seconds_to_updates(spiral.shot_interval, dt)) {
        return 0;
    }
    state.updates_since_shot = 0;
    const Vector2 origin = bottom_center(boss);
    const float arm_step = 360.0f / static_cast<float>(spiral.arm_count);
    int dropped = 0;
    for (int i = 0; i < spiral.arm_count; ++i) {
        const float angle = (state.spiral_angle + static_cast<float>(i) * arm_step) * DEG2RAD;
        dropped += spawn_bullet_at_angle(bullets, origin, angle, spiral.bullet_speed);
    }
    // 1回に足す角度は範囲の上限で 7200° になりうるので、fmod で 0° 以上 360° 未満に収める（T22b の決定2）
    state.spiral_angle = std::fmod(state.spiral_angle + spiral.rotation_speed * spiral.shot_interval, 360.0f);
    return dropped;
}

// boss_core の攻撃3（T22 の決定7、T22b の決定3）。撃たない時間が明けてから、狙い撃ちと輪を別々に数える。狙い撃ちは
// 下端の中央から自機へ1発。輪は左右の点から交互に（左から）、真下から等しい角度で並べて撃つ
int shoot_ring(const BossCoreRingParams& ring, BossState& state, const Enemy& boss, Vector2 player_position, float dt,
               BulletPool<ENEMY_BULLET_CAPACITY>& bullets) {
    const Vector2 center = bottom_center(boss);
    int dropped = 0;
    ++state.updates_since_aimed;
    if (state.updates_since_aimed >= seconds_to_updates(ring.aimed_interval, dt)) {
        state.updates_since_aimed = 0;
        dropped += spawn_bullet_at_angle(bullets, center, aim_angle(center, player_position), ring.aimed_bullet_speed);
    }
    ++state.updates_since_shot;
    if (state.updates_since_shot >= seconds_to_updates(ring.shot_interval, dt)) {
        state.updates_since_shot = 0;
        const float offset_x = state.next_ring_is_right ? ring.emitter_offset_x : -ring.emitter_offset_x;
        const Vector2 origin = {center.x + offset_x, center.y};
        const float step = 360.0f / static_cast<float>(ring.bullet_count);
        for (int i = 0; i < ring.bullet_count; ++i) {
            const float angle = (90.0f + static_cast<float>(i) * step) * DEG2RAD;
            dropped += spawn_bullet_at_angle(bullets, origin, angle, ring.bullet_speed);
        }
        state.next_ring_is_right = !state.next_ring_is_right;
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

void update_boss_phase(const EnemiesParams& params, BossState& state, const Enemy& boss,
                       BulletPool<ENEMY_BULLET_CAPACITY>& enemy_bullets) {
    if (boss.kind != EnemyKind::BossCore || state.phase == BossPhase::Entering) {
        return;
    }
    const BossPhase next = phase_for_hp(params.boss_core, boss);
    if (static_cast<int>(next) <= static_cast<int>(state.phase)) {
        // 変わらない回は、段階が変わってからの回数を数える（撃たない時間。T22b の決定1）。上限で止めて溢れないようにする
        if (state.updates_since_phase_change < std::numeric_limits<int>::max()) {
            ++state.updates_since_phase_change;
        }
        return;
    }
    // 下回った回に、敵弾をすべて消し、撃たない時間の1回目にする。撃たない時間の途中でも、初めから数え直す（決定8、
    // T22b の決定1）
    TraceLog(LOG_INFO, "BOSS: Phase %s -> %s", boss_phase_name(state.phase), boss_phase_name(next));
    enemy_bullets.clear();
    state.phase = next;
    state.updates_since_phase_change = 1;
    state.updates_since_shot = 0;
    state.updates_since_aimed = 0;
    state.spiral_angle = 90.0f;
    state.next_ring_is_right = false;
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
            return shoot_fan(params.boss_core.fan, state, boss, player_position, dt, bullets);
        case BossPhase::Attack2:
        case BossPhase::Attack3:
            // 段階が変わった回から phase_change_pause の回数の間は撃たず、そのあとの回から間隔を数える（決定8、
            // T22b の決定1）。毎回 params から求めるので、ホットリロードで変えるとすぐ効く
            if (state.updates_since_phase_change <= seconds_to_updates(params.boss_core.phase_change_pause, dt)) {
                return 0;
            }
            if (state.phase == BossPhase::Attack2) {
                return shoot_spiral(params.boss_core.spiral, state, boss, dt, bullets);
            }
            return shoot_ring(params.boss_core.ring, state, boss, player_position, dt, bullets);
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
