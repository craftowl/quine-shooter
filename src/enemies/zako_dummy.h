#pragma once

#include "raylib.h"

namespace stg {

// 仮の雑魚。speed（px/秒）でまっすぐ下へ進む速度を返す
// zako_behavior から呼ぶ（tasks.md T16a、T21a の決定3）。T21 からは、テスト用の台本のウェーブ定義からだけ使う（T21 の決定5）
Vector2 zako_dummy_velocity(float speed);

}  // namespace stg
