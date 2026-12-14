#include "enemies/zako_sway.h"

#include <cmath>

#include "game/game.h"

namespace stg {

// 雑魚B の挙動（tasks.md T21b の決定3）。体のテキストは、この範囲を data/masks/zako_sway.txt に流し込んだもの。
// 横の速さは、揺れの位置の式「置いた x ＋ 振れ幅 × sin(2π × 時間 ÷ 周期)」から「(目標の x − 今の x) ÷ dt」で求める
// （T21 の決定3）。時間は、その update() のあとの時間 (age_updates + 1) × dt（置いた瞬間から右へ動き始めるため）。
// 撃つかどうかは、撃つ間隔を update() の回数に丸めて比べる（T21a の決定3 と同じ）
// QUINE-BEGIN zako_sway
Vector2 zako_sway_velocity(const ZakoSwayParams& params, const Enemy& enemy, float dt) {
    const float time = static_cast<float>(enemy.age_updates + 1) * dt;
    const float target_x =
        enemy.spawn_position.x + params.sway_amplitude * std::sin(2 * PI * time / params.sway_period);
    return Vector2{(target_x - enemy.position.x) / dt, params.speed};
}

ZakoShot zako_sway_shot(const ZakoSwayParams& params, const Enemy& enemy, Vector2 aim_direction, float dt) {
    ZakoShot shot{};
    if (enemy.updates_since_shot >= seconds_to_updates(params.shot_interval, dt)) {
        shot.velocities[0] = Vector2{aim_direction.x * params.bullet_speed, aim_direction.y * params.bullet_speed};
        shot.count = 1;
    }
    return shot;
}
// QUINE-END

}  // namespace stg
