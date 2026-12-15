#pragma once

#include <string>

#include "nlohmann/json.hpp"

#include "game/params.h"

namespace stg {

// params.json の enemies を読んで out に入れる（tasks.md T22 の決定16。parse_params から移した）。失敗したら、
// 理由（英語。キーの名前を含む）を error に入れ、TraceLog にも出して false
[[nodiscard]] bool read_enemies(const nlohmann::json& enemies, EnemiesParams& out, std::string& error);

}  // namespace stg
