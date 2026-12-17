#pragma once

// macOS の、確保が OS のライブラリから来たかの判定（ADR 0007）。main.cpp の行数を減らすため、main.cpp の
// プラットフォームの #if（__APPLE__）の中から移した（tasks.md T25 の決定5）。CMake で、macOS のデバッグ機能のある
// ビルド（ヘッドレス版を除く）にだけ加える

namespace stg::debug {

#ifdef DEBUG
// 確保が OS のライブラリ（ゲームのコードの外）から来たか。set_os_allocation_filter に渡す
[[nodiscard]] bool is_os_allocation();
#endif

}  // namespace stg::debug
