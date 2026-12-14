#pragma once

#include "raylib.h"

#include "game/enemy_pool.h"
#include "game/params.h"
#include "game/zako_behavior.h"

namespace stg {

// 雑魚C（tasks.md T21b）。止まる前と抜けるときは下へ speed で進み、止まっている間は 0 を返す。zako_behavior から呼ぶ。
// stop_y に着いたときに位置をそろえて止まったことを記録するのは、zako_behavior の move_zakos（決定4）
Vector2 zako_turret_velocity(const ZakoTurretParams& params, const Enemy& enemy, float dt);
// 雑魚C が撃つ弾（tasks.md T21b）。止まった update() から shot_interval ごとに volley_count 回、aim_direction（自機への
// 向き）とその左右 spread_angle の3発を撃つ。撃たない回は数が 0
ZakoShot zako_turret_shot(const ZakoTurretParams& params, const Enemy& enemy, Vector2 aim_direction, float dt);

}  // namespace stg
