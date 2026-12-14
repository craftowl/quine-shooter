#pragma once

#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>

#include "nlohmann/json.hpp"

// params.json を読むときの道具（tasks.md T21b の決定6）。params.cpp が 500 行を超えないように、params.cpp から移した。
// 失敗の理由は、ログに「PARAMS:」を付けて出す（移す前と同じ文面）
namespace stg::json_reader {

using json = nlohmann::json;

// 速さの上限（px/秒）。画面の幅の10倍/秒（design.md §5）。上限がないと、float にしたときに無限大になりうる
inline constexpr double MAX_SPEED = 4800.0;

// 失敗の理由を error に入れ、TraceLog に出す（ADR 0006）
void fail(std::string& error, std::string reason);

// object の中で、names にないキーを警告する。失敗にはしない（tasks.md の T12）
void warn_unknown_keys(const json& object, const char* prefix, std::initializer_list<std::string_view> names);

// object の中の name を、object として取り出す。path はエラーに出すキーの名前。失敗したら nullptr
[[nodiscard]] const json* find_object(const json& object, const char* name, const char* path, std::string& error);

// object の中の name を、有限の数として取り出す
[[nodiscard]] std::optional<double> find_number(const json& object, const char* name, const char* path,
                                                std::string& error);

// 範囲（min より大きく max 以下、または min 以上 max 以下）に入っているかを確かめる
[[nodiscard]] bool check_range(double number, double min, bool min_inclusive, double max, const char* path,
                               std::string& error);

// 0 より大きい値を float に変える。double では 0 より大きくても、float では 0 になるほど小さい値（1e-50 など）は、
// 範囲の外として失敗にする（T14 のレビューの指摘）
[[nodiscard]] std::optional<float> to_positive_float(double number, const char* path, std::string& error);

// 0 より大きく MAX_SPEED 以下の速さを読む
[[nodiscard]] std::optional<float> read_speed(const json& object, const char* name, const char* path,
                                              std::string& error);

// 整数として読み、min 以上 max 以下かを確かめる（tasks.md T16 の決定11、T17 の決定3）。小数（10.0 を含む）は
// 型の違いとして失敗にする
[[nodiscard]] std::optional<int> read_integer(const json& object, const char* name, double min, double max,
                                              const char* path, std::string& error);

// 0 より大きく max 以下の数を読む（秒や px）
[[nodiscard]] std::optional<float> read_positive(const json& object, const char* name, double max, const char* path,
                                                 std::string& error);

}  // namespace stg::json_reader
