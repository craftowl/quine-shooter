#include "game/game.h"

// Game のうち、デバッグ機能のあるビルドでだけ使うメンバー関数（tasks.md T26）。game.cpp が 500 行を超えないように分けた
// （T26 の実装の前に、人が決めた）

#ifdef DEBUG

#include <cassert>

#include "raylib.h"

#include "game/wave_data.h"

namespace stg {
namespace {

// デバッグ表示に出すボスの段階（tasks.md T22 の決定13）。撃たない時間の間も、新しい段階の番号を出す（T22b の決定1）
const char* boss_phase_label(BossPhase phase) {
    switch (phase) {
    case BossPhase::Entering:
        return "Entering";
    case BossPhase::Attack1:
        return "1 / 3";
    case BossPhase::Attack2:
        return "2 / 3";
    case BossPhase::Attack3:
        return "3 / 3";
    }
    assert(false && "Unknown BossPhase");
    return "-";
}

}  // namespace

debug::ObjectCounts Game::object_counts(const Params& params) const {
    debug::ObjectCounts counts{.player_bullets = player_bullets_.count(),
                               .player_bullet_capacity = player_bullets_.capacity(),
                               .player_bullets_dropped = shot_.dropped(),
                               .shot_stage = static_cast<std::size_t>(shot_.stage()) + 1,
                               .shot_stage_count = params.shot.stage_count,
                               .zako = zakos_.count(),
                               .zako_capacity = zakos_.capacity(),
                               .boss = bosses_.count(),
                               .boss_capacity = bosses_.capacity(),
                               .boss_hp = bosses_.count() > 0 ? bosses_.enemies()[0].hp : 0,
                               .boss_max_hp = bosses_.count() > 0 ? bosses_.enemies()[0].max_hp : 0,
                               .enemy_bullets = enemy_bullets_.count(),
                               .enemy_bullet_capacity = enemy_bullets_.capacity(),
                               .enemy_bullets_dropped = enemy_bullets_dropped_,
                               .items = items_.count(),
                               .item_capacity = items_.capacity(),
                               .items_dropped = items_dropped_,
                               .lives = lives_};
    // ボスの段階（tasks.md T22 の決定13）。boss_dummy は段階を使わない（T22 の決定4）
    if (bosses_.count() > 0 && bosses_.enemies()[0].kind == EnemyKind::BossCore) {
        counts.boss_phase = boss_phase_label(boss_state_.phase);
    }
    // ステージの進行（tasks.md T20 の決定11）
    progress_.fill_counts(counts);
    return counts;
}

debug::HitboxView Game::hitbox_view() const {
    return {.zakos = zakos_.enemies(),
            .bosses = bosses_.enemies(),
            .player_bullets = player_bullets_.bullets(),
            .enemy_bullets = enemy_bullets_.bullets(),
            .player_position = player_.position,
            .player_hitbox_radius = player_hitbox_radius_,
            .items = items_.items(),
            .item_pickup_radius = item_pickup_radius_};
}

void Game::set_shot_stage_for_debug(int stage) {
    shot_.set_stage_for_debug(stage);
}

void Game::set_invincible_for_debug(bool invincible) {
    if (invincible == invincible_for_debug_) {
        return;
    }
    invincible_for_debug_ = invincible;
    TraceLog(LOG_INFO, "DEBUG: invincible %s", invincible ? "on" : "off");
}

bool Game::can_skip_for_debug(debug::SkipTarget target) const {
    // 頼んだ飛び先が待っている間は、2回目を頼めない（T26 の決定9）
    return !skip_request_.has_value() && progress_.can_skip(target);
}

void Game::request_skip_for_debug(debug::SkipTarget target) {
    assert(can_skip_for_debug(target));
    skip_request_ = target;
}

void Game::cancel_skip_for_debug(const char* reason) {
    if (!skip_request_.has_value()) {
        return;
    }
    TraceLog(LOG_WARNING, "DEBUG: skip to %s canceled (%s)", debug::skip_target_name(*skip_request_), reason);
    skip_request_.reset();
}

}  // namespace stg

#endif  // DEBUG
