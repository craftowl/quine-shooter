#pragma once

#include "raylib.h"

#include "game/enemy_pool.h"

namespace stg {

// 自機の当たり判定（tasks.md T17 の決定4）。自機は円、敵弾は点として扱う。円は縁を含む

// 線分（from から to。両端を含む）が、中心 center・半径 radius の円に入るか。自機と敵弾の判定に使う。
// from には、敵弾の前の位置に、そのフレームに自機が動いた分を足して渡す（自機から見た敵弾の通り道）。radius は 0 より大きい
[[nodiscard]] bool segment_hits_circle(Vector2 from, Vector2 to, Vector2 center, float radius);

// 中心 center・半径 radius の円が、enemy の壊れていない '#' か '$' のマス（端を含む四角）に重なるか。
// 自機と敵の体の判定に使う。壊れたマスと '.' のマスには当たらない。radius は 0 より大きい
[[nodiscard]] bool circle_hits_enemy(const Enemy& enemy, Vector2 center, float radius);

}  // namespace stg
