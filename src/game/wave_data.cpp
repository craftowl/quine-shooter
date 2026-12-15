#include "game/wave_data.h"

#include <cassert>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <string_view>
#include <utility>

#include "enemies/enemy_text.h"
#include "game/enemy_pool.h"
#include "nlohmann/json.hpp"

namespace stg {
namespace {

using nlohmann::json;

// 置ける位置の範囲（wave_data.h の SPAWN_*）
constexpr double MIN_X = SPAWN_MIN_X;
constexpr double MAX_X = SPAWN_MAX_X;
constexpr double MIN_Y = SPAWN_MIN_Y;
constexpr double MAX_Y = SPAWN_MAX_Y;

// ウェーブ定義に書ける ID と、ゲームの中の種類（決定2）
struct KnownEnemy {
    std::string_view id;
    EnemyKind kind;
};
constexpr KnownEnemy KNOWN_ENEMIES[] = {
    {"zako_dummy", EnemyKind::ZakoDummy},
    {"zako_straight", EnemyKind::ZakoStraight},
    {"zako_sway", EnemyKind::ZakoSway},
    {"zako_turret", EnemyKind::ZakoTurret},
    {"boss_dummy", EnemyKind::BossDummy},
    {"boss_core", EnemyKind::BossCore},
};

bool is_boss(EnemyKind kind) {
    switch (kind) {
    case EnemyKind::ZakoDummy:
    case EnemyKind::ZakoStraight:
    case EnemyKind::ZakoSway:
    case EnemyKind::ZakoTurret:
        return false;
    case EnemyKind::BossDummy:
    case EnemyKind::BossCore:
        return true;
    }
    return false;
}

// 失敗の理由を error に入れ、TraceLog に出す（ADR 0006）
void fail(std::string& error, std::string reason) {
    TraceLog(LOG_WARNING, "WAVES: %s", reason.c_str());
    error = std::move(reason);
}

// object の中で、names にないキーを警告する。失敗にはしない（params.json と同じ）
void warn_unknown_keys(const json& object, const std::string& prefix, std::initializer_list<std::string_view> names) {
    for (auto it = object.begin(); it != object.end(); ++it) {
        bool known = false;
        for (const std::string_view name : names) {
            if (it.key() == name) {
                known = true;
            }
        }
        if (!known) {
            TraceLog(LOG_WARNING, "WAVES: Unknown key %s%s is ignored", prefix.c_str(), it.key().c_str());
        }
    }
}

// object の中の name を、空でない配列として取り出す。path はエラーに出すキーの名前
const json* find_non_empty_array(const json& object, const char* name, const std::string& path, std::string& error) {
    const auto it = object.find(name);
    if (it == object.end()) {
        fail(error, "Missing key: " + path);
        return nullptr;
    }
    if (!it->is_array() || it->empty()) {
        fail(error, "Not a non-empty array: " + path);
        return nullptr;
    }
    return &*it;
}

// object の中の name を、min 以上 max 以下の有限の数として取り出す
std::optional<float> read_coordinate(const json& object, const char* name, double min, double max,
                                     const std::string& path, std::string& error) {
    const auto it = object.find(name);
    if (it == object.end()) {
        fail(error, "Missing key: " + path);
        return std::nullopt;
    }
    if (!it->is_number()) {
        fail(error, "Not a number: " + path);
        return std::nullopt;
    }
    const double number = it->get<double>();
    if (!std::isfinite(number) || number < min || number > max) {
        fail(error, TextFormat("Out of range: %s is %g (must be >= %g and <= %g)", path.c_str(), number, min, max));
        return std::nullopt;
    }
    return static_cast<float>(number);
}

// 敵1体（{"id", "position"}）を読む
std::optional<WaveSpawn> read_spawn(const json& item, const std::string& path, std::string& error) {
    if (!item.is_object()) {
        fail(error, "Not an object: " + path);
        return std::nullopt;
    }
    warn_unknown_keys(item, path + ".", {"id", "position"});
    const auto id_it = item.find("id");
    if (id_it == item.end()) {
        fail(error, "Missing key: " + path + ".id");
        return std::nullopt;
    }
    if (!id_it->is_string()) {
        fail(error, "Not a string: " + path + ".id");
        return std::nullopt;
    }
    const std::string id = id_it->get<std::string>();
    const KnownEnemy* known = nullptr;
    for (const KnownEnemy& enemy : KNOWN_ENEMIES) {
        if (enemy.id == id) {
            known = &enemy;
        }
    }
    if (known == nullptr) {
        fail(error, "Unknown enemy id: " + path + ".id is \"" + id + "\" (must be zako_dummy, zako_straight, zako_sway, zako_turret, boss_dummy or boss_core)");
        return std::nullopt;
    }

    const std::string position_path = path + ".position";
    const auto position_it = item.find("position");
    if (position_it == item.end()) {
        fail(error, "Missing key: " + position_path);
        return std::nullopt;
    }
    if (!position_it->is_object()) {
        fail(error, "Not an object: " + position_path);
        return std::nullopt;
    }
    warn_unknown_keys(*position_it, position_path + ".", {"x", "y"});
    const std::optional<float> x = read_coordinate(*position_it, "x", MIN_X, MAX_X, position_path + ".x", error);
    if (!x.has_value()) {
        return std::nullopt;
    }
    const std::optional<float> y = read_coordinate(*position_it, "y", MIN_Y, MAX_Y, position_path + ".y", error);
    if (!y.has_value()) {
        return std::nullopt;
    }
    // ボスは動かないので、体の一部でも画面の外にあると、そこには弾が届かず、倒せないことがある。ボスのウェーブには
    // 制限時間もないので、体全体（マスクの四角）が画面に収まらなければ失敗にする（T20b のレビューの指摘を受けて、
    // 人が決めた）。体のテキストはビルドのときに埋め込むので、ないのはバグ（ADR 0006）
    if (is_boss(known->kind)) {
        const std::optional<EnemyText> text = find_enemy_text(known->id);
        assert(text.has_value());
        const float width = static_cast<float>(text->columns) * ENEMY_CELL_WIDTH;
        const float height = static_cast<float>(text->rows) * ENEMY_CELL_HEIGHT;
        if (*x < 0.0f || *y < 0.0f || *x + width > static_cast<float>(SCREEN_WIDTH) ||
            *y + height > static_cast<float>(SCREEN_HEIGHT)) {
            fail(error, TextFormat("Boss not on screen: %s is at (%g, %g) with size %g x %g (the whole body must be "
                                   "within 0-%d x 0-%d)",
                                   path.c_str(), static_cast<double>(*x), static_cast<double>(*y),
                                   static_cast<double>(width), static_cast<double>(height), SCREEN_WIDTH,
                                   SCREEN_HEIGHT));
            return std::nullopt;
        }
    }
    return WaveSpawn{known->kind, {*x, *y}};
}

// ウェーブ1つ（{"enemies"}）を読む。is_last は最後のステージの最後のウェーブか（ボスを置けるのはそこだけ）
std::optional<Wave> read_wave(const json& item, const std::string& path, bool is_last, std::string& error) {
    if (!item.is_object()) {
        fail(error, "Not an object: " + path);
        return std::nullopt;
    }
    warn_unknown_keys(item, path + ".", {"enemies"});
    const json* enemies = find_non_empty_array(item, "enemies", path + ".enemies", error);
    if (enemies == nullptr) {
        return std::nullopt;
    }
    Wave wave;
    std::size_t zako_count = 0;
    for (std::size_t i = 0; i < enemies->size(); ++i) {
        const std::string spawn_path = path + ".enemies[" + std::to_string(i) + "]";
        const std::optional<WaveSpawn> spawn = read_spawn((*enemies)[i], spawn_path, error);
        if (!spawn.has_value()) {
            return std::nullopt;
        }
        if (is_boss(spawn->kind)) {
            // ボスは、最後のステージの最後のウェーブに1体だけ。そのウェーブに雑魚を混ぜない（決定2）
            if (!is_last) {
                fail(error, "Boss not in the last wave: " + spawn_path +
                                " (a boss must be alone in the last wave of the last stage)");
                return std::nullopt;
            }
            wave.is_boss = true;
        } else {
            ++zako_count;
        }
        wave.spawns.push_back(*spawn);
    }
    if (wave.is_boss && wave.spawns.size() != 1) {
        fail(error, TextFormat("Not only one boss: %s has %d enemies (the boss wave must have the boss alone)",
                               path.c_str(), static_cast<int>(wave.spawns.size())));
        return std::nullopt;
    }
    // 1つのウェーブだけで雑魚のプールがあふれるのは、書き間違い（決定7）
    if (zako_count > ZAKO_CAPACITY) {
        fail(error, TextFormat("Too many zako: %s has %d (must be <= %d)", path.c_str(), static_cast<int>(zako_count),
                               static_cast<int>(ZAKO_CAPACITY)));
        return std::nullopt;
    }
    return wave;
}

}  // namespace

std::optional<WaveData> parse_wave_data(const char* text, std::string& error) {
    // 例外を使わずに読む。書式が壊れていたら、discarded の値が返る（ADR 0006）
    const json root = json::parse(text, nullptr, false);
    if (root.is_discarded()) {
        fail(error, "Invalid JSON (syntax error)");
        return std::nullopt;
    }
    if (!root.is_object()) {
        fail(error, "The top level is not an object");
        return std::nullopt;
    }
    warn_unknown_keys(root, "", {"stages"});
    const json* stages = find_non_empty_array(root, "stages", "stages", error);
    if (stages == nullptr) {
        return std::nullopt;
    }

    WaveData data;
    for (std::size_t stage_index = 0; stage_index < stages->size(); ++stage_index) {
        const json& stage_item = (*stages)[stage_index];
        const std::string stage_path = "stages[" + std::to_string(stage_index) + "]";
        if (!stage_item.is_object()) {
            fail(error, "Not an object: " + stage_path);
            return std::nullopt;
        }
        warn_unknown_keys(stage_item, stage_path + ".", {"waves"});
        const json* waves = find_non_empty_array(stage_item, "waves", stage_path + ".waves", error);
        if (waves == nullptr) {
            return std::nullopt;
        }
        const bool is_last_stage = stage_index + 1 == stages->size();
        Stage stage;
        for (std::size_t wave_index = 0; wave_index < waves->size(); ++wave_index) {
            const std::string wave_path = stage_path + ".waves[" + std::to_string(wave_index) + "]";
            const bool is_last = is_last_stage && wave_index + 1 == waves->size();
            std::optional<Wave> wave = read_wave((*waves)[wave_index], wave_path, is_last, error);
            if (!wave.has_value()) {
                return std::nullopt;
            }
            // ボスに届く道がないと、クリアできない（決定2）
            if (is_last && !wave->is_boss) {
                fail(error, "No boss wave: " + wave_path + " (the last wave of the last stage must have the boss alone)");
                return std::nullopt;
            }
            stage.waves.push_back(std::move(*wave));
        }
        data.stages.push_back(std::move(stage));
    }
    return data;
}

bool load_wave_data(const char* directory, const char* path, WaveData& out, LoadErrors& errors) {
    const std::string full_path = std::string(directory) + path;
    char* text = LoadFileText(full_path.c_str());
    if (text == nullptr) {
        TraceLog(LOG_ERROR, "WAVES: Failed to load %s: File not found or empty", full_path.c_str());
        errors.add(path, "File not found or empty");
        return false;
    }
    std::string error;
    std::optional<WaveData> loaded = parse_wave_data(text, error);
    UnloadFileText(text);
    if (!loaded.has_value()) {
        TraceLog(LOG_ERROR, "WAVES: Failed to load %s", full_path.c_str());
        errors.add(path, error.c_str());
        return false;
    }
    out = std::move(*loaded);
    std::size_t wave_count = 0;
    for (const Stage& stage : out.stages) {
        wave_count += stage.waves.size();
    }
    TraceLog(LOG_INFO, "WAVES: Loaded %s, %d stages, %d waves", path, static_cast<int>(out.stages.size()),
             static_cast<int>(wave_count));
    return true;
}

}  // namespace stg
