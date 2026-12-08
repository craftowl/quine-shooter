#pragma once

#ifdef DEBUG

#include "core/input.h"
#include "debug/scene_script.h"

namespace stg::debug {

// 1フレーム分を進めて描く関数（tasks.md T16d）。main.cpp が、update() を1回呼び、いつもの render() で描く関数を渡す
using SceneFrameFunc = void (*)(const InputState& input, bool show_hitboxes);

// 台本のフレームの数だけ frame を呼び、撮るフレームでは、描いたあと（EndDrawing の後）の画面を
// <out_dir>/<scene_name>_<5桁の番号>.png に書く。すべて書けたら true。
// 書けないときと、パスが長すぎるときは、TraceLog に理由を出して、そこで false を返す
[[nodiscard]] bool run_scene(const SceneScript& script, SceneFrameFunc frame, const char* out_dir,
                             const char* scene_name);

}  // namespace stg::debug

#endif  // DEBUG
