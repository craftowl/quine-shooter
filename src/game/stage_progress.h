#pragma once

#include <cstddef>

#include "enemies/enemy_text.h"
#include "game/bullet_pool.h"
#include "game/enemy_pool.h"
#include "game/params.h"
#include "game/wave_data.h"
#include "render/text_renderer.h"

#ifdef DEBUG
#include "debug/debug_overlay.h"
#endif

namespace stg {

// ステージとウェーブの進行（tasks.md T20）。STAGE n の表示、ウェーブを出すこと、時間切れ、ステージの区切り、
// ALL CLEAR を受け持つ。敵を置くことと、区切りで敵と敵弾を消すこともここで行う
class StageProgress {
public:
    enum class Phase { StageTitle, Waves, AllClear, Finished };

    // 起動時に1回。waves はプログラムが終わるまでなくならない。敵の体のテキストを、埋め込んだデータから探す
    void init(const WaveData& waves);
    // プレイを始めるたびに呼ぶ。STAGE 1 の表示から始める
    void reset();
    // Game::update の中で、自機の当たり判定のあとに1回呼ぶ（決定5）
    void update(const Params& params, float dt, EnemyPool<ZAKO_CAPACITY>& zakos, EnemyPool<BOSS_CAPACITY>& bosses,
                BulletPool<ENEMY_BULLET_CAPACITY>& enemy_bullets);
    // 「STAGE n」か「ALL CLEAR」を描く（表示の間だけ）
    void draw(const render::TextRenderer& text) const;
    // ALL CLEAR の表示が終わったか
    [[nodiscard]] bool is_finished() const;
#ifdef DEBUG
    // デバッグ表示に出す値（決定11）を counts に書く
    void fill_counts(debug::ObjectCounts& counts) const;
    // target へ飛べるか（tasks.md T26 の決定8）
    [[nodiscard]] bool can_skip(debug::SkipTarget target) const;
    // target へ飛ぶ（T26 の決定7〜9）。雑魚、ボス、敵弾を消す。Game::update の中で、update の代わりに呼ぶ。
    // 飛べるときだけ呼ぶ（飛べないのに呼んだらバグ）
    void skip(debug::SkipTarget target, const Params& params, EnemyPool<ZAKO_CAPACITY>& zakos,
              EnemyPool<BOSS_CAPACITY>& bosses, BulletPool<ENEMY_BULLET_CAPACITY>& enemy_bullets);
#endif

private:
    const WaveData* waves_ = nullptr;
    EnemyText zako_dummy_text_{};     // 雑魚 zako_dummy の体のテキスト。init で、埋め込んだデータから探す
    EnemyText zako_straight_text_{};  // 雑魚A zako_straight の体のテキスト（tasks.md T21a の決定4）
    EnemyText zako_sway_text_{};      // 雑魚B zako_sway の体のテキスト（tasks.md T21b）
    EnemyText zako_turret_text_{};    // 雑魚C zako_turret の体のテキスト（tasks.md T21b）
    EnemyText boss_dummy_text_{};  // 仮のボス boss_dummy の体のテキスト（テスト用のウェーブ定義からだけ使う。T22 の決定3）
    EnemyText boss_core_text_{};   // ボス boss_core の体のテキスト（tasks.md T22）
    Phase phase_ = Phase::StageTitle;
    std::size_t stage_index_ = 0;  // 今のステージ（0 から）
    std::size_t wave_index_ = 0;   // 今のウェーブ（0 から。StageTitle の間は使わない）
    int phase_updates_ = 0;        // 今の段階に入ってから（Waves ではウェーブを出してから）呼ばれた update() の回数
    int limit_updates_ = 0;  // 最後の update() で求めた、次へ進む回数（制限がないときは 0。デバッグ表示に出す）
#ifdef DEBUG
    std::size_t zakos_dropped_ = 0;  // 起動してから、満杯で置けなかった雑魚の累計（決定7）
#endif

    [[nodiscard]] const Stage& current_stage() const;
    [[nodiscard]] const Wave& current_wave() const;
    // 今のウェーブの敵を置く。満杯で置けない雑魚は飛ばす（決定7）
    void spawn_wave(const Params& params, EnemyPool<ZAKO_CAPACITY>& zakos, EnemyPool<BOSS_CAPACITY>& bosses);
};

}  // namespace stg
