#include "game/player_shot.h"

#include <cassert>
#include <cmath>
#include <limits>

#include "game/game.h"

namespace stg {

void PlayerShot::reset() {
    stage_ = 0;
    // 最初の update() で撃つように、撃つ回数に達した状態にしておく（T14 の決定8、T19 の決定6）
    updates_since_shot_ = std::numeric_limits<int>::max();
}

void PlayerShot::clamp_stage(const ShotParams& params) {
    assert(params.stage_count >= 1 && params.stage_count <= MAX_SHOT_STAGES);
    const int last = static_cast<int>(params.stage_count) - 1;
    if (stage_ > last) {
        stage_ = last;
    }
}

void PlayerShot::update(const ShotParams& params, Vector2 player_position, float dt,
                        BulletPool<PLAYER_BULLET_CAPACITY>& bullets) {
    // 撃つ回数は毎回求める。ホットリロードで interval が変わっても、次の判定から反映される（T14 の決定7）
    if (updates_since_shot_ >= seconds_to_updates(params.interval, dt)) {
        assert(stage_ >= 0 && static_cast<std::size_t>(stage_) < params.stage_count);
        const ShotStage& current = params.stages[static_cast<std::size_t>(stage_)];
        // 並びの順に撃つ。角度は真上が 0 で右が正なので、速度の x は sin、y は −cos に速さを掛ける（T18 の決定2）
        for (std::size_t i = 0; i < current.bullet_count; ++i) {
            const ShotBullet& bullet = current.bullets[i];
            const Vector2 position = {player_position.x + bullet.offset_x, player_position.y + SHOT_SPAWN_OFFSET_Y};
            const float radians = bullet.angle * DEG2RAD;
            const Vector2 velocity = {params.bullet_speed * std::sin(radians), -params.bullet_speed * std::cos(radians)};
            // 満杯なら撃たない（T14 の決定5）。撃てなかった弾を数えるのは、デバッグ機能のあるビルドだけ
            [[maybe_unused]] const bool spawned = bullets.spawn(position, velocity);
#ifdef DEBUG
            if (!spawned) {
                ++dropped_;
            }
#endif
        }
        updates_since_shot_ = 0;
    }
    ++updates_since_shot_;
}

bool PlayerShot::raise_stage(const ShotParams& params) {
    // ログでは 1 から数える（tasks.md T18 の決定5）
    if (static_cast<std::size_t>(stage_) + 1 >= params.stage_count) {
        TraceLog(LOG_INFO, "SHOT: Stage %d, already max (item)", stage_ + 1);
        return false;
    }
    ++stage_;
    TraceLog(LOG_INFO, "SHOT: Stage %d -> %d (item)", stage_, stage_ + 1);
    return true;
}

void PlayerShot::lower_stage() {
    if (stage_ == 0) {
        TraceLog(LOG_INFO, "SHOT: Stage 1, already min (defeated)");
        return;
    }
    --stage_;
    TraceLog(LOG_INFO, "SHOT: Stage %d -> %d (defeated)", stage_ + 2, stage_ + 1);
}

int PlayerShot::stage() const {
    return stage_;
}

#ifdef DEBUG
std::size_t PlayerShot::dropped() const {
    return dropped_;
}

void PlayerShot::set_stage_for_debug(int index) {
    assert(index >= 0 && static_cast<std::size_t>(index) < MAX_SHOT_STAGES);
    stage_ = index;
}
#endif

}  // namespace stg
