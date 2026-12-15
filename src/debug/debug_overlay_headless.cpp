#include "debug/debug_overlay.h"

#ifdef DEBUG

// ヘッドレス版のデバッグ表示（ADR 0010 の決定1）。ImGui はソフトウェア描画で文字が描けないので、リンクせず、
// 何も描かない。CMake で debug_overlay.cpp の代わりに使う（#if を増やさない）

namespace stg::debug {

void init_overlay() {}

void shutdown_overlay() {}

void draw_overlay([[maybe_unused]] const char* reload_status, [[maybe_unused]] const char* scene,
                  [[maybe_unused]] const ObjectCounts& counts, [[maybe_unused]] DebugControls& controls) {}

}  // namespace stg::debug

#endif  // DEBUG
