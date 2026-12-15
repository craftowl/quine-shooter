#pragma once

#include "raylib.h"

#include "game/bullet_pool.h"
#include "game/enemy_pool.h"
#include "game/params.h"

namespace stg {

// ボスの攻撃の段階（tasks.md T22 の決定6・13）。T22a は Entering と Attack1 だけを使う
enum class BossPhase { Entering, Attack1, Attack2, Attack3 };

// ボスの状態（T22 の決定11）。ボスは1体なので Game が1つ持つ。ボスがいない間と reset で初めの値に戻す。
// boss_dummy は段階を使わない（T22 の決定4）
struct BossState {
    BossPhase phase = BossPhase::Entering;
    int updates_since_shot = 0;  // 撃ち始めてから、または前に撃ってから呼ばれた update() の回数
};

// デバッグ表示とログに出す段階の名前（"Entering"、"1"、"2"、"3"）
[[nodiscard]] const char* boss_phase_name(BossPhase phase);

// ボスを動かす。boss_core は止まる位置（Enemy の spawn_position）まで下へ入ってきて、着いた回にその y にそろえ、
// 段階を Attack1 にする（決定4）。入ってくる間の y は、置いてからの回数から毎回求める（決定4）。動いた分を Enemy の
// displacement に書く。boss_dummy は動かない
void move_boss(const EnemiesParams& params, BossState& state, Enemy& boss, float dt);

// ボスが撃つ（boss_core は決定7 の攻撃、boss_dummy は今の撃ち方）。満杯で撃てなかった弾の数を返す
[[nodiscard]] int shoot_from_boss(const EnemiesParams& params, BossState& state, const Enemy& boss,
                                  Vector2 player_position, float dt, BulletPool<ENEMY_BULLET_CAPACITY>& bullets);

// 自機の弾が当たるか。種類で決め、boss_dummy はいつも当たり、boss_core は段階が Entering でない間だけ当たる（決定4）
[[nodiscard]] bool is_boss_hittable(const BossState& state, const Enemy& boss);

}  // namespace stg
