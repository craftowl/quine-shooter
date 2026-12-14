#include "game/json_reader.h"

#include <cmath>
#include <utility>

#include "raylib.h"

namespace stg::json_reader {

void fail(std::string& error, std::string reason) {
    TraceLog(LOG_WARNING, "PARAMS: %s", reason.c_str());
    error = std::move(reason);
}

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

bool check_range(double number, double min, bool min_inclusive, double max, const char* path, std::string& error) {
    const bool above_min = min_inclusive ? number >= min : number > min;
    if (above_min && number <= max) {
        return true;
    }
    fail(error, TextFormat("Out of range: %s is %g (must be %s %g and <= %g)", path, number, min_inclusive ? ">=" : ">",
                           min, max));
    return false;
}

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

std::optional<float> read_positive(const json& object, const char* name, double max, const char* path,
                                   std::string& error) {
    const std::optional<double> number = find_number(object, name, path, error);
    if (!number.has_value() || !check_range(*number, 0.0, false, max, path, error)) {
        return std::nullopt;
    }
    return to_positive_float(*number, path, error);
}

}  // namespace stg::json_reader
