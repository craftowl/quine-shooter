#include "game/scene_manager.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>

#include "core/window.h"

namespace stg {
namespace {

// 画面の並び（tasks.md T19 の決定5）。y は文字の上端、480×640 の座標。見た目の値なので、コードの定数にする
constexpr float TITLE_HEADING_Y = 240.0f;
constexpr float TITLE_ITEMS_Y = 340.0f;
constexpr float HEADING_Y = 260.0f;   // ポーズ、ゲームオーバー、リザルトの見出し
constexpr float ITEMS_Y = 300.0f;     // ポーズとゲームオーバーの項目
// リザルトの点と PRESS ENTER（tasks.md T23 の決定2・8）。見出しは HEADING_Y のまま
constexpr float RESULT_SCORE_Y = 300.0f;
constexpr float RESULT_HIGH_SCORE_Y = 320.0f;
constexpr float RESULT_PRESS_ENTER_Y = 360.0f;
constexpr float ITEM_SPACING = 20.0f;  // メニューの項目の縦の間隔
constexpr Color HEADING_COLOR = WHITE;
constexpr Color SELECTED_COLOR = WHITE;
constexpr Color UNSELECTED_COLOR = GRAY;
constexpr float DIM_ALPHA = 0.6f;     // ゲームを暗くする黒の不透明度（Fade(BLACK, DIM_ALPHA) で塗る）
constexpr const char* CURSOR = "> ";  // 選んでいる項目の左の外に描く
// 消音の表示（tasks.md T25 の決定3・8）。「SOUND OFF」「SOUND ON」は右に 8px あけて右寄せ、上端は y = 620。
// タイトルの「M: MUTE」は y = 400 の横の中央に灰色で書く
constexpr float SOUND_MESSAGE_MARGIN_RIGHT = 8.0f;
constexpr float SOUND_MESSAGE_Y = 620.0f;
constexpr Color SOUND_MESSAGE_COLOR = WHITE;
constexpr float MUTE_HINT_Y = 400.0f;
constexpr Color MUTE_HINT_COLOR = GRAY;
constexpr const char* MUTE_HINT = "M: MUTE";

constexpr const char* TITLE_TEXT = "QUINE SHOOTER";
constexpr std::array<const char*, 2> TITLE_ITEMS = {"START", "QUIT"};  // QUIT はデスクトップ版だけ
constexpr int TITLE_START = 0;
constexpr int TITLE_QUIT = 1;
constexpr std::array<const char*, 2> PAUSE_ITEMS = {"RESUME", "TITLE"};
constexpr int PAUSE_RESUME = 0;
constexpr std::array<const char*, 2> GAME_OVER_ITEMS = {"CONTINUE", "GIVE UP"};
constexpr int GAME_OVER_CONTINUE = 0;

// 押した瞬間のキー（決定3）。今は押していて、前の update() では押していなかったもの。使うのは上下、決定、ポーズ、
// 消音（tasks.md T25 の決定3）だけ
InputState pressed_keys(const InputState& now, const InputState& before) {
    InputState pressed;
    pressed.up = now.up && !before.up;
    pressed.down = now.down && !before.down;
    pressed.confirm = now.confirm && !before.confirm;
    pressed.pause = now.pause && !before.pause;
    pressed.mute = now.mute && !before.mute;
    return pressed;
}

// メニューで選ぶ項目を上下に動かす（決定5）。端からさらに進むと反対の端に戻る。上と下を同時に押したら動かさない
int move_selection(int selected, int count, const InputState& pressed) {
    assert(count > 0 && selected >= 0 && selected < count);
    if (pressed.up && !pressed.down) {
        return (selected + count - 1) % count;
    }
    if (pressed.down && !pressed.up) {
        return (selected + 1) % count;
    }
    return selected;
}

// 横の中央にそろえて描く
void draw_centered(const render::TextRenderer& text, const char* label, float y, Color color) {
    const float width = text.measure_text(label).x;
    text.draw_text(label, {(static_cast<float>(SCREEN_WIDTH) - width) / 2.0f, y}, color);
}

// 見出しと、縦に並んだ項目を描く。選んでいる項目は白にし、左の外に > を付ける（決定5）
void draw_menu(const render::TextRenderer& text, const char* heading, float heading_y, const char* const* items, int count,
               float items_y, int selected) {
    draw_centered(text, heading, heading_y, HEADING_COLOR);
    const float cursor_width = text.measure_text(CURSOR).x;
    for (int index = 0; index < count; ++index) {
        const char* label = items[index];
        const float y = items_y + static_cast<float>(index) * ITEM_SPACING;
        const float x = (static_cast<float>(SCREEN_WIDTH) - text.measure_text(label).x) / 2.0f;
        const bool is_selected = index == selected;
        text.draw_text(label, {x, y}, is_selected ? SELECTED_COLOR : UNSELECTED_COLOR);
        if (is_selected) {
            text.draw_text(CURSOR, {x - cursor_width, y}, SELECTED_COLOR);
        }
    }
}

}  // namespace

const char* scene_name(SceneId id) {
    switch (id) {
    case SceneId::Title:
        return "Title";
    case SceneId::Game:
        return "Game";
    case SceneId::Pause:
        return "Pause";
    case SceneId::GameOver:
        return "GameOver";
    case SceneId::Result:
        return "Result";
    }
    assert(false && "Unknown SceneId");
    return "Unknown";
}

void SceneManager::init(const render::TextRenderer& text, const WaveData& waves, const Params& params, bool can_quit,
                        SceneId first) {
    assert(first == SceneId::Title || first == SceneId::Game);
    game_.init(text, waves);
    can_quit_ = can_quit;
    quit_requested_ = false;
    scene_ = first;
    selected_ = 0;
    previous_input_ = InputState{};
    if (first == SceneId::Game) {
        game_.reset(params);
    }
    TraceLog(LOG_INFO, "SCENE: Start at %s", scene_name(scene_));
}

void SceneManager::change_scene(SceneId next) {
    TraceLog(LOG_INFO, "SCENE: %s -> %s", scene_name(scene_), scene_name(next));
    scene_ = next;
    selected_ = 0;
}

void SceneManager::record_high_score(const char* event) {
    high_score_ = std::max(high_score_, game_.score());
    TraceLog(LOG_INFO, "SCORE: %s, score %d, high score %d", event, game_.score(), high_score_);
}

void SceneManager::record_high_score_and_continue(const Params& params, float dt) {
    high_score_ = std::max(high_score_, game_.score());
    TraceLog(LOG_INFO, "SCORE: Continue, high score %d, score reset to 0", high_score_);
    game_.continue_play(params, dt);
}

void SceneManager::update(const InputState& input, const Params& params, float dt) {
    // 1回の update() で変わる画面は1つまで。変わった先の画面の処理は、次の update() から始める（決定6）
    const InputState pressed = pressed_keys(input, previous_input_);
    // 消音は、どの画面でも切り替える。押した回から message_time 秒の間、「SOUND OFF」「SOUND ON」を出す
    // （tasks.md T25 の決定3）
    if (message_updates_left_ > 0) {
        --message_updates_left_;
    }
    if (pressed.mute) {
        muted_ = !muted_;
        message_updates_left_ = seconds_to_updates(params.audio.message_time, dt);
    }
    switch (scene_) {
    case SceneId::Title:
        update_title(pressed, params);
        break;
    case SceneId::Game:
        update_game(input, pressed, params, dt);
        break;
    case SceneId::Pause:
        update_pause(pressed);
        break;
    case SceneId::GameOver:
        update_game_over(pressed, params, dt);
        break;
    case SceneId::Result:
        update_result(pressed);
        break;
    }
    // どの画面でも覚える。画面が変わっても覚え直さない（決定3）
    previous_input_ = input;
}

void SceneManager::update_title(const InputState& pressed, const Params& params) {
    const int count = can_quit_ ? 2 : 1;
    selected_ = move_selection(selected_, count, pressed);
    if (!pressed.confirm) {
        return;
    }
    if (selected_ == TITLE_START) {
        game_.reset(params);
        change_scene(SceneId::Game);
    } else if (selected_ == TITLE_QUIT) {
        assert(can_quit_);
        quit_requested_ = true;
        TraceLog(LOG_INFO, "SCENE: Quit requested");
    }
}

void SceneManager::update_game(const InputState& input, const InputState& pressed, const Params& params, float dt) {
    // ポーズを押した update() では、ゲームを進めない（ポーズの画面は、押す前の状態。決定6）
    if (pressed.pause) {
#ifdef DEBUG
        // 頼まれた飛び先は、Game::update が回らないので捨てる（tasks.md T26 の決定9）
        game_.cancel_skip_for_debug("paused");
#endif
        change_scene(SceneId::Pause);
        return;
    }
    game_.update(input, params, dt);
    // Game の SE は Game::update の始めでしか空にならないので、呼んだこの回にだけまとめる（tasks.md T25 の決定8）
    sound_effects_.merge(game_.sound_effects());
    if (game_.is_game_over()) {
        change_scene(SceneId::GameOver);
    } else if (game_.is_cleared()) {
        // ALL CLEAR の表示が終わったら、リザルトへ進む（tasks.md T20 の決定5）
        record_high_score("Result");
        change_scene(SceneId::Result);
    }
}

void SceneManager::update_pause(const InputState& pressed) {
    if (pressed.pause) {
        change_scene(SceneId::Game);
        return;
    }
    selected_ = move_selection(selected_, static_cast<int>(PAUSE_ITEMS.size()), pressed);
    if (!pressed.confirm) {
        return;
    }
    if (selected_ == PAUSE_RESUME) {
        change_scene(SceneId::Game);
    } else {
        // 途中でやめたプレイの点も記録に入れる（tasks.md T23 の決定2）
        record_high_score("Title");
        change_scene(SceneId::Title);
    }
}

void SceneManager::update_game_over(const InputState& pressed, const Params& params, float dt) {
    selected_ = move_selection(selected_, static_cast<int>(GAME_OVER_ITEMS.size()), pressed);
    if (!pressed.confirm) {
        return;
    }
    // CONTINUE は、ハイスコアを更新してから点を 0 に戻す（requirements.md §1、tasks.md T23 の決定2）
    if (selected_ == GAME_OVER_CONTINUE) {
        record_high_score_and_continue(params, dt);
        change_scene(SceneId::Game);
    } else {
        record_high_score("Result");
        change_scene(SceneId::Result);
    }
}

void SceneManager::update_result(const InputState& pressed) {
    if (pressed.confirm) {
        change_scene(SceneId::Title);
    }
}

void SceneManager::draw(const render::TextRenderer& text) const {
    switch (scene_) {
    case SceneId::Title:
        draw_title(text);
        break;
    case SceneId::Game:
        game_.draw(text, true, high_score_);
        break;
    case SceneId::Pause:
        draw_pause(text);
        break;
    case SceneId::GameOver:
        draw_game_over(text);
        break;
    case SceneId::Result:
        draw_result(text);
        break;
    }
    // 消音の表示は、ほかのすべて（暗くした画面を含む）のあとに描く（tasks.md T25 の決定8）
    if (message_updates_left_ > 0) {
        const char* message = muted_ ? "SOUND OFF" : "SOUND ON";
        const float x = static_cast<float>(SCREEN_WIDTH) - text.measure_text(message).x - SOUND_MESSAGE_MARGIN_RIGHT;
        text.draw_text(message, {x, SOUND_MESSAGE_Y}, SOUND_MESSAGE_COLOR);
    }
}

void SceneManager::draw_title(const render::TextRenderer& text) const {
    const int count = can_quit_ ? 2 : 1;
    draw_menu(text, TITLE_TEXT, TITLE_HEADING_Y, TITLE_ITEMS.data(), count, TITLE_ITEMS_Y, selected_);
    draw_centered(text, MUTE_HINT, MUTE_HINT_Y, MUTE_HINT_COLOR);
}

void SceneManager::draw_pause(const render::TextRenderer& text) const {
    // 止まったゲームを暗くして、その上にメニューを重ねる（決定5）。「STAGE n」と「ALL CLEAR」は、見出しの PAUSE と
    // 同じ高さなので描かない（tasks.md T20b のレビューの指摘を受けて、人が決めた）
    game_.draw(text, false, high_score_);
    text.fill_screen(Fade(BLACK, DIM_ALPHA));
    draw_menu(text, "PAUSE", HEADING_Y, PAUSE_ITEMS.data(), static_cast<int>(PAUSE_ITEMS.size()), ITEMS_Y, selected_);
}

void SceneManager::draw_game_over(const render::TextRenderer& text) const {
    // 「STAGE n」と「ALL CLEAR」の表示の間は敵も敵弾もないので、ゲームオーバーにはならない（tasks.md T20 の決定4・5）
    game_.draw(text, true, high_score_);
    text.fill_screen(Fade(BLACK, DIM_ALPHA));
    draw_menu(text, "GAME OVER", HEADING_Y, GAME_OVER_ITEMS.data(), static_cast<int>(GAME_OVER_ITEMS.size()), ITEMS_Y,
              selected_);
}

void SceneManager::draw_result(const render::TextRenderer& text) const {
    // 選ぶものがないので、> を付けず白で描く（決定5）。RESULT と PRESS ENTER の間に、点とハイスコアを 0 で埋めた8桁で
    // 出す（tasks.md T23 の決定2・8）。リザルトに移る前にハイスコアを更新している
    draw_centered(text, "RESULT", HEADING_Y, HEADING_COLOR);
    std::array<char, 32> line{};
    std::snprintf(line.data(), line.size(), "SCORE %08d", game_.score());
    draw_centered(text, line.data(), RESULT_SCORE_Y, HEADING_COLOR);
    std::snprintf(line.data(), line.size(), "HI SCORE %08d", high_score_);
    draw_centered(text, line.data(), RESULT_HIGH_SCORE_Y, HEADING_COLOR);
    draw_centered(text, "PRESS ENTER", RESULT_PRESS_ENTER_Y, SELECTED_COLOR);
}

bool SceneManager::quit_requested() const {
    return quit_requested_;
}

SceneId SceneManager::scene() const {
    return scene_;
}

bool SceneManager::shows_game() const {
    return scene_ == SceneId::Game || scene_ == SceneId::Pause || scene_ == SceneId::GameOver;
}

SoundEffects SceneManager::take_sound_effects() {
    const SoundEffects taken = sound_effects_;
    sound_effects_.clear();
    return taken;
}

BgmState SceneManager::bgm_state() const {
    switch (scene_) {
    case SceneId::Game:
        return BgmState::Playing;
    case SceneId::Pause:
    case SceneId::GameOver:
        return BgmState::Paused;
    case SceneId::Title:
    case SceneId::Result:
        return BgmState::Stopped;
    }
    assert(false && "Unknown SceneId");
    return BgmState::Stopped;
}

bool SceneManager::muted() const {
    return muted_;
}

#ifdef DEBUG
const Game& SceneManager::game() const {
    return game_;
}

void SceneManager::set_shot_stage_for_debug(int stage) {
    game_.set_shot_stage_for_debug(stage);
}

bool SceneManager::apply_debug_controls(debug::DebugControls& controls, [[maybe_unused]] const Params& params) {
    // 無敵は、どの画面でも入れる（tasks.md T26 の決定4）
    game_.set_invincible_for_debug(controls.invincible);
    if (!controls.skip.has_value()) {
        return true;
    }
    const debug::SkipTarget target = *controls.skip;
    controls.skip.reset();
    // スキップは Game の画面でだけ頼める（決定9）
    if (scene_ != SceneId::Game) {
        TraceLog(LOG_WARNING, "DEBUG: Cannot skip to %s on the %s scene", debug::skip_target_name(target),
                 scene_name(scene_));
        return false;
    }
    if (!game_.can_skip_for_debug(target)) {
        TraceLog(LOG_WARNING, "DEBUG: Cannot skip to %s now (boss wave, all clear, last stage or already requested)",
                 debug::skip_target_name(target));
        return false;
    }
    game_.request_skip_for_debug(target);
    return true;
}

debug::ObjectCounts SceneManager::object_counts(const Params& params) const {
    debug::ObjectCounts counts = game_.object_counts(params);
    const bool in_game = scene_ == SceneId::Game;
    counts.can_skip_next_wave = in_game && game_.can_skip_for_debug(debug::SkipTarget::NextWave);
    counts.can_skip_next_stage = in_game && game_.can_skip_for_debug(debug::SkipTarget::NextStage);
    counts.can_skip_boss = in_game && game_.can_skip_for_debug(debug::SkipTarget::Boss);
    return counts;
}
#endif

}  // namespace stg
