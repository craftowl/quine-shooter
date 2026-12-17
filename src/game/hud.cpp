#include "game/hud.h"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdio>

#include "raylib.h"

#include "core/window.h"

namespace stg {
namespace {

// 位置と色（tasks.md T23 の決定8）。左寄せは x = 8 から、右寄せは右に 8px あける（「SOUND OFF」と同じ）
constexpr float LINE1_Y = 4.0f;
constexpr float LINE2_Y = 20.0f;
constexpr float MARGIN_X = 8.0f;
constexpr Color HUD_COLOR = WHITE;

// ボスの HP のゲージのマスの数と文字（決定3）
constexpr int GAUGE_CELLS = 20;
constexpr char GAUGE_FILLED = '#';
constexpr char GAUGE_EMPTY = '-';
constexpr char GAUGE_PREFIX[] = "BOSS [";
constexpr char GAUGE_SUFFIX = ']';

// 1行に書く文字列の大きさ。いちばん長いのはゲージ（6 ＋ 20 ＋ 1 文字）
constexpr std::size_t LINE_SIZE = 32;

void draw_left(const render::TextRenderer& text, const char* line, float y) {
    text.draw_text(line, {MARGIN_X, y}, HUD_COLOR);
}

void draw_right(const render::TextRenderer& text, const char* line, float y) {
    const float x = static_cast<float>(SCREEN_WIDTH) - text.measure_text(line).x - MARGIN_X;
    text.draw_text(line, {x, y}, HUD_COLOR);
}

void draw_center(const render::TextRenderer& text, const char* line, float y) {
    const float x = (static_cast<float>(SCREEN_WIDTH) - text.measure_text(line).x) / 2.0f;
    text.draw_text(line, {x, y}, HUD_COLOR);
}

// 残りの HP を表す '#' の数。切り上げて、HP が1でも残っていれば1マス出す（決定3）
int gauge_filled_cells(int hp, int max_hp) {
    assert(max_hp >= 1 && hp >= 0 && hp <= max_hp);
    return (GAUGE_CELLS * hp + max_hp - 1) / max_hp;
}

// 「BOSS [####----]」を line に書く
void format_gauge(std::array<char, LINE_SIZE>& line, int hp, int max_hp) {
    const int filled = gauge_filled_cells(hp, max_hp);
    std::size_t length = 0;
    for (const char* c = GAUGE_PREFIX; *c != '\0'; ++c) {
        line[length++] = *c;
    }
    for (int cell = 0; cell < GAUGE_CELLS; ++cell) {
        line[length++] = cell < filled ? GAUGE_FILLED : GAUGE_EMPTY;
    }
    line[length++] = GAUGE_SUFFIX;
    assert(length < LINE_SIZE);
    line[length] = '\0';
}

}  // namespace

void draw_hud(const render::TextRenderer& text, const HudState& state) {
    std::array<char, LINE_SIZE> line{};
    // 1行目：SCORE、ゲージ（ボスがいる間）、HI。点は 0 で埋めた8桁（決定3）
    std::snprintf(line.data(), line.size(), "SCORE %08d", state.score);
    draw_left(text, line.data(), LINE1_Y);
    if (state.boss_present) {
        format_gauge(line, state.boss_hp, state.boss_max_hp);
        draw_center(text, line.data(), LINE1_Y);
    }
    std::snprintf(line.data(), line.size(), "HI %08d", state.high_score);
    draw_right(text, line.data(), LINE1_Y);
    // 2行目：LIVES と SHOT（段階は1から数えて「今/段階の数」）
    std::snprintf(line.data(), line.size(), "LIVES %d", state.lives);
    draw_left(text, line.data(), LINE2_Y);
    std::snprintf(line.data(), line.size(), "SHOT %d/%d", state.shot_stage, state.shot_stage_count);
    draw_right(text, line.data(), LINE2_Y);
}

}  // namespace stg
