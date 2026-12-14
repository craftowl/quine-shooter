#pragma once

#include "raylib.h"

#include "game/enemy_pool.h"
#include "game/params.h"
#include "game/zako_behavior.h"

namespace stg {

// 雑魚B（tasks.md T21b）。置いた x を中心に左右へ揺れながら、下へ進む速度を返す。zako_behavior から呼ぶ
Vector2 zako_sway_velocity(const ZakoSwayParams& params, const Enemy& enemy, float dt);
// 雑魚B が撃つ弾（tasks.md T21b）。体が画面と重なってから shot_interval ごとに、aim_direction（自機への向き）へ1発撃つ。
// 撃たない回は数が 0
ZakoShot zako_sway_shot(const ZakoSwayParams& params, const Enemy& enemy, Vector2 aim_direction, float dt);

}  // namespace stg
