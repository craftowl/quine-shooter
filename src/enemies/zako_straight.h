#pragma once

#include "raylib.h"

#include "game/enemy_pool.h"
#include "game/params.h"
#include "game/zako_behavior.h"

namespace stg {

// 雑魚A（tasks.md T21a）。まっすぐ下へ進む速度を返す。zako_behavior から呼ぶ
Vector2 zako_straight_velocity(const ZakoStraightParams& params, const Enemy& enemy, float dt);
// 雑魚A が撃つ弾（tasks.md T21a）。体が画面と重なってから shot_interval ごとに、真下へ1発撃つ。撃たない回は数が 0
ZakoShot zako_straight_shot(const ZakoStraightParams& params, const Enemy& enemy, Vector2 player_position, float dt);

}  // namespace stg
