#pragma once

#ifdef DEBUG

#include "core/input.h"
#include "debug/scene_script.h"

namespace stg::debug {

// 1フレーム分を進めて描く関数（tasks.md T16d）。main.cpp が、controls を入れて update() を1回呼び、いつもの render() で
// 描く関数を渡す。controls の skip で飛べなければ false を返す（tasks.md T26 の決定10・12）
using SceneFrameFunc = bool (*)(const InputState& input, const DebugControls& controls);

// 台本のフレームの数だけ frame を呼び、撮るフレームでは、描いたあと（EndDrawing の後）の画面を
// <out_dir>/<scene_name>_<5桁の番号>.png に書く。frame には、台本の show_hitboxes、invincible と、そのフレームの skip を
// 入れた DebugControls を渡す（T26 の決定10）。すべて書けたら true。
// frame が false を返したとき、書けないとき、パスが長すぎるときは、TraceLog に理由を出して、そこで false を返す
[[nodiscard]] bool run_scene(const SceneScript& script, SceneFrameFunc frame, const char* out_dir,
                             const char* scene_name);

}  // namespace stg::debug

#endif  // DEBUG
