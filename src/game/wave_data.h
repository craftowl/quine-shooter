#pragma once

#include <optional>
#include <string>
#include <vector>

#include "raylib.h"

#include "core/load_errors.h"
#include "core/window.h"

namespace stg {

// ウェーブ定義のファイル（実行ファイルの場所から。ADR 0006。tasks.md T20 の決定2）
inline constexpr const char* WAVES_FILE = "data/waves/waves.json";

// 敵を置ける位置の範囲（マスクの左上。画面の上下左右に1画面分。端を含む。tasks.md T20 の決定2）。
// 画面に入らないまま、この外に出た敵は消す（決定6）
inline constexpr float SPAWN_MIN_X = -static_cast<float>(SCREEN_WIDTH);
inline constexpr float SPAWN_MAX_X = 2.0f * static_cast<float>(SCREEN_WIDTH);
inline constexpr float SPAWN_MIN_Y = -static_cast<float>(SCREEN_HEIGHT);
inline constexpr float SPAWN_MAX_Y = 2.0f * static_cast<float>(SCREEN_HEIGHT);

// ゲームが動きを知っている敵（tasks.md T20 の決定2）。ウェーブ定義の ID から、読み込みのときに変える
enum class EnemyKind { ZakoDummy, ZakoStraight, ZakoSway, ZakoTurret, BossDummy, BossCore };

struct WaveSpawn {
    EnemyKind kind;
    Vector2 position;  // マスクの左上（480×640 の座標。画面の外でもよい）
};
struct Wave {
    std::vector<WaveSpawn> spawns;  // 1体以上
    bool is_boss = false;           // ボスのウェーブ（ボス1体だけ。最後のステージの最後のウェーブ）
};
struct Stage {
    std::vector<Wave> waves;  // 1つ以上
};
// ウェーブ定義（tasks.md T20 の決定2・10）。確保は起動時の読み込みの間にだけ起きる（ADR 0007）
struct WaveData {
    std::vector<Stage> stages;  // 1つ以上
};

// text の型と範囲と規則を確かめて解釈する。失敗したら、理由（英語。どの場所のどのキーか）を error に入れ、
// TraceLog にも出す。知らないキーは警告だけ（params.json と同じ）
[[nodiscard]] std::optional<WaveData> parse_wave_data(const char* text, std::string& error);

// directory + path を読んで解釈し、out に入れる。読めないか解釈に失敗したら、path と理由を errors に足す。
// directory は普通は GetApplicationDirectory()（ADR 0006）、ヘッドレス版の台本で選んだときは ""（作業ディレクトリ。
// tasks.md T20 の決定12）。起動の終わりより前に呼ぶ（ADR 0007）
[[nodiscard]] bool load_wave_data(const char* directory, const char* path, WaveData& out, LoadErrors& errors);

}  // namespace stg
