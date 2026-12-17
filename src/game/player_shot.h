#pragma once

#include <cstddef>

#include "raylib.h"

#include "game/bullet_pool.h"
#include "game/params.h"

namespace stg {

// 弾を撃つ位置の、自機の中心からの縦のずれ（自機の文字の上端のあたり。tasks.md T16c の決めたことの2）。
// 起動時に文字の大きさから測ると拡大率で少し変わり、画面によって当たる文字が変わるので、定数にする（ADR 0003）
inline constexpr float SHOT_SPAWN_OFFSET_Y = -3.5f;

// 自機のショット（tasks.md T18 の決定4）。今の段階と撃つ間隔を持つ。弾のプールは Game が持つ
class PlayerShot {
public:
    // 段階を最初に戻し、次の update() ですぐ撃てるようにする（START のとき）
    void reset();
    // ホットリロードで段階の数が減って、今の段階が上限を超えていたら、上限まで下げる。
    // Game::update の最初で呼ぶ（決定2）
    void clamp_stage(const ShotParams& params);
    // 撃つ間隔が来たら、今の段階の並びで bullets に撃つ。満杯で撃てない弾は撃たない（T14 の決定5）。
    // 今の段階は、段階の数より小さい（clamp_stage のあとで呼ぶ）
    void update(const ShotParams& params, Vector2 player_position, float dt, BulletPool<PLAYER_BULLET_CAPACITY>& bullets);
    // アイテムを取ったとき、段階を1つ上げる。上限なら上げずに false を返す（Game が点を入れる。決定5・9、T23 の決定1）。
    // どちらもログを出す
    [[nodiscard]] bool raise_stage(const ShotParams& params);
    // やられたとき、段階を1つ下げる。最初の段階より下にはしない（決定5）。ログを出す
    void lower_stage();
    // 今の段階（0 から数える。ログとデバッグ表示では 1 から数える）
    [[nodiscard]] int stage() const;
#ifdef DEBUG
    // 起動してから、満杯で撃てなかった弾の数の累計（T14 の決定5）
    [[nodiscard]] std::size_t dropped() const;
    // 台本の shot_stage を入れる（tasks.md T18 の決定13）。index は 0 から数え、段階の数より小さい
    void set_stage_for_debug(int index);
#endif

private:
    int stage_ = 0;
    int updates_since_shot_ = 0;  // 前に撃ってから呼ばれた update() の回数
#ifdef DEBUG
    std::size_t dropped_ = 0;
#endif
};

}  // namespace stg
