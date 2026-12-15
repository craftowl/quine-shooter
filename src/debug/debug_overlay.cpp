#include "debug/debug_overlay.h"

#ifdef DEBUG

#include "imgui.h"
#include "raylib.h"
#include "rlImGui.h"

#include "core/fixed_step.h"
#include "debug/allocation_counter.h"

namespace stg::debug {
namespace {

// ステージスキップのボタン（tasks.md T26 の決定6・8）。押せないときは灰色にする。押したら controls.skip に入れる
void skip_button(const char* label, bool enabled, SkipTarget target, DebugControls& controls) {
    ImGui::BeginDisabled(!enabled);
    if (ImGui::Button(label)) {
        controls.skip = target;
    }
    ImGui::EndDisabled();
}

}  // namespace

void init_overlay() {
    rlImGuiSetup(true);
    // imgui.ini を書き出さない（作業ディレクトリにファイルを作らない）
    ImGui::GetIO().IniFilename = nullptr;
}

void shutdown_overlay() {
    rlImGuiShutdown();
}

void draw_overlay(const char* reload_status, const char* scene, const ObjectCounts& counts, DebugControls& controls) {
    rlImGuiBegin();
    ImGui::SetNextWindowPos(ImVec2(8.0f, 8.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Debug", nullptr, ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::Text("FPS: %d", GetFPS());
    ImGui::Text("Frame: %.2f ms", GetFrameTime() * 1000.0f);
    // 前のフレームの確保回数と、起動後の違反の累計（ADR 0007）
    ImGui::Text("Alloc/frame: %d", last_frame_allocations());
    ImGui::Text("Alloc violations: %d", allocation_violations());
    // 今の画面（tasks.md T19 の決定8）
    ImGui::Text("Scene: %s", scene);
    // ステージの進行（tasks.md T20 の決定11）。時間は update() の回数に FIXED_DT を掛けて秒にする
    ImGui::Text("Stage: %zu / %zu", counts.stage, counts.stage_count);
    if (counts.wave == 0) {
        ImGui::TextUnformatted("Wave: -");
    } else {
        ImGui::Text("Wave: %zu / %zu%s", counts.wave, counts.wave_count, counts.boss_wave ? " (boss)" : "");
    }
    const double elapsed = static_cast<double>(counts.phase_updates) * static_cast<double>(FIXED_DT);
    if (counts.phase_limit_updates > 0) {
        const double limit = static_cast<double>(counts.phase_limit_updates) * static_cast<double>(FIXED_DT);
        ImGui::Text("Phase: %s %.2f / %.2f s", counts.phase, elapsed, limit);
    } else {
        ImGui::Text("Phase: %s %.2f s", counts.phase, elapsed);
    }
    // オブジェクトの数（tasks.md T14）
    ImGui::Text("Player bullets: %zu / %zu", counts.player_bullets, counts.player_bullet_capacity);
    ImGui::Text("Player bullets dropped: %zu", counts.player_bullets_dropped);
    ImGui::Text("Shot stage: %zu / %zu", counts.shot_stage, counts.shot_stage_count);
    ImGui::Text("Zako: %zu / %zu", counts.zako, counts.zako_capacity);
    ImGui::Text("Zako dropped: %zu", counts.zakos_dropped);
    ImGui::Text("Boss: %zu / %zu", counts.boss, counts.boss_capacity);
    // ボスの HP（tasks.md T16 の決定14）。ボスがいないときは数を出さない
    if (counts.boss == 0) {
        ImGui::TextUnformatted("Boss HP: -");
    } else {
        ImGui::Text("Boss HP: %d / %d", counts.boss_hp, counts.boss_max_hp);
    }
    // ボスの段階（tasks.md T22 の決定13）
    ImGui::Text("Boss phase: %s", counts.boss_phase);
    // 敵弾と残機（tasks.md T17 の決定11）
    ImGui::Text("Enemy bullets: %zu / %zu", counts.enemy_bullets, counts.enemy_bullet_capacity);
    ImGui::Text("Enemy bullets dropped: %zu", counts.enemy_bullets_dropped);
    // アイテム（tasks.md T18 の決定12）
    ImGui::Text("Items: %zu / %zu", counts.items, counts.item_capacity);
    ImGui::Text("Items dropped: %zu", counts.items_dropped);
    ImGui::Text("Lives: %d", counts.lives);
    // 当たり判定の表示（決定12）。初めは切っておく
    ImGui::Checkbox("Show hitboxes", &controls.show_hitboxes);
    // 無敵とステージスキップ（tasks.md T26 の決定2〜9）。どちらも初めは切っておく
    ImGui::Checkbox("Invincible", &controls.invincible);
    skip_button("Next wave", counts.can_skip_next_wave, SkipTarget::NextWave, controls);
    ImGui::SameLine();
    skip_button("Next stage", counts.can_skip_next_stage, SkipTarget::NextStage, controls);
    ImGui::SameLine();
    skip_button("Boss", counts.can_skip_boss, SkipTarget::Boss, controls);
    // 調整値のホットリロードの最後の結果（tasks.md の T12）。失敗の理由は長いので、折り返す
    if (reload_status[0] != '\0') {
        ImGui::PushTextWrapPos(320.0f);
        ImGui::TextUnformatted("Params:");
        ImGui::TextUnformatted(reload_status);
        ImGui::PopTextWrapPos();
    }
    ImGui::End();
    rlImGuiEnd();
}

}  // namespace stg::debug

#endif  // DEBUG
