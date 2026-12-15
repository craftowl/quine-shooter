#pragma once

#include "raylib.h"

#include "game/bullet_pool.h"
#include "game/enemy_pool.h"
#include "game/params.h"

namespace stg {

// ボスの攻撃の段階（tasks.md T22 の決定6・13）。Entering から順に進み、戻らない
enum class BossPhase { Entering, Attack1, Attack2, Attack3 };

// ボスの状態（T22 の決定11）。ボスは1体なので Game が1つ持つ。ボスがいない間と reset で初めの値に戻す。
// boss_dummy は段階を使わない（T22 の決定4）
struct BossState {
    BossPhase phase = BossPhase::Entering;
    int updates_since_shot = 0;          // 撃ち始めてから、または前に撃ってから呼ばれた update() の回数（扇・渦・輪）
    int updates_since_phase_change = 0;  // 段階が変わった回から呼ばれた update() の回数（撃たない時間。T22b の決定1）
    float spiral_angle = 0.0f;           // 渦の1本目の腕の、次に撃つ向き（度。真下が 90 で、時計回りに増える）
    int updates_since_aimed = 0;         // 攻撃3 の狙い撃ちを、撃ち始めてから、または前に撃ってから呼ばれた回数
    bool next_ring_is_right = false;     // 攻撃3 の次の輪を、右の点から撃つか
};

// デバッグ表示とログに出す段階の名前（"Entering"、"1"、"2"、"3"）
[[nodiscard]] const char* boss_phase_name(BossPhase phase);

// ボスを動かす。boss_core は止まる位置（Enemy の spawn_position）まで下へ入ってきて、着いた回にその y にそろえ、
// 段階を Attack1 にする（決定4）。入ってくる間の y は、置いてからの回数から毎回求める（決定4）。動いた分を Enemy の
// displacement に書く。boss_dummy は動かない
void move_boss(const EnemiesParams& params, BossState& state, Enemy& boss, float dt);

// ボスの段階を進める（T22 の決定6・8）。boss_core の HP が割合を下回ったら、次の段階にし、敵弾をすべて消し、
// 撃たない時間に入り、ログに出す。2つの割合をまたいだら攻撃3 にする。入ってくる間と boss_dummy では何もしない
void update_boss_phase(const EnemiesParams& params, BossState& state, const Enemy& boss,
                       BulletPool<ENEMY_BULLET_CAPACITY>& enemy_bullets);

// ボスが撃つ（boss_core は決定7 の攻撃、boss_dummy は今の撃ち方）。boss_core は、段階が変わってから撃たない時間の間は
// 撃たない（決定8）。満杯で撃てなかった弾の数を返す
[[nodiscard]] int shoot_from_boss(const EnemiesParams& params, BossState& state, const Enemy& boss,
                                  Vector2 player_position, float dt, BulletPool<ENEMY_BULLET_CAPACITY>& bullets);

// 自機の弾が当たるか。種類で決め、boss_dummy はいつも当たり、boss_core は段階が Entering でない間だけ当たる（決定4）
[[nodiscard]] bool is_boss_hittable(const BossState& state, const Enemy& boss);

}  // namespace stg
