#pragma once

#ifdef DEBUG

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "core/input.h"
#include "debug/debug_overlay.h"

namespace stg::debug {

// 押しているキーの範囲（tasks.md T16d）。from から to までのフレーム（両端を含む）で、hold のキーを押している
struct InputSpan {
    int from = 0;
    int to = 0;
    InputState hold;
};

// ステージスキップを頼むフレーム（tasks.md T26 の決定10）。frame の update() の前に、to へ飛ぶことを頼む
struct SceneSkip {
    int frame = 0;
    SkipTarget to = SkipTarget::NextWave;
};

// ヘッドレス版の入力の台本（tasks.md T16d、ADR 0010）。tests/scenes/ の JSON から読む
struct SceneScript {
    bool start_in_game = false;  // 最初の画面がゲームか（false ならタイトル。tasks.md T19 の決定9）
    std::string waves;           // 読むウェーブ定義のパス（作業ディレクトリから。tasks.md T20 の決定12）
    int frames = 0;              // 回すフレームの数
    std::vector<int> captures;   // 撮るフレームの番号（小さい順。フレーム N は、update() を N＋1 回回したあとの画面）
    bool show_hitboxes = false;  // 当たり判定の表示（tasks.md T16 の決定12）
    int shot_stage = 1;          // 始めのショットの段階（1 から数える。tasks.md T18 の決定13）
    bool invincible = false;     // デバッグの無敵。最初のフレームから終わりまで変えない（tasks.md T26 の決定10）
    std::vector<SceneSkip> skips;  // ステージスキップ（frame の小さい順で、同じフレームはない。T26 の決定10）
    std::vector<InputSpan> input;

    // frame で押しているキー。重なった範囲のキーは、どれも押しているとみなす
    [[nodiscard]] InputState input_at(int frame) const;
};

// text（台本の中身）の型と範囲を確かめて解釈する。失敗したら、理由（英語。キーの名前を含む）を error に入れ、
// TraceLog にも出す。知らない JSON のキーは、失敗にせず TraceLog に警告を出す（hold の中の知らない値は失敗）。
// 起動の終わり（end_startup_allocations）より前に呼ぶ（ADR 0007）
[[nodiscard]] std::optional<SceneScript> parse_scene_script(const char* text, std::string& error);

// script の shot_stage が 1 から stage_count まで（"start": "title" なら 1）かを確かめる（tasks.md T18 の決定13）。
// 外れたら、理由（英語。キーの名前を含む）を TraceLog に出して false
[[nodiscard]] bool check_shot_stage(const SceneScript& script, std::size_t stage_count);

// 起動の引数で渡された台本と書き出し先（tasks.md T16d）
struct SceneRun {
    SceneScript script;
    std::string out_dir;  // 書き出し先（なければ作った）
    std::string name;     // 台本のファイルの名前（拡張子なし）
};

// --scene と --out を読み、台本を読んで、書き出し先がなければ作る。パスは渡されたまま（作業ディレクトリから）開く
// （ADR 0010 の決定9）。失敗したら理由を TraceLog に出して nullopt。起動の終わりより前に呼ぶ（ADR 0007）
[[nodiscard]] std::optional<SceneRun> load_scene_run(int argc, char** argv);

}  // namespace stg::debug

#endif  // DEBUG
