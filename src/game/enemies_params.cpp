#include "game/enemies_params.h"

#include <cmath>
#include <initializer_list>
#include <numbers>
#include <string>
#include <string_view>

#include "raylib.h"

#include "game/json_reader.h"

// params.json の enemies を読む処理（tasks.md T22 の決定16）。params.cpp が 500 行を超えないように、params.cpp から移した。
// 失敗のログの文面は、移す前と同じ

namespace stg {
namespace {

using namespace json_reader;

// 雑魚の速さの上限（px/秒）。揺れを含めた速さの合計の目安で、体のすり抜けが起きないようにする（tasks.md T21 の決定2）
constexpr double MAX_ZAKO_SPEED = 150.0;
// 敵の HP の範囲。上限は書き間違い（2000000 など）を止めるための値（tasks.md T16 の決定11）
constexpr double MIN_HP = 1.0;
constexpr double MAX_HP = 10000.0;
// ボスの撃つ間隔などの上限（秒。tasks.md T17 の決定3）。params.cpp の同じ名前の値と同じ
constexpr double MAX_DURATION = 10.0;
// 雑魚B の揺れの振れ幅（px）の上限と、周期（秒）の範囲（tasks.md T21b の決定8）。周期の下限がないと、振れ幅が 0 のときに
// キーをまたぐ検査を通るとても小さい周期で、揺れの位置の式が NaN になる（レビューの指摘）。上限は seconds_to_updates の上限と同じ
constexpr double MAX_SWAY_AMPLITUDE = 200.0;
constexpr double MIN_SWAY_PERIOD = 0.5;
constexpr double MAX_SWAY_PERIOD = 60.0;
// 雑魚C の止まる y（px。画面の上半分）、扇を撃つ回数、扇の隣り合う弾の角度（度）の範囲（tasks.md T21b の決定9）
constexpr double MAX_STOP_Y = 320.0;
constexpr double MIN_VOLLEY_COUNT = 1.0;
constexpr double MAX_VOLLEY_COUNT = 10.0;
constexpr double MAX_SPREAD_ANGLE = 60.0;
// ボス boss_core の扇の弾の数の範囲（tasks.md T22 の決定10）
constexpr double MIN_FAN_WAY_COUNT = 1.0;
constexpr double MAX_FAN_WAY_COUNT = 15.0;
// ボス boss_core の渦の腕の数と回る速さ（度/秒）、輪の弾の数、輪の左右の点の距離（px。画面の幅の半分）の範囲
// （tasks.md T22 の決定10）
constexpr double MIN_SPIRAL_ARM_COUNT = 1.0;
constexpr double MAX_SPIRAL_ARM_COUNT = 8.0;
constexpr double MAX_SPIRAL_ROTATION_SPEED = 720.0;
constexpr double MIN_RING_BULLET_COUNT = 1.0;
constexpr double MAX_RING_BULLET_COUNT = 64.0;
constexpr double MAX_RING_EMITTER_OFFSET_X = 240.0;
// 敵の点の範囲（tasks.md T23 の決定6）。上限は書き間違いを止めるための値。params.cpp の同じ名前の値と同じ
constexpr double MAX_SCORE_PARAM = 1000000.0;

// object の中の name を数として読み、範囲に入っているかを確かめて、double のまま返す
std::optional<double> read_number_in_range(const json& object, const char* name, double min, bool min_inclusive,
                                           double max, const char* path, std::string& error) {
    const std::optional<double> number = find_number(object, name, path, error);
    if (!number.has_value() || !check_range(*number, min, min_inclusive, max, path, error)) {
        return std::nullopt;
    }
    return number;
}

// enemies.<id> の cell_score と defeat_score を読む（tasks.md T23 の決定6）。どちらも 0 以上の整数
bool read_enemy_score(const json& enemy, const char* id, EnemyScoreParams& out, std::string& error) {
    const std::string cell_path = std::string("enemies.") + id + ".cell_score";
    const std::optional<int> cell_score =
        read_integer(enemy, "cell_score", 0.0, MAX_SCORE_PARAM, cell_path.c_str(), error);
    if (!cell_score.has_value()) {
        return false;
    }
    const std::string defeat_path = std::string("enemies.") + id + ".defeat_score";
    const std::optional<int> defeat_score =
        read_integer(enemy, "defeat_score", 0.0, MAX_SCORE_PARAM, defeat_path.c_str(), error);
    if (!defeat_score.has_value()) {
        return false;
    }
    out.cell_score = *cell_score;
    out.defeat_score = *defeat_score;
    return true;
}

// enemies.zako_sway を読む（tasks.md T21b の決定3・8）
bool read_zako_sway(const json& enemies, ZakoSwayParams& out, std::string& error) {
    const json* sway = find_object(enemies, "zako_sway", "enemies.zako_sway", error);
    if (sway == nullptr) {
        return false;
    }
    warn_unknown_keys(*sway, "enemies.zako_sway.",
                      {"speed", "hp", "sway_amplitude", "sway_period", "shot_interval", "bullet_speed", "cell_score",
                       "defeat_score"});
    // キーをまたぐ検査は double で計算するので、速さ・振れ幅・周期は double のまま読む（決定3）
    const std::optional<double> speed =
        read_number_in_range(*sway, "speed", 0.0, false, MAX_ZAKO_SPEED, "enemies.zako_sway.speed", error);
    if (!speed.has_value()) {
        return false;
    }
    const std::optional<float> speed_float = to_positive_float(*speed, "enemies.zako_sway.speed", error);
    if (!speed_float.has_value()) {
        return false;
    }
    const std::optional<int> hp = read_integer(*sway, "hp", MIN_HP, MAX_HP, "enemies.zako_sway.hp", error);
    if (!hp.has_value()) {
        return false;
    }
    const std::optional<double> amplitude = read_number_in_range(
        *sway, "sway_amplitude", 0.0, true, MAX_SWAY_AMPLITUDE, "enemies.zako_sway.sway_amplitude", error);
    if (!amplitude.has_value()) {
        return false;
    }
    const std::optional<double> period = read_number_in_range(*sway, "sway_period", MIN_SWAY_PERIOD, true,
                                                              MAX_SWAY_PERIOD, "enemies.zako_sway.sway_period", error);
    if (!period.has_value()) {
        return false;
    }
    const std::optional<float> shot_interval =
        read_positive(*sway, "shot_interval", MAX_DURATION, "enemies.zako_sway.shot_interval", error);
    if (!shot_interval.has_value()) {
        return false;
    }
    const std::optional<float> bullet_speed = read_speed(*sway, "bullet_speed", "enemies.zako_sway.bullet_speed", error);
    if (!bullet_speed.has_value()) {
        return false;
    }
    // 揺れの横の速さの最大と下へ進む速さを合わせて、雑魚の速さの目安を超えない（T21 の決定2、T21b の決定3）
    // raylib の PI は float なので、double の π を使う
    const double total_speed = *speed + *amplitude * 2.0 * std::numbers::pi / *period;
    if (total_speed > MAX_ZAKO_SPEED) {
        fail(error, TextFormat("Out of range: enemies.zako_sway.speed + sway_amplitude * 2 * pi / sway_period is %g "
                               "(must be <= %g)",
                               total_speed, MAX_ZAKO_SPEED));
        return false;
    }
    if (!read_enemy_score(*sway, "zako_sway", out.score, error)) {
        return false;
    }
    out.speed = *speed_float;
    out.hp = *hp;
    out.sway_amplitude = static_cast<float>(*amplitude);
    out.sway_period = static_cast<float>(*period);
    out.shot_interval = *shot_interval;
    out.bullet_speed = *bullet_speed;
    return true;
}

// enemies.zako_turret を読む（tasks.md T21b の決定4・9）
bool read_zako_turret(const json& enemies, ZakoTurretParams& out, std::string& error) {
    const json* turret = find_object(enemies, "zako_turret", "enemies.zako_turret", error);
    if (turret == nullptr) {
        return false;
    }
    warn_unknown_keys(*turret, "enemies.zako_turret.",
                      {"speed", "hp", "stop_y", "volley_count", "shot_interval", "spread_angle", "bullet_speed",
                       "cell_score", "defeat_score"});
    const std::optional<float> speed =
        read_positive(*turret, "speed", MAX_ZAKO_SPEED, "enemies.zako_turret.speed", error);
    if (!speed.has_value()) {
        return false;
    }
    const std::optional<int> hp = read_integer(*turret, "hp", MIN_HP, MAX_HP, "enemies.zako_turret.hp", error);
    if (!hp.has_value()) {
        return false;
    }
    const std::optional<double> stop_y =
        read_number_in_range(*turret, "stop_y", 0.0, true, MAX_STOP_Y, "enemies.zako_turret.stop_y", error);
    if (!stop_y.has_value()) {
        return false;
    }
    const std::optional<int> volley_count = read_integer(*turret, "volley_count", MIN_VOLLEY_COUNT, MAX_VOLLEY_COUNT,
                                                         "enemies.zako_turret.volley_count", error);
    if (!volley_count.has_value()) {
        return false;
    }
    const std::optional<float> shot_interval =
        read_positive(*turret, "shot_interval", MAX_DURATION, "enemies.zako_turret.shot_interval", error);
    if (!shot_interval.has_value()) {
        return false;
    }
    const std::optional<float> spread_angle =
        read_positive(*turret, "spread_angle", MAX_SPREAD_ANGLE, "enemies.zako_turret.spread_angle", error);
    if (!spread_angle.has_value()) {
        return false;
    }
    const std::optional<float> bullet_speed =
        read_speed(*turret, "bullet_speed", "enemies.zako_turret.bullet_speed", error);
    if (!bullet_speed.has_value()) {
        return false;
    }
    if (!read_enemy_score(*turret, "zako_turret", out.score, error)) {
        return false;
    }
    out.speed = *speed;
    out.hp = *hp;
    out.stop_y = static_cast<float>(*stop_y);
    out.volley_count = *volley_count;
    out.shot_interval = *shot_interval;
    out.spread_angle = *spread_angle;
    out.bullet_speed = *bullet_speed;
    return true;
}

// 0 より大きく 1 より小さい割合を読む（tasks.md T22 の決定10）。float にしたときに 0 や 1 になる値も失敗にする
std::optional<float> read_ratio(const json& object, const char* name, const char* path, std::string& error) {
    const std::optional<double> number = find_number(object, name, path, error);
    if (!number.has_value()) {
        return std::nullopt;
    }
    const float value = static_cast<float>(*number);
    if (!(*number > 0.0 && *number < 1.0 && value > 0.0f && value < 1.0f)) {
        fail(error, TextFormat("Out of range: %s is %g (must be > 0 and < 1)", path, *number));
        return std::nullopt;
    }
    return value;
}

// enemies.boss_core.spiral を読む（攻撃2 の渦。tasks.md T22 の決定7・10）
bool read_boss_core_spiral(const json& core, BossCoreSpiralParams& out, std::string& error) {
    const json* spiral = find_object(core, "spiral", "enemies.boss_core.spiral", error);
    if (spiral == nullptr) {
        return false;
    }
    warn_unknown_keys(*spiral, "enemies.boss_core.spiral.",
                      {"shot_interval", "arm_count", "rotation_speed", "bullet_speed"});
    const std::optional<float> shot_interval =
        read_positive(*spiral, "shot_interval", MAX_DURATION, "enemies.boss_core.spiral.shot_interval", error);
    if (!shot_interval.has_value()) {
        return false;
    }
    const std::optional<int> arm_count = read_integer(*spiral, "arm_count", MIN_SPIRAL_ARM_COUNT, MAX_SPIRAL_ARM_COUNT,
                                                      "enemies.boss_core.spiral.arm_count", error);
    if (!arm_count.has_value()) {
        return false;
    }
    const std::optional<float> rotation_speed = read_positive(
        *spiral, "rotation_speed", MAX_SPIRAL_ROTATION_SPEED, "enemies.boss_core.spiral.rotation_speed", error);
    if (!rotation_speed.has_value()) {
        return false;
    }
    const std::optional<float> bullet_speed =
        read_speed(*spiral, "bullet_speed", "enemies.boss_core.spiral.bullet_speed", error);
    if (!bullet_speed.has_value()) {
        return false;
    }
    out.shot_interval = *shot_interval;
    out.arm_count = *arm_count;
    out.rotation_speed = *rotation_speed;
    out.bullet_speed = *bullet_speed;
    return true;
}

// enemies.boss_core.ring を読む（攻撃3 の輪と狙い撃ち。tasks.md T22 の決定7・10）
bool read_boss_core_ring(const json& core, BossCoreRingParams& out, std::string& error) {
    const json* ring = find_object(core, "ring", "enemies.boss_core.ring", error);
    if (ring == nullptr) {
        return false;
    }
    warn_unknown_keys(*ring, "enemies.boss_core.ring.",
                      {"shot_interval", "bullet_count", "bullet_speed", "emitter_offset_x", "aimed_interval",
                       "aimed_bullet_speed"});
    const std::optional<float> shot_interval =
        read_positive(*ring, "shot_interval", MAX_DURATION, "enemies.boss_core.ring.shot_interval", error);
    if (!shot_interval.has_value()) {
        return false;
    }
    const std::optional<int> bullet_count = read_integer(*ring, "bullet_count", MIN_RING_BULLET_COUNT,
                                                         MAX_RING_BULLET_COUNT, "enemies.boss_core.ring.bullet_count",
                                                         error);
    if (!bullet_count.has_value()) {
        return false;
    }
    const std::optional<float> bullet_speed =
        read_speed(*ring, "bullet_speed", "enemies.boss_core.ring.bullet_speed", error);
    if (!bullet_speed.has_value()) {
        return false;
    }
    const std::optional<double> emitter_offset_x = read_number_in_range(
        *ring, "emitter_offset_x", 0.0, true, MAX_RING_EMITTER_OFFSET_X, "enemies.boss_core.ring.emitter_offset_x",
        error);
    if (!emitter_offset_x.has_value()) {
        return false;
    }
    const std::optional<float> aimed_interval =
        read_positive(*ring, "aimed_interval", MAX_DURATION, "enemies.boss_core.ring.aimed_interval", error);
    if (!aimed_interval.has_value()) {
        return false;
    }
    const std::optional<float> aimed_bullet_speed =
        read_speed(*ring, "aimed_bullet_speed", "enemies.boss_core.ring.aimed_bullet_speed", error);
    if (!aimed_bullet_speed.has_value()) {
        return false;
    }
    out.shot_interval = *shot_interval;
    out.bullet_count = *bullet_count;
    out.bullet_speed = *bullet_speed;
    out.emitter_offset_x = static_cast<float>(*emitter_offset_x);
    out.aimed_interval = *aimed_interval;
    out.aimed_bullet_speed = *aimed_bullet_speed;
    return true;
}

// enemies.boss_core を読む（tasks.md T22 の決定10）
bool read_boss_core(const json& enemies, BossCoreParams& out, std::string& error) {
    const json* core = find_object(enemies, "boss_core", "enemies.boss_core", error);
    if (core == nullptr) {
        return false;
    }
    warn_unknown_keys(*core, "enemies.boss_core.",
                      {"hp", "enter_speed", "phase2_hp_ratio", "phase3_hp_ratio", "phase_change_pause", "fan", "spiral",
                       "ring", "cell_score", "defeat_score"});
    const std::optional<int> hp = read_integer(*core, "hp", MIN_HP, MAX_HP, "enemies.boss_core.hp", error);
    if (!hp.has_value()) {
        return false;
    }
    const std::optional<float> enter_speed = read_speed(*core, "enter_speed", "enemies.boss_core.enter_speed", error);
    if (!enter_speed.has_value()) {
        return false;
    }
    // 段階の切り替え（T22 の決定6・8）
    const std::optional<float> phase2_hp_ratio =
        read_ratio(*core, "phase2_hp_ratio", "enemies.boss_core.phase2_hp_ratio", error);
    if (!phase2_hp_ratio.has_value()) {
        return false;
    }
    const std::optional<float> phase3_hp_ratio =
        read_ratio(*core, "phase3_hp_ratio", "enemies.boss_core.phase3_hp_ratio", error);
    if (!phase3_hp_ratio.has_value()) {
        return false;
    }
    // 攻撃3 の割合は攻撃2 の割合より小さい（決定10）。段階の判定と同じく float で比べる（T22b の決定1）
    if (!(*phase3_hp_ratio < *phase2_hp_ratio)) {
        fail(error, TextFormat("Out of range: enemies.boss_core.phase3_hp_ratio is %g (must be < "
                               "enemies.boss_core.phase2_hp_ratio %g)",
                               static_cast<double>(*phase3_hp_ratio), static_cast<double>(*phase2_hp_ratio)));
        return false;
    }
    const std::optional<float> phase_change_pause =
        read_positive(*core, "phase_change_pause", MAX_DURATION, "enemies.boss_core.phase_change_pause", error);
    if (!phase_change_pause.has_value()) {
        return false;
    }
    // 攻撃1 の扇（T22 の決定7）
    const json* fan = find_object(*core, "fan", "enemies.boss_core.fan", error);
    if (fan == nullptr) {
        return false;
    }
    warn_unknown_keys(*fan, "enemies.boss_core.fan.", {"shot_interval", "way_count", "spread_angle", "bullet_speed"});
    const std::optional<float> shot_interval =
        read_positive(*fan, "shot_interval", MAX_DURATION, "enemies.boss_core.fan.shot_interval", error);
    if (!shot_interval.has_value()) {
        return false;
    }
    const std::optional<int> way_count = read_integer(*fan, "way_count", MIN_FAN_WAY_COUNT, MAX_FAN_WAY_COUNT,
                                                      "enemies.boss_core.fan.way_count", error);
    if (!way_count.has_value()) {
        return false;
    }
    const std::optional<float> spread_angle =
        read_positive(*fan, "spread_angle", MAX_SPREAD_ANGLE, "enemies.boss_core.fan.spread_angle", error);
    if (!spread_angle.has_value()) {
        return false;
    }
    const std::optional<float> bullet_speed =
        read_speed(*fan, "bullet_speed", "enemies.boss_core.fan.bullet_speed", error);
    if (!bullet_speed.has_value()) {
        return false;
    }
    if (!read_enemy_score(*core, "boss_core", out.score, error)) {
        return false;
    }
    out.hp = *hp;
    out.enter_speed = *enter_speed;
    out.phase2_hp_ratio = *phase2_hp_ratio;
    out.phase3_hp_ratio = *phase3_hp_ratio;
    out.phase_change_pause = *phase_change_pause;
    out.fan.shot_interval = *shot_interval;
    out.fan.way_count = *way_count;
    out.fan.spread_angle = *spread_angle;
    out.fan.bullet_speed = *bullet_speed;
    // 攻撃2 の渦と攻撃3 の輪（T22 の決定7）
    return read_boss_core_spiral(*core, out.spiral, error) && read_boss_core_ring(*core, out.ring, error);
}

}  // namespace

bool read_enemies(const nlohmann::json& enemies, EnemiesParams& out, std::string& error) {
    warn_unknown_keys(enemies, "enemies.",
                      {"zako_dummy", "zako_straight", "zako_sway", "zako_turret", "boss_dummy", "boss_core"});
    const json* zako_dummy = find_object(enemies, "zako_dummy", "enemies.zako_dummy", error);
    if (zako_dummy == nullptr) {
        return false;
    }
    warn_unknown_keys(*zako_dummy, "enemies.zako_dummy.", {"speed", "hp", "cell_score", "defeat_score"});
    const std::optional<float> zako_dummy_speed = read_speed(*zako_dummy, "speed", "enemies.zako_dummy.speed", error);
    if (!zako_dummy_speed.has_value()) {
        return false;
    }
    const std::optional<int> zako_dummy_hp =
        read_integer(*zako_dummy, "hp", MIN_HP, MAX_HP, "enemies.zako_dummy.hp", error);
    if (!zako_dummy_hp.has_value() || !read_enemy_score(*zako_dummy, "zako_dummy", out.zako_dummy.score, error)) {
        return false;
    }
    // 雑魚A（tasks.md T21a の決定1）
    const json* zako_straight = find_object(enemies, "zako_straight", "enemies.zako_straight", error);
    if (zako_straight == nullptr) {
        return false;
    }
    warn_unknown_keys(*zako_straight, "enemies.zako_straight.", {"speed", "hp", "shot_interval", "bullet_speed", "cell_score", "defeat_score"});
    const std::optional<float> zako_straight_speed =
        read_positive(*zako_straight, "speed", MAX_ZAKO_SPEED, "enemies.zako_straight.speed", error);
    if (!zako_straight_speed.has_value()) {
        return false;
    }
    const std::optional<int> zako_straight_hp =
        read_integer(*zako_straight, "hp", MIN_HP, MAX_HP, "enemies.zako_straight.hp", error);
    if (!zako_straight_hp.has_value()) {
        return false;
    }
    const std::optional<float> zako_straight_shot_interval =
        read_positive(*zako_straight, "shot_interval", MAX_DURATION, "enemies.zako_straight.shot_interval", error);
    if (!zako_straight_shot_interval.has_value()) {
        return false;
    }
    const std::optional<float> zako_straight_bullet_speed =
        read_speed(*zako_straight, "bullet_speed", "enemies.zako_straight.bullet_speed", error);
    if (!zako_straight_bullet_speed.has_value() ||
        !read_enemy_score(*zako_straight, "zako_straight", out.zako_straight.score, error)) {
        return false;
    }
    // 雑魚B・C（tasks.md T21b の決定3・4・8・9）
    if (!read_zako_sway(enemies, out.zako_sway, error) ||
        !read_zako_turret(enemies, out.zako_turret, error)) {
        return false;
    }
    const json* boss_dummy = find_object(enemies, "boss_dummy", "enemies.boss_dummy", error);
    if (boss_dummy == nullptr) {
        return false;
    }
    warn_unknown_keys(*boss_dummy, "enemies.boss_dummy.", {"hp", "shot_interval", "bullet_speed", "cell_score", "defeat_score"});
    const std::optional<int> boss_dummy_hp =
        read_integer(*boss_dummy, "hp", MIN_HP, MAX_HP, "enemies.boss_dummy.hp", error);
    if (!boss_dummy_hp.has_value()) {
        return false;
    }
    // ボスの撃ち方（tasks.md T17 の決定2・3）
    const std::optional<float> boss_dummy_shot_interval =
        read_positive(*boss_dummy, "shot_interval", MAX_DURATION, "enemies.boss_dummy.shot_interval", error);
    if (!boss_dummy_shot_interval.has_value()) {
        return false;
    }
    const std::optional<float> boss_dummy_bullet_speed =
        read_speed(*boss_dummy, "bullet_speed", "enemies.boss_dummy.bullet_speed", error);
    if (!boss_dummy_bullet_speed.has_value() ||
        !read_enemy_score(*boss_dummy, "boss_dummy", out.boss_dummy.score, error)) {
        return false;
    }
    out.zako_dummy.speed = *zako_dummy_speed;
    out.zako_dummy.hp = *zako_dummy_hp;
    out.zako_straight.speed = *zako_straight_speed;
    out.zako_straight.hp = *zako_straight_hp;
    out.zako_straight.shot_interval = *zako_straight_shot_interval;
    out.zako_straight.bullet_speed = *zako_straight_bullet_speed;
    out.boss_dummy.hp = *boss_dummy_hp;
    out.boss_dummy.shot_interval = *boss_dummy_shot_interval;
    out.boss_dummy.bullet_speed = *boss_dummy_bullet_speed;
    // 本物のボス（tasks.md T22 の決定10）
    return read_boss_core(enemies, out.boss_core, error);
}

}  // namespace stg
