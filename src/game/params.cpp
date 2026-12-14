#include "game/params.h"

#include <cmath>
#include <initializer_list>
#include <string_view>
#include <utility>

#include "core/window.h"
#include "nlohmann/json.hpp"

namespace stg {
namespace {

using nlohmann::json;

// 速さの上限（px/秒）。画面の幅の10倍/秒（design.md §5）。上限がないと、float にしたときに無限大になりうる
constexpr double MAX_SPEED = 4800.0;
// 雑魚の速さの上限（px/秒）。揺れを含めた速さの合計の目安で、体のすり抜けが起きないようにする（tasks.md T21 の決定2）
constexpr double MAX_ZAKO_SPEED = 150.0;
// 撃つ間隔の上限（秒）。それより遅いと、撃ち続けているように見えない（tasks.md T14 の決定7）
constexpr double MAX_SHOT_INTERVAL = 1.0;
// 敵の HP の範囲。上限は書き間違い（2000000 など）を止めるための値（tasks.md T16 の決定11）
constexpr double MIN_HP = 1.0;
constexpr double MAX_HP = 10000.0;
// 残機の最初の数の範囲、無敵の時間とボスの撃つ間隔の上限（秒）、自機の当たり判定の半径の上限（px）（tasks.md T17 の決定3）
constexpr double MIN_LIVES = 0.0;
constexpr double MAX_LIVES = 99.0;
constexpr double MAX_DURATION = 10.0;
constexpr double MAX_HITBOX_RADIUS = 32.0;
// ウェーブの制限時間の上限（秒。tasks.md T20 の決定9）。seconds_to_updates の上限と同じ
constexpr double MAX_WAVE_TIME_LIMIT = 60.0;
// ショットの弾の横のずれ（px）と角度（度）の範囲（tasks.md T18 の決定2）
constexpr double MAX_SHOT_OFFSET_X = 32.0;
constexpr double MAX_SHOT_ANGLE = 60.0;
// アイテムの落ちる速さ（px/秒）と取れる範囲の半径（px）の上限（tasks.md T18 の決定7・8）。落ちる速さは、1回の update() で
// 最大 10px にして、取れる範囲の円を飛び越えないようにする
constexpr double MAX_ITEM_FALL_SPEED = 600.0;
constexpr double MAX_ITEM_PICKUP_RADIUS = 64.0;

// 失敗の理由を error に入れ、TraceLog に出す（ADR 0006）
void fail(std::string& error, std::string reason) {
    TraceLog(LOG_WARNING, "PARAMS: %s", reason.c_str());
    error = std::move(reason);
}

// object の中で、names にないキーを警告する。失敗にはしない（tasks.md の T12）
void warn_unknown_keys(const json& object, const char* prefix, std::initializer_list<std::string_view> names) {
    for (auto it = object.begin(); it != object.end(); ++it) {
        bool known = false;
        for (const std::string_view name : names) {
            if (it.key() == name) {
                known = true;
            }
        }
        if (!known) {
            TraceLog(LOG_WARNING, "PARAMS: Unknown key %s%s is ignored", prefix, it.key().c_str());
        }
    }
}

// object の中の name を、object として取り出す。path はエラーに出すキーの名前
const json* find_object(const json& object, const char* name, const char* path, std::string& error) {
    const auto it = object.find(name);
    if (it == object.end()) {
        fail(error, std::string("Missing key: ") + path);
        return nullptr;
    }
    if (!it->is_object()) {
        fail(error, std::string("Not an object: ") + path);
        return nullptr;
    }
    return &*it;
}

// object の中の name を、有限の数として取り出す
std::optional<double> find_number(const json& object, const char* name, const char* path, std::string& error) {
    const auto it = object.find(name);
    if (it == object.end()) {
        fail(error, std::string("Missing key: ") + path);
        return std::nullopt;
    }
    if (!it->is_number()) {
        fail(error, std::string("Not a number: ") + path);
        return std::nullopt;
    }
    const double number = it->get<double>();
    if (!std::isfinite(number)) {
        fail(error, std::string("Not a finite number: ") + path);
        return std::nullopt;
    }
    return number;
}

// 範囲（min より大きく max 以下、または min 以上 max 以下）に入っているかを確かめる
bool check_range(double number, double min, bool min_inclusive, double max, const char* path, std::string& error) {
    const bool above_min = min_inclusive ? number >= min : number > min;
    if (above_min && number <= max) {
        return true;
    }
    fail(error, TextFormat("Out of range: %s is %g (must be %s %g and <= %g)", path, number, min_inclusive ? ">=" : ">",
                           min, max));
    return false;
}

// 0 より大きい値を float に変える。double では 0 より大きくても、float では 0 になるほど小さい値（1e-50 など）は、
// 範囲の外として失敗にする（T14 のレビューの指摘）
std::optional<float> to_positive_float(double number, const char* path, std::string& error) {
    const float value = static_cast<float>(number);
    if (value <= 0.0f) {
        fail(error, TextFormat("Out of range: %s is %g (too small; must be > 0 as a float)", path, number));
        return std::nullopt;
    }
    return value;
}

std::optional<float> read_speed(const json& object, const char* name, const char* path, std::string& error) {
    const std::optional<double> speed = find_number(object, name, path, error);
    if (!speed.has_value() || !check_range(*speed, 0.0, false, MAX_SPEED, path, error)) {
        return std::nullopt;
    }
    return to_positive_float(*speed, path, error);
}

// 整数として読み、min 以上 max 以下かを確かめる（tasks.md T16 の決定11、T17 の決定3）。小数（10.0 を含む）は
// 型の違いとして失敗にする
std::optional<int> read_integer(const json& object, const char* name, double min, double max, const char* path,
                                std::string& error) {
    const auto it = object.find(name);
    if (it == object.end()) {
        fail(error, std::string("Missing key: ") + path);
        return std::nullopt;
    }
    if (!it->is_number_integer()) {
        fail(error, std::string("Not an integer: ") + path);
        return std::nullopt;
    }
    // 整数だと確かめてから double で取り出す。とても大きい値は丸まるが、範囲の外として失敗にするので問題ない
    const double number = it->get<double>();
    if (!check_range(number, min, true, max, path, error)) {
        return std::nullopt;
    }
    return static_cast<int>(number);
}

// 0 より大きく max 以下の数を読む（秒や px）
std::optional<float> read_positive(const json& object, const char* name, double max, const char* path,
                                   std::string& error) {
    const std::optional<double> number = find_number(object, name, path, error);
    if (!number.has_value() || !check_range(*number, 0.0, false, max, path, error)) {
        return std::nullopt;
    }
    return to_positive_float(*number, path, error);
}

std::optional<Vector2> read_position(const json& player, const char* name, const char* path, std::string& error) {
    const json* position = find_object(player, name, path, error);
    if (position == nullptr) {
        return std::nullopt;
    }
    warn_unknown_keys(*position, "player.start_position.", {"x", "y"});
    const std::optional<double> x = find_number(*position, "x", "player.start_position.x", error);
    if (!x.has_value() ||
        !check_range(*x, 0.0, true, static_cast<double>(SCREEN_WIDTH), "player.start_position.x", error)) {
        return std::nullopt;
    }
    const std::optional<double> y = find_number(*position, "y", "player.start_position.y", error);
    if (!y.has_value() ||
        !check_range(*y, 0.0, true, static_cast<double>(SCREEN_HEIGHT), "player.start_position.y", error)) {
        return std::nullopt;
    }
    return Vector2{static_cast<float>(*x), static_cast<float>(*y)};
}

// shot.stages を読む（tasks.md T18 の決定2）。段階は 1〜MAX_SHOT_STAGES 個、各段階の bullets は 1〜MAX_SHOT_BULLETS 個
bool read_shot_stages(const json& shot, ShotParams& out, std::string& error) {
    const auto stages = shot.find("stages");
    if (stages == shot.end()) {
        fail(error, "Missing key: shot.stages");
        return false;
    }
    if (!stages->is_array()) {
        fail(error, "Not an array: shot.stages");
        return false;
    }
    if (stages->empty() || stages->size() > MAX_SHOT_STAGES) {
        fail(error, TextFormat("Out of range: shot.stages has %zu stages (must be >= 1 and <= %zu)", stages->size(),
                               MAX_SHOT_STAGES));
        return false;
    }
    for (std::size_t s = 0; s < stages->size(); ++s) {
        const std::string stage_path = "shot.stages[" + std::to_string(s) + "]";
        const json& stage = (*stages)[s];
        if (!stage.is_object()) {
            fail(error, "Not an object: " + stage_path);
            return false;
        }
        warn_unknown_keys(stage, (stage_path + ".").c_str(), {"bullets"});
        const std::string bullets_path = stage_path + ".bullets";
        const auto bullets = stage.find("bullets");
        if (bullets == stage.end()) {
            fail(error, "Missing key: " + bullets_path);
            return false;
        }
        if (!bullets->is_array()) {
            fail(error, "Not an array: " + bullets_path);
            return false;
        }
        if (bullets->empty() || bullets->size() > MAX_SHOT_BULLETS) {
            fail(error, TextFormat("Out of range: %s has %zu bullets (must be >= 1 and <= %zu)", bullets_path.c_str(),
                                   bullets->size(), MAX_SHOT_BULLETS));
            return false;
        }
        ShotStage& stage_out = out.stages[s];
        for (std::size_t b = 0; b < bullets->size(); ++b) {
            const std::string bullet_path = bullets_path + "[" + std::to_string(b) + "]";
            const json& bullet = (*bullets)[b];
            if (!bullet.is_object()) {
                fail(error, "Not an object: " + bullet_path);
                return false;
            }
            warn_unknown_keys(bullet, (bullet_path + ".").c_str(), {"offset_x", "angle"});
            const std::string offset_path = bullet_path + ".offset_x";
            const std::optional<double> offset_x = find_number(bullet, "offset_x", offset_path.c_str(), error);
            if (!offset_x.has_value() ||
                !check_range(*offset_x, -MAX_SHOT_OFFSET_X, true, MAX_SHOT_OFFSET_X, offset_path.c_str(), error)) {
                return false;
            }
            const std::string angle_path = bullet_path + ".angle";
            const std::optional<double> angle = find_number(bullet, "angle", angle_path.c_str(), error);
            if (!angle.has_value() ||
                !check_range(*angle, -MAX_SHOT_ANGLE, true, MAX_SHOT_ANGLE, angle_path.c_str(), error)) {
                return false;
            }
            stage_out.bullets[b] = ShotBullet{static_cast<float>(*offset_x), static_cast<float>(*angle)};
        }
        stage_out.bullet_count = bullets->size();
    }
    out.stage_count = stages->size();
    return true;
}

}  // namespace

std::optional<Params> parse_params(const char* text, std::string& error) {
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
    warn_unknown_keys(root, "", {"player", "shot", "enemies", "progress", "item"});

    const json* player = find_object(root, "player", "player", error);
    if (player == nullptr) {
        return std::nullopt;
    }
    warn_unknown_keys(*player, "player.",
                      {"normal_speed", "slow_speed", "start_position", "lives", "invincible_time", "hitbox_radius"});

    Params params;
    const std::optional<float> normal_speed = read_speed(*player, "normal_speed", "player.normal_speed", error);
    if (!normal_speed.has_value()) {
        return std::nullopt;
    }
    const std::optional<float> slow_speed = read_speed(*player, "slow_speed", "player.slow_speed", error);
    if (!slow_speed.has_value()) {
        return std::nullopt;
    }
    const std::optional<Vector2> start_position =
        read_position(*player, "start_position", "player.start_position", error);
    if (!start_position.has_value()) {
        return std::nullopt;
    }
    // 残機、無敵の時間、当たり判定の大きさ（tasks.md T17 の決定3）
    const std::optional<int> lives = read_integer(*player, "lives", MIN_LIVES, MAX_LIVES, "player.lives", error);
    if (!lives.has_value()) {
        return std::nullopt;
    }
    const std::optional<float> invincible_time =
        read_positive(*player, "invincible_time", MAX_DURATION, "player.invincible_time", error);
    if (!invincible_time.has_value()) {
        return std::nullopt;
    }
    const std::optional<float> hitbox_radius =
        read_positive(*player, "hitbox_radius", MAX_HITBOX_RADIUS, "player.hitbox_radius", error);
    if (!hitbox_radius.has_value()) {
        return std::nullopt;
    }
    params.player.normal_speed = *normal_speed;
    params.player.slow_speed = *slow_speed;
    params.player.start_position = *start_position;
    params.player.lives = *lives;
    params.player.invincible_time = *invincible_time;
    params.player.hitbox_radius = *hitbox_radius;

    // 自機の弾（tasks.md T14）
    const json* shot = find_object(root, "shot", "shot", error);
    if (shot == nullptr) {
        return std::nullopt;
    }
    warn_unknown_keys(*shot, "shot.", {"interval", "bullet_speed", "stages"});
    const std::optional<double> interval = find_number(*shot, "interval", "shot.interval", error);
    if (!interval.has_value() || !check_range(*interval, 0.0, false, MAX_SHOT_INTERVAL, "shot.interval", error)) {
        return std::nullopt;
    }
    const std::optional<float> interval_float = to_positive_float(*interval, "shot.interval", error);
    if (!interval_float.has_value()) {
        return std::nullopt;
    }
    const std::optional<float> bullet_speed = read_speed(*shot, "bullet_speed", "shot.bullet_speed", error);
    if (!bullet_speed.has_value()) {
        return std::nullopt;
    }
    params.shot.interval = *interval_float;
    params.shot.bullet_speed = *bullet_speed;
    // 段階ごとの弾の並び（tasks.md T18 の決定2）
    if (!read_shot_stages(*shot, params.shot, error)) {
        return std::nullopt;
    }

    // 敵ごとの値（tasks.md T16 の決定4・11）
    const json* enemies = find_object(root, "enemies", "enemies", error);
    if (enemies == nullptr) {
        return std::nullopt;
    }
    warn_unknown_keys(*enemies, "enemies.", {"zako_dummy", "zako_straight", "boss_dummy"});
    const json* zako_dummy = find_object(*enemies, "zako_dummy", "enemies.zako_dummy", error);
    if (zako_dummy == nullptr) {
        return std::nullopt;
    }
    warn_unknown_keys(*zako_dummy, "enemies.zako_dummy.", {"speed", "hp"});
    const std::optional<float> zako_dummy_speed = read_speed(*zako_dummy, "speed", "enemies.zako_dummy.speed", error);
    if (!zako_dummy_speed.has_value()) {
        return std::nullopt;
    }
    const std::optional<int> zako_dummy_hp =
        read_integer(*zako_dummy, "hp", MIN_HP, MAX_HP, "enemies.zako_dummy.hp", error);
    if (!zako_dummy_hp.has_value()) {
        return std::nullopt;
    }
    // 雑魚A（tasks.md T21a の決定1）
    const json* zako_straight = find_object(*enemies, "zako_straight", "enemies.zako_straight", error);
    if (zako_straight == nullptr) {
        return std::nullopt;
    }
    warn_unknown_keys(*zako_straight, "enemies.zako_straight.", {"speed", "hp", "shot_interval", "bullet_speed"});
    const std::optional<float> zako_straight_speed =
        read_positive(*zako_straight, "speed", MAX_ZAKO_SPEED, "enemies.zako_straight.speed", error);
    if (!zako_straight_speed.has_value()) {
        return std::nullopt;
    }
    const std::optional<int> zako_straight_hp =
        read_integer(*zako_straight, "hp", MIN_HP, MAX_HP, "enemies.zako_straight.hp", error);
    if (!zako_straight_hp.has_value()) {
        return std::nullopt;
    }
    const std::optional<float> zako_straight_shot_interval =
        read_positive(*zako_straight, "shot_interval", MAX_DURATION, "enemies.zako_straight.shot_interval", error);
    if (!zako_straight_shot_interval.has_value()) {
        return std::nullopt;
    }
    const std::optional<float> zako_straight_bullet_speed =
        read_speed(*zako_straight, "bullet_speed", "enemies.zako_straight.bullet_speed", error);
    if (!zako_straight_bullet_speed.has_value()) {
        return std::nullopt;
    }
    const json* boss_dummy = find_object(*enemies, "boss_dummy", "enemies.boss_dummy", error);
    if (boss_dummy == nullptr) {
        return std::nullopt;
    }
    warn_unknown_keys(*boss_dummy, "enemies.boss_dummy.", {"hp", "shot_interval", "bullet_speed"});
    const std::optional<int> boss_dummy_hp =
        read_integer(*boss_dummy, "hp", MIN_HP, MAX_HP, "enemies.boss_dummy.hp", error);
    if (!boss_dummy_hp.has_value()) {
        return std::nullopt;
    }
    // ボスの撃ち方（tasks.md T17 の決定2・3）
    const std::optional<float> boss_dummy_shot_interval =
        read_positive(*boss_dummy, "shot_interval", MAX_DURATION, "enemies.boss_dummy.shot_interval", error);
    if (!boss_dummy_shot_interval.has_value()) {
        return std::nullopt;
    }
    const std::optional<float> boss_dummy_bullet_speed =
        read_speed(*boss_dummy, "bullet_speed", "enemies.boss_dummy.bullet_speed", error);
    if (!boss_dummy_bullet_speed.has_value()) {
        return std::nullopt;
    }
    params.enemies.zako_dummy.speed = *zako_dummy_speed;
    params.enemies.zako_dummy.hp = *zako_dummy_hp;
    params.enemies.zako_straight.speed = *zako_straight_speed;
    params.enemies.zako_straight.hp = *zako_straight_hp;
    params.enemies.zako_straight.shot_interval = *zako_straight_shot_interval;
    params.enemies.zako_straight.bullet_speed = *zako_straight_bullet_speed;
    params.enemies.boss_dummy.hp = *boss_dummy_hp;
    params.enemies.boss_dummy.shot_interval = *boss_dummy_shot_interval;
    params.enemies.boss_dummy.bullet_speed = *boss_dummy_bullet_speed;

    // ステージの進行（tasks.md T20 の決定9）
    const json* progress = find_object(root, "progress", "progress", error);
    if (progress == nullptr) {
        return std::nullopt;
    }
    warn_unknown_keys(*progress, "progress.", {"wave_time_limit", "stage_title_time", "all_clear_time"});
    const std::optional<float> wave_time_limit =
        read_positive(*progress, "wave_time_limit", MAX_WAVE_TIME_LIMIT, "progress.wave_time_limit", error);
    if (!wave_time_limit.has_value()) {
        return std::nullopt;
    }
    const std::optional<float> stage_title_time =
        read_positive(*progress, "stage_title_time", MAX_DURATION, "progress.stage_title_time", error);
    if (!stage_title_time.has_value()) {
        return std::nullopt;
    }
    const std::optional<float> all_clear_time =
        read_positive(*progress, "all_clear_time", MAX_DURATION, "progress.all_clear_time", error);
    if (!all_clear_time.has_value()) {
        return std::nullopt;
    }
    params.progress.wave_time_limit = *wave_time_limit;
    params.progress.stage_title_time = *stage_title_time;
    params.progress.all_clear_time = *all_clear_time;

    // パワーアップアイテム P（tasks.md T18 の決定7・8）
    const json* item = find_object(root, "item", "item", error);
    if (item == nullptr) {
        return std::nullopt;
    }
    warn_unknown_keys(*item, "item.", {"fall_speed", "pickup_radius"});
    const std::optional<float> fall_speed =
        read_positive(*item, "fall_speed", MAX_ITEM_FALL_SPEED, "item.fall_speed", error);
    if (!fall_speed.has_value()) {
        return std::nullopt;
    }
    const std::optional<float> pickup_radius =
        read_positive(*item, "pickup_radius", MAX_ITEM_PICKUP_RADIUS, "item.pickup_radius", error);
    if (!pickup_radius.has_value()) {
        return std::nullopt;
    }
    params.item.fall_speed = *fall_speed;
    params.item.pickup_radius = *pickup_radius;
    return params;
}

bool load_params(const char* directory, const char* path, Params& out, LoadErrors& errors, std::string& text) {
    const std::string full_path = std::string(directory) + path;
    char* loaded_text = LoadFileText(full_path.c_str());
    if (loaded_text == nullptr) {
        TraceLog(LOG_ERROR, "PARAMS: Failed to load %s: File not found or empty", full_path.c_str());
        errors.add(path, "File not found or empty");
        return false;
    }
    std::string error;
    const std::optional<Params> loaded = parse_params(loaded_text, error);
    if (!loaded.has_value()) {
        TraceLog(LOG_ERROR, "PARAMS: Failed to load %s", full_path.c_str());
        errors.add(path, error.c_str());
        UnloadFileText(loaded_text);
        return false;
    }
    out = *loaded;
    text = loaded_text;
    UnloadFileText(loaded_text);
    return true;
}

}  // namespace stg
