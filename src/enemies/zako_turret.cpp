#include "enemies/zako_turret.h"

#include <cmath>
#include <cstddef>

#include "game/game.h"

namespace stg {

// 雑魚C の挙動（tasks.md T21b の決定4）。体のテキストは、この範囲を data/masks/zako_turret.txt に流し込んだもの。
// 止まってからの回数は、止まった回を 0 にそろえる。速度は「その update() のあと」で数えた回数
// （age_updates + 1 − stop_age_updates）が止まる時間（volley_count × 間隔の回数）に届くまで 0 にする。撃つのは、
// age_updates を増やしたあとの回数（age_updates − stop_age_updates）が間隔の回数の倍数で、止まる時間より小さい回。
// 止まる前（stop_age_updates が負）は、下へ speed で進み、撃たない。扇は i を 0〜2 で回し、i − 1 で左右に開く
// （範囲に書ける数は 0、1、2、0.5 だけのため）
// QUINE-BEGIN zako_turret
Vector2 zako_turret_velocity(const ZakoTurretParams& params, const Enemy& enemy, float dt) {
    if (enemy.stop_age_updates >= 0 && enemy.age_updates + 1 - enemy.stop_age_updates <
                                           params.volley_count * seconds_to_updates(params.shot_interval, dt)) {
        return Vector2{0, 0};
    }
    return Vector2{0, params.speed};
}

ZakoShot zako_turret_shot(const ZakoTurretParams& params, const Enemy& enemy, Vector2 aim_direction, float dt) {
    ZakoShot shot{};
    const int interval = seconds_to_updates(params.shot_interval, dt);
    const int since_stop = enemy.age_updates - enemy.stop_age_updates;
    if (enemy.stop_age_updates < 0 || since_stop % interval != 0 || since_stop >= params.volley_count * interval) {
        return shot;
    }
    const float aim_angle = std::atan2(aim_direction.y, aim_direction.x);
    for (int i = 0; i <= 2; ++i) {
        const float angle = aim_angle + static_cast<float>(i - 1) * params.spread_angle * DEG2RAD;
        shot.velocities[static_cast<std::size_t>(i)] =
            Vector2{std::cos(angle) * params.bullet_speed, std::sin(angle) * params.bullet_speed};
        ++shot.count;
    }
    return shot;
}
// QUINE-END

}  // namespace stg
