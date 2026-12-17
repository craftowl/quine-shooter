#include "game/stage_progress.h"

#include <cassert>
#include <optional>
#include <string_view>

#include "core/window.h"
#include "game/game.h"

namespace stg {
namespace {

constexpr std::string_view ZAKO_DUMMY_ID = "zako_dummy";
constexpr std::string_view ZAKO_STRAIGHT_ID = "zako_straight";
constexpr std::string_view ZAKO_SWAY_ID = "zako_sway";
constexpr std::string_view ZAKO_TURRET_ID = "zako_turret";
constexpr std::string_view BOSS_DUMMY_ID = "boss_dummy";
constexpr std::string_view BOSS_CORE_ID = "boss_core";

// 「STAGE n」と「ALL CLEAR」の位置と色（tasks.md T20 の決定4）。縦はメニューの見出しと同じ（T19 の HEADING_Y）
constexpr float TITLE_Y = 260.0f;
constexpr Color TITLE_COLOR = RAYWHITE;

// 埋め込んだ敵の体のテキスト。埋め込みはビルドのときに quine_pack が作るので、ないのはバグ（ADR 0006）
EnemyText find_embedded_enemy(std::string_view id) {
    const std::optional<EnemyText> text = find_enemy_text(id);
    assert(text.has_value());
    return *text;
}

#ifdef DEBUG
const char* phase_name(StageProgress::Phase phase) {
    switch (phase) {
    case StageProgress::Phase::StageTitle:
        return "StageTitle";
    case StageProgress::Phase::Waves:
        return "Waves";
    case StageProgress::Phase::AllClear:
        return "AllClear";
    case StageProgress::Phase::Finished:
        return "Finished";
    }
    assert(false && "Unknown Phase");
    return "Unknown";
}
#endif

}  // namespace

void StageProgress::init(const WaveData& waves) {
    assert(!waves.stages.empty());
    waves_ = &waves;
    zako_dummy_text_ = find_embedded_enemy(ZAKO_DUMMY_ID);
    zako_straight_text_ = find_embedded_enemy(ZAKO_STRAIGHT_ID);
    zako_sway_text_ = find_embedded_enemy(ZAKO_SWAY_ID);
    zako_turret_text_ = find_embedded_enemy(ZAKO_TURRET_ID);
    boss_dummy_text_ = find_embedded_enemy(BOSS_DUMMY_ID);
    boss_core_text_ = find_embedded_enemy(BOSS_CORE_ID);
}

void StageProgress::reset() {
    assert(waves_ != nullptr);
    phase_ = Phase::StageTitle;
    stage_index_ = 0;
    wave_index_ = 0;
    phase_updates_ = 0;
    limit_updates_ = 0;
    TraceLog(LOG_INFO, "STAGE: Stage 1 title");
}

const Stage& StageProgress::current_stage() const {
    assert(waves_ != nullptr && stage_index_ < waves_->stages.size());
    return waves_->stages[stage_index_];
}

const Wave& StageProgress::current_wave() const {
    const Stage& stage = current_stage();
    assert(wave_index_ < stage.waves.size());
    return stage.waves[wave_index_];
}

void StageProgress::spawn_wave(const Params& params, EnemyPool<ZAKO_CAPACITY>& zakos,
                               EnemyPool<BOSS_CAPACITY>& bosses) {
    const Wave& wave = current_wave();
    int spawned_zakos = 0;
    int dropped_zakos = 0;
    // 満杯なら置かずに飛ばす（決定7）。HP と点は置くときの params の値（T16 の決定11、T23 の決定8）。テキストと HP と点は
    // 種類ごとに選ぶ（T21a の決定4）
    const auto spawn_zako = [&](const WaveSpawn& spawn, const EnemyText& text, int hp, EnemyScoreParams score) {
        if (zakos.spawn(spawn.kind, text, spawn.position, hp, score)) {
            ++spawned_zakos;
        } else {
            ++dropped_zakos;
        }
    };
    for (const WaveSpawn& spawn : wave.spawns) {
        switch (spawn.kind) {
        case EnemyKind::ZakoDummy:
            spawn_zako(spawn, zako_dummy_text_, params.enemies.zako_dummy.hp, params.enemies.zako_dummy.score);
            break;
        case EnemyKind::ZakoStraight:
            spawn_zako(spawn, zako_straight_text_, params.enemies.zako_straight.hp, params.enemies.zako_straight.score);
            break;
        case EnemyKind::ZakoSway:
            spawn_zako(spawn, zako_sway_text_, params.enemies.zako_sway.hp, params.enemies.zako_sway.score);
            break;
        case EnemyKind::ZakoTurret:
            spawn_zako(spawn, zako_turret_text_, params.enemies.zako_turret.hp, params.enemies.zako_turret.score);
            break;
        case EnemyKind::BossDummy: {
            // ボスのウェーブは最後に1つだけで、ボスは倒すまでいなくならないので、置くときは必ず空いている（決定7）
            [[maybe_unused]] const bool spawned =
                bosses.spawn(spawn.kind, boss_dummy_text_, spawn.position, params.enemies.boss_dummy.hp,
                             params.enemies.boss_dummy.score);
            assert(spawned);
            break;
        }
        case EnemyKind::BossCore: {
            // 体の下端が画面の上端に接する所に置き、ウェーブ定義の位置（止まる位置）を spawn_position に書き換える
            // （tasks.md T22 の決定4、T22a の決定2）。ボスのプールは容量1なので、置いたボスは enemies() の最後にいる
            const Vector2 start = {spawn.position.x, -static_cast<float>(boss_core_text_.rows) * ENEMY_CELL_HEIGHT};
            [[maybe_unused]] const bool spawned =
                bosses.spawn(spawn.kind, boss_core_text_, start, params.enemies.boss_core.hp, params.enemies.boss_core.score);
            assert(spawned);
            bosses.enemies().back().spawn_position = spawn.position;
            break;
        }
        }
    }
#ifdef DEBUG
    zakos_dropped_ += static_cast<std::size_t>(dropped_zakos);
#endif
    const int wave_number = static_cast<int>(wave_index_) + 1;
    const int wave_count = static_cast<int>(current_stage().waves.size());
    if (wave.is_boss) {
        TraceLog(LOG_INFO, "STAGE: Stage %d wave %d / %d spawned (boss)", static_cast<int>(stage_index_) + 1, wave_number,
                 wave_count);
    } else {
        TraceLog(LOG_INFO, "STAGE: Stage %d wave %d / %d spawned (%d zako, %d dropped)",
                 static_cast<int>(stage_index_) + 1, wave_number, wave_count, spawned_zakos, dropped_zakos);
    }
}

void StageProgress::update(const Params& params, float dt, EnemyPool<ZAKO_CAPACITY>& zakos,
                           EnemyPool<BOSS_CAPACITY>& bosses, BulletPool<ENEMY_BULLET_CAPACITY>& enemy_bullets) {
    // 回数は毎回求める。ホットリロードで秒を変えると、次の update() から変わる（決定3・9）
    ++phase_updates_;
    const int stage_number = static_cast<int>(stage_index_) + 1;
    switch (phase_) {
    case Phase::StageTitle:
        // 「STAGE n」を表示し終えたら、そのステージの最初のウェーブを出す（決定4）
        limit_updates_ = seconds_to_updates(params.progress.stage_title_time, dt);
        if (phase_updates_ >= limit_updates_) {
            phase_ = Phase::Waves;
            wave_index_ = 0;
            phase_updates_ = 0;
            spawn_wave(params, zakos, bosses);
        }
        break;
    case Phase::Waves: {
        const Wave& wave = current_wave();
        if (wave.is_boss) {
            // ボスのウェーブには制限時間がない。ボスがいなくなったらクリア。敵弾と残った雑魚を消す（決定5）
            limit_updates_ = 0;
            if (bosses.count() == 0) {
                enemy_bullets.clear();
                zakos.clear();
                phase_ = Phase::AllClear;
                phase_updates_ = 0;
                TraceLog(LOG_INFO, "STAGE: All clear");
            }
            break;
        }
        // 画面にいる敵がいなくなったか、制限時間が過ぎたら、次へ進む（決定3）
        limit_updates_ = seconds_to_updates(params.progress.wave_time_limit, dt);
        const bool no_enemies = zakos.count() == 0 && bosses.count() == 0;
        if (!no_enemies && phase_updates_ < limit_updates_) {
            break;
        }
        TraceLog(LOG_INFO, "STAGE: Stage %d wave %d ended (%s)", stage_number, static_cast<int>(wave_index_) + 1,
                 no_enemies ? "no enemies" : "time limit");
        if (wave_index_ + 1 < current_stage().waves.size()) {
            // 時間切れで進んだときも、前のウェーブの敵は消さない（決定3）
            ++wave_index_;
            phase_updates_ = 0;
            spawn_wave(params, zakos, bosses);
            break;
        }
        // ステージの区切り。残った敵と敵弾を消し、次のステージの「STAGE n」を出す（決定4）。最後のステージの最後は
        // ボスのウェーブなので（決定2）、ここに来るのは次のステージがあるときだけ
        assert(stage_index_ + 1 < waves_->stages.size());
        zakos.clear();
        bosses.clear();
        enemy_bullets.clear();
        TraceLog(LOG_INFO, "STAGE: Stage %d ended, cleared enemies and enemy bullets", stage_number);
        ++stage_index_;
        wave_index_ = 0;
        phase_ = Phase::StageTitle;
        phase_updates_ = 0;
        TraceLog(LOG_INFO, "STAGE: Stage %d title", static_cast<int>(stage_index_) + 1);
        break;
    }
    case Phase::AllClear:
        // 「ALL CLEAR」を表示し終えたら、リザルトへ進む（SceneManager が is_finished で見る。決定5）
        limit_updates_ = seconds_to_updates(params.progress.all_clear_time, dt);
        if (phase_updates_ >= limit_updates_) {
            phase_ = Phase::Finished;
            phase_updates_ = 0;
            limit_updates_ = 0;
            TraceLog(LOG_INFO, "STAGE: Finished");
        }
        break;
    case Phase::Finished:
        // SceneManager がリザルトへ進めるので、この段階の update() は呼ばれない見込み。呼ばれても何もしない
        break;
    }
}

void StageProgress::draw(const render::TextRenderer& text) const {
    const char* label = nullptr;
    switch (phase_) {
    case Phase::StageTitle:
        // TextFormat は raylib の中の静的な領域に書くので、確保は起きない
        label = TextFormat("STAGE %d", static_cast<int>(stage_index_) + 1);
        break;
    case Phase::AllClear:
    case Phase::Finished:
        label = "ALL CLEAR";
        break;
    case Phase::Waves:
        return;
    }
    // 画面の横の中央に描く（決定4）
    const float width = text.measure_text(label).x;
    text.draw_text(label, {(static_cast<float>(SCREEN_WIDTH) - width) / 2.0f, TITLE_Y}, TITLE_COLOR);
}

bool StageProgress::is_finished() const {
    return phase_ == Phase::Finished;
}

#ifdef DEBUG
void StageProgress::fill_counts(debug::ObjectCounts& counts) const {
    assert(waves_ != nullptr);
    counts.stage = stage_index_ + 1;
    counts.stage_count = waves_->stages.size();
    // 「STAGE n」の表示中は、まだウェーブを出していない（決定11）
    const bool has_wave = phase_ != Phase::StageTitle;
    counts.wave = has_wave ? wave_index_ + 1 : 0;
    counts.wave_count = current_stage().waves.size();
    counts.boss_wave = has_wave && current_wave().is_boss;
    counts.phase = phase_name(phase_);
    counts.phase_updates = phase_updates_;
    counts.phase_limit_updates = limit_updates_;
    counts.zakos_dropped = zakos_dropped_;
}

bool StageProgress::can_skip(debug::SkipTarget target) const {
    assert(waves_ != nullptr);
    // ボスのウェーブ、ALL CLEAR、Finished の間は、どこへも飛べない（tasks.md T26 の決定8）
    if (phase_ == Phase::AllClear || phase_ == Phase::Finished) {
        return false;
    }
    if (phase_ == Phase::Waves && current_wave().is_boss) {
        return false;
    }
    switch (target) {
    case debug::SkipTarget::NextWave:
    case debug::SkipTarget::Boss:
        // ボスのウェーブでなければ、次のウェーブもボスのウェーブも必ずある（ボスは最後のステージの最後。T20 の決定2）
        return true;
    case debug::SkipTarget::NextStage:
        return stage_index_ + 1 < waves_->stages.size();
    }
    assert(false && "Unknown SkipTarget");
    return false;
}

void StageProgress::skip(debug::SkipTarget target, const Params& params, EnemyPool<ZAKO_CAPACITY>& zakos,
                         EnemyPool<BOSS_CAPACITY>& bosses, BulletPool<ENEMY_BULLET_CAPACITY>& enemy_bullets) {
    assert(can_skip(target));
    // 飛んだ先を何もない画面から見るため、敵と敵弾を消す（アイテムは Game が消す。T26 の決定7）
    zakos.clear();
    bosses.clear();
    enemy_bullets.clear();
    switch (target) {
    case debug::SkipTarget::NextWave:
        // 「STAGE n」の表示中ならウェーブ1、ステージの最後のウェーブなら次のステージのウェーブ1（決定8）
        if (phase_ == Phase::StageTitle) {
            wave_index_ = 0;
        } else if (wave_index_ + 1 < current_stage().waves.size()) {
            ++wave_index_;
        } else {
            ++stage_index_;
            wave_index_ = 0;
        }
        break;
    case debug::SkipTarget::NextStage:
        // ふつうのステージの区切りと同じく、「STAGE n」から始める（決定7）
        ++stage_index_;
        wave_index_ = 0;
        phase_ = Phase::StageTitle;
        phase_updates_ = 0;
        TraceLog(LOG_INFO, "DEBUG: skip to stage %d title", static_cast<int>(stage_index_) + 1);
        return;
    case debug::SkipTarget::Boss:
        // ボスのウェーブは、最後のステージの最後のウェーブ（T20 の決定2）
        stage_index_ = waves_->stages.size() - 1;
        wave_index_ = current_stage().waves.size() - 1;
        assert(current_wave().is_boss);
        break;
    }
    // ふつうにウェーブを出したときと同じ状態にする（決定7・9）。この回から制限時間を数える
    phase_ = Phase::Waves;
    phase_updates_ = 0;
    TraceLog(LOG_INFO, "DEBUG: skip to stage %d wave %d", static_cast<int>(stage_index_) + 1,
             static_cast<int>(wave_index_) + 1);
    spawn_wave(params, zakos, bosses);
}
#endif

}  // namespace stg
