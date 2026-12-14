#include "enemies/zako_straight.h"

#include "game/game.h"

namespace stg {

// 雑魚A の挙動（tasks.md T21a の決定3）。体のテキストは、この範囲を data/masks/zako_straight.txt に流し込んだもの。
// 撃つかどうかは、撃つ間隔を update() の回数に丸めて比べる（秒を小数のまま比べると、誤差で1回遅れることがあるため）。
// 使わない引数には名前を付けない（範囲にはコメントを書けないため）
// QUINE-BEGIN zako_straight
Vector2 zako_straight_velocity(const ZakoStraightParams& params, const Enemy&, float) {
    return Vector2{0, params.speed};
}

ZakoShot zako_straight_shot(const ZakoStraightParams& params, const Enemy& enemy, Vector2, float dt) {
    ZakoShot shot{};
    if (enemy.updates_since_shot >= seconds_to_updates(params.shot_interval, dt)) {
        shot.velocities[0] = Vector2{0, params.bullet_speed};
        shot.count = 1;
    }
    return shot;
}
// QUINE-END

}  // namespace stg
