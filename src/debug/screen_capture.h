#pragma once

#ifdef DEBUG

namespace stg::debug {

// 今の画面を、上下を反転し赤と青を入れ替えて、path に PNG で書く（ヘッドレス版。ADR 0010 の決定8）。
// EndDrawing の後に呼ぶ。中の確保は raylib の malloc で、確保の数え方の対象外（ADR 0010 の決定6）。
// 書けなければ、TraceLog に path を出して false を返す
[[nodiscard]] bool capture_screen(const char* path);

}  // namespace stg::debug

#endif  // DEBUG
