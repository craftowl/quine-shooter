#pragma once

#include "core/audio.h"
#include "core/input.h"
#include "core/sound_effects.h"
#include "game/game.h"
#include "game/params.h"
#include "game/wave_data.h"
#include "render/text_renderer.h"

namespace stg {

// 画面（tasks.md T19 の決定2）
enum class SceneId { Title, Game, Pause, GameOver, Result };

// 画面の名前（ログとデバッグ表示に使う。Title、Game、Pause、GameOver、Result）
[[nodiscard]] const char* scene_name(SceneId id);

// 画面の切り替え（tasks.md T19）。ゲームの状態（Game）と、メニューで選んでいる項目を持つ
class SceneManager {
public:
    // 起動時に1回だけ呼ぶ。text は読み込み済み。can_quit はタイトルに QUIT を出すか（main.cpp がプラットフォームから決める）。
    // first は最初の画面（Title か Game。ヘッドレス版は台本で選ぶ。決定9）
    // waves はウェーブ定義（Game に渡す。tasks.md T20 の決定10）。プログラムが終わるまでなくならない
    void init(const render::TextRenderer& text, const WaveData& waves, const Params& params, bool can_quit, SceneId first);
    void update(const InputState& input, const Params& params, float dt);
    // text.begin() と text.end() の間で呼ぶ
    void draw(const render::TextRenderer& text) const;

    // タイトルで QUIT を選んだか（main.cpp がループを抜けるのに使う）
    [[nodiscard]] bool quit_requested() const;
    [[nodiscard]] SceneId scene() const;
    // ゲームの画面を描いているか（ゲーム、ポーズ、ゲームオーバー）。当たり判定の表示を出すかに使う
    [[nodiscard]] bool shows_game() const;
    // このフレームの update() に起きた SE をまとめて返し、空にする（tasks.md T25 の決定5・8）。main.cpp がフレームの最後に
    // 呼ぶ。Game の SE をまとめるのは、Game::update を呼んだ update() の中だけ
    [[nodiscard]] SoundEffects take_sound_effects();
    // BGM をどうするか（決定2）。Game なら Playing、Pause と GameOver なら Paused、ほかは Stopped
    [[nodiscard]] BgmState bgm_state() const;
    // 消音しているか（決定3）。M を押すたびに切り替わり、起動している間は保つ
    [[nodiscard]] bool muted() const;
#ifdef DEBUG
    // デバッグ表示と当たり判定の表示に渡すため
    [[nodiscard]] const Game& game() const;
    // 台本の shot_stage を入れる（tasks.md T18 の決定13）。stage は 0 から数え、段階の数より小さい。init のあとで呼ぶ
    void set_shot_stage_for_debug(int stage);
    // controls の無敵を入れ、skip があれば Game に頼んで空に戻す（tasks.md T26 の決定5・9）。飛べないとき（Game の画面で
    // ない、決定8）は、理由をログに出して飛ばずに空に戻し、false を返す（ヘッドレス版は false で終了コード 1。決定10）。
    // フレームの最初、update() の前に呼ぶ
    [[nodiscard]] bool apply_debug_controls(debug::DebugControls& controls, const Params& params);
    // デバッグ表示に出す数（Game::object_counts に、ボタンを押せるかを足したもの。T26 の決定8・9）
    [[nodiscard]] debug::ObjectCounts object_counts(const Params& params) const;
#endif

private:
    Game game_;
    SceneId scene_ = SceneId::Title;
    int selected_ = 0;           // メニューで選んでいる項目（画面に入るたびに 0）
    InputState previous_input_;  // 前の update() の入力（押した瞬間を求める。決定3）
    bool can_quit_ = false;
    bool quit_requested_ = false;
    bool muted_ = false;              // 消音しているか（tasks.md T25 の決定3）。init でも変えない
    int message_updates_left_ = 0;    // 「SOUND OFF」「SOUND ON」を出す残りの update() の回数（決定3・8）
    SoundEffects sound_effects_;      // このフレームの update() に起きた SE（決定5・8）
    int high_score_ = 0;              // ハイスコア（tasks.md T23 の決定2）。起動している間だけ保つ

    // 画面を変え、選んでいる項目を 0 に戻し、ログ（SCENE: Title -> Game）を出す
    void change_scene(SceneId next);
    // 今の点でハイスコアを更新し（max。tasks.md T23 の決定2）、「SCORE: <event>, score ..., high score ...」のログを出す。
    // Result に移るときと、ポーズから Title に移るときに呼ぶ
    void record_high_score(const char* event);
    // CONTINUE を選んだとき。ハイスコアを更新してログを出し、continue_play で点を 0 に戻す（requirements.md §1）
    void record_high_score_and_continue(const Params& params, float dt);

    // 画面ごとの処理（決定2）。pressed は、この update() で押した瞬間のキー（決定3）
    void update_title(const InputState& pressed, const Params& params);
    void update_game(const InputState& input, const InputState& pressed, const Params& params, float dt);
    void update_pause(const InputState& pressed);
    void update_game_over(const InputState& pressed, const Params& params, float dt);
    void update_result(const InputState& pressed);
    void draw_title(const render::TextRenderer& text) const;
    void draw_pause(const render::TextRenderer& text) const;
    void draw_game_over(const render::TextRenderer& text) const;
    void draw_result(const render::TextRenderer& text) const;
};

}  // namespace stg
