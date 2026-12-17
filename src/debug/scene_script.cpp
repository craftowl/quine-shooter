#include "debug/scene_script.h"

#ifdef DEBUG

#include <initializer_list>
#include <string_view>
#include <utility>

#include "raylib.h"

#include "game/params.h"
#include "nlohmann/json.hpp"

namespace stg::debug {
namespace {

using nlohmann::json;

// 回すフレームの数の上限（10 分。tasks.md T16d）
constexpr int MAX_FRAMES = 36000;

// 失敗の理由を error に入れ、TraceLog に出す（ADR 0006）
void fail(std::string& error, std::string reason) {
    TraceLog(LOG_WARNING, "SCENE: %s", reason.c_str());
    error = std::move(reason);
}

// object の中で、names にない JSON のキーを警告する。失敗にはしない（params.json と同じ）
void warn_unknown_keys(const json& object, const std::string& prefix, std::initializer_list<std::string_view> names) {
    for (auto it = object.begin(); it != object.end(); ++it) {
        bool known = false;
        for (const std::string_view name : names) {
            if (it.key() == name) {
                known = true;
            }
        }
        if (!known) {
            TraceLog(LOG_WARNING, "SCENE: Unknown key %s%s is ignored", prefix.c_str(), it.key().c_str());
        }
    }
}

// value が整数で、min 以上 max 以下か。path はエラーに出すキーの名前
std::optional<int> read_int(const json& value, const std::string& path, int min, int max, std::string& error) {
    if (!value.is_number_integer()) {
        fail(error, "Not an integer: " + path);
        return std::nullopt;
    }
    // 整数だと確かめてから double で取り出す。とても大きい値は丸まるが、範囲の外として失敗にするので問題ない
    const double number = value.get<double>();
    if (number < static_cast<double>(min) || number > static_cast<double>(max)) {
        fail(error, TextFormat("Out of range: %s is %g (must be >= %d and <= %d)", path.c_str(), number, min, max));
        return std::nullopt;
    }
    return static_cast<int>(number);
}

// object の中の name を取り出す。なければ失敗
const json* find_key(const json& object, const char* name, const std::string& path, std::string& error) {
    const auto it = object.find(name);
    if (it == object.end()) {
        fail(error, "Missing key: " + path);
        return nullptr;
    }
    return &*it;
}

// hold の並びを、押しているキーにする。知らない値は失敗
bool read_hold(const json& hold, const std::string& path, InputState& keys, std::string& error) {
    if (!hold.is_array()) {
        fail(error, "Not an array: " + path);
        return false;
    }
    for (std::size_t i = 0; i < hold.size(); ++i) {
        const json& name = hold[i];
        const std::string item = path + "[" + std::to_string(i) + "]";
        if (!name.is_string()) {
            fail(error, "Not a string: " + item);
            return false;
        }
        const std::string key = name.get<std::string>();
        if (key == "left") {
            keys.left = true;
        } else if (key == "right") {
            keys.right = true;
        } else if (key == "up") {
            keys.up = true;
        } else if (key == "down") {
            keys.down = true;
        } else if (key == "slow") {
            keys.slow = true;
        } else if (key == "confirm") {
            keys.confirm = true;
        } else if (key == "pause") {
            keys.pause = true;
        } else if (key == "mute") {
            // 消音と解除（tasks.md T25 の決定8）
            keys.mute = true;
        } else {
            fail(error, "Unknown key name: " + item + " is \"" + key +
                            "\" (must be left, right, up, down, slow, confirm, pause or mute)");
            return false;
        }
    }
    return true;
}

// skip の並び（tasks.md T26 の決定10）を読む。frame は 0 以上 last_frame 以下で、小さい順に並び、同じフレームはない
bool read_skips(const json& skip, int last_frame, std::vector<SceneSkip>& skips, std::string& error) {
    if (!skip.is_array()) {
        fail(error, "Not an array: skip");
        return false;
    }
    for (std::size_t i = 0; i < skip.size(); ++i) {
        const json& item = skip[i];
        const std::string path = "skip[" + std::to_string(i) + "]";
        if (!item.is_object()) {
            fail(error, "Not an object: " + path);
            return false;
        }
        warn_unknown_keys(item, path + ".", {"frame", "to"});
        const json* frame = find_key(item, "frame", path + ".frame", error);
        if (frame == nullptr) {
            return false;
        }
        const std::optional<int> frame_number = read_int(*frame, path + ".frame", 0, last_frame, error);
        if (!frame_number.has_value()) {
            return false;
        }
        if (!skips.empty() && *frame_number <= skips.back().frame) {
            fail(error, "Not in ascending order without duplicates: " + path + ".frame");
            return false;
        }
        const json* to = find_key(item, "to", path + ".to", error);
        if (to == nullptr) {
            return false;
        }
        if (!to->is_string()) {
            fail(error, "Not a string: " + path + ".to");
            return false;
        }
        const std::string target = to->get<std::string>();
        SceneSkip entry{*frame_number, SkipTarget::NextWave};
        if (target == "next_stage") {
            entry.to = SkipTarget::NextStage;
        } else if (target == "boss") {
            entry.to = SkipTarget::Boss;
        } else if (target != "next_wave") {
            fail(error, "Unknown skip target: " + path + ".to is \"" + target + "\" (must be next_wave, next_stage or boss)");
            return false;
        }
        skips.push_back(entry);
    }
    return true;
}

}  // namespace

InputState SceneScript::input_at(int frame) const {
    InputState keys;
    for (const InputSpan& span : input) {
        if (frame < span.from || frame > span.to) {
            continue;
        }
        keys.left = keys.left || span.hold.left;
        keys.right = keys.right || span.hold.right;
        keys.up = keys.up || span.hold.up;
        keys.down = keys.down || span.hold.down;
        keys.slow = keys.slow || span.hold.slow;
        keys.confirm = keys.confirm || span.hold.confirm;
        keys.pause = keys.pause || span.hold.pause;
        keys.mute = keys.mute || span.hold.mute;
    }
    return keys;
}

std::optional<SceneScript> parse_scene_script(const char* text, std::string& error) {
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
    warn_unknown_keys(root, "",
                      {"start", "waves", "frames", "capture", "show_hitboxes", "shot_stage", "invincible", "skip", "input"});

    SceneScript script;
    // 最初の画面（tasks.md T19 の決定9）。"title" か "game"
    const json* start = find_key(root, "start", "start", error);
    if (start == nullptr) {
        return std::nullopt;
    }
    if (!start->is_string()) {
        fail(error, "Not a string: start");
        return std::nullopt;
    }
    const std::string start_scene = start->get<std::string>();
    if (start_scene == "game") {
        script.start_in_game = true;
    } else if (start_scene != "title") {
        fail(error, "Unknown scene: start is \"" + start_scene + "\" (must be title or game)");
        return std::nullopt;
    }
    // 読むウェーブ定義（tasks.md T20 の決定12）。ファイルがあるかは、読むときに確かめる
    const json* waves = find_key(root, "waves", "waves", error);
    if (waves == nullptr) {
        return std::nullopt;
    }
    if (!waves->is_string()) {
        fail(error, "Not a string: waves");
        return std::nullopt;
    }
    script.waves = waves->get<std::string>();
    const json* frames = find_key(root, "frames", "frames", error);
    if (frames == nullptr) {
        return std::nullopt;
    }
    const std::optional<int> frame_count = read_int(*frames, "frames", 1, MAX_FRAMES, error);
    if (!frame_count.has_value()) {
        return std::nullopt;
    }
    script.frames = *frame_count;
    const int last_frame = script.frames - 1;

    // 撮るフレーム。1つ以上で、小さい順に並んでいて重複がない（並べ替えない）
    const json* capture = find_key(root, "capture", "capture", error);
    if (capture == nullptr) {
        return std::nullopt;
    }
    if (!capture->is_array() || capture->empty()) {
        fail(error, "Not a non-empty array: capture");
        return std::nullopt;
    }
    for (std::size_t i = 0; i < capture->size(); ++i) {
        const std::string path = "capture[" + std::to_string(i) + "]";
        const std::optional<int> frame = read_int((*capture)[i], path, 0, last_frame, error);
        if (!frame.has_value()) {
            return std::nullopt;
        }
        if (!script.captures.empty() && *frame <= script.captures.back()) {
            fail(error, "Not in ascending order without duplicates: " + path);
            return std::nullopt;
        }
        script.captures.push_back(*frame);
    }

    const json* show_hitboxes = find_key(root, "show_hitboxes", "show_hitboxes", error);
    if (show_hitboxes == nullptr) {
        return std::nullopt;
    }
    if (!show_hitboxes->is_boolean()) {
        fail(error, "Not a boolean: show_hitboxes");
        return std::nullopt;
    }
    script.show_hitboxes = show_hitboxes->get<bool>();

    // 始めのショットの段階（tasks.md T18 の決定13）。上限は params.json の段階の数なので、check_shot_stage で確かめる
    const json* shot_stage = find_key(root, "shot_stage", "shot_stage", error);
    if (shot_stage == nullptr) {
        return std::nullopt;
    }
    const std::optional<int> stage = read_int(*shot_stage, "shot_stage", 1, static_cast<int>(MAX_SHOT_STAGES), error);
    if (!stage.has_value()) {
        return std::nullopt;
    }
    script.shot_stage = *stage;

    // デバッグの無敵とステージスキップ（tasks.md T26 の決定10）。どちらも省けない
    const json* invincible = find_key(root, "invincible", "invincible", error);
    if (invincible == nullptr) {
        return std::nullopt;
    }
    if (!invincible->is_boolean()) {
        fail(error, "Not a boolean: invincible");
        return std::nullopt;
    }
    script.invincible = invincible->get<bool>();
    const json* skip = find_key(root, "skip", "skip", error);
    if (skip == nullptr || !read_skips(*skip, last_frame, script.skips, error)) {
        return std::nullopt;
    }

    // 押しているキーの範囲。0 ≤ from ≤ to ≤ frames - 1
    const json* input = find_key(root, "input", "input", error);
    if (input == nullptr) {
        return std::nullopt;
    }
    if (!input->is_array()) {
        fail(error, "Not an array: input");
        return std::nullopt;
    }
    for (std::size_t i = 0; i < input->size(); ++i) {
        const json& item = (*input)[i];
        const std::string path = "input[" + std::to_string(i) + "]";
        if (!item.is_object()) {
            fail(error, "Not an object: " + path);
            return std::nullopt;
        }
        warn_unknown_keys(item, path + ".", {"from", "to", "hold"});
        const json* from = find_key(item, "from", path + ".from", error);
        if (from == nullptr) {
            return std::nullopt;
        }
        const std::optional<int> from_frame = read_int(*from, path + ".from", 0, last_frame, error);
        if (!from_frame.has_value()) {
            return std::nullopt;
        }
        const json* to = find_key(item, "to", path + ".to", error);
        if (to == nullptr) {
            return std::nullopt;
        }
        const std::optional<int> to_frame = read_int(*to, path + ".to", *from_frame, last_frame, error);
        if (!to_frame.has_value()) {
            return std::nullopt;
        }
        const json* hold = find_key(item, "hold", path + ".hold", error);
        if (hold == nullptr) {
            return std::nullopt;
        }
        InputSpan span{*from_frame, *to_frame, InputState{}};
        if (!read_hold(*hold, path + ".hold", span.hold, error)) {
            return std::nullopt;
        }
        script.input.push_back(span);
    }
    return script;
}

bool check_shot_stage(const SceneScript& script, std::size_t stage_count) {
    // タイトルで START を選ぶと段階が 1 に戻るので、"start": "title" の台本では 1 しか書けない（決定5・13）
    if (!script.start_in_game && script.shot_stage != 1) {
        TraceLog(LOG_ERROR, "SCENE: shot_stage is %d but must be 1 when start is \"title\"", script.shot_stage);
        return false;
    }
    if (script.shot_stage < 1 || static_cast<std::size_t>(script.shot_stage) > stage_count) {
        TraceLog(LOG_ERROR, "SCENE: Out of range: shot_stage is %d (must be >= 1 and <= %zu, the number of shot.stages)",
                 script.shot_stage, stage_count);
        return false;
    }
    return true;
}

std::optional<SceneRun> load_scene_run(int argc, char** argv) {
    const char* scene_path = nullptr;
    const char* out_dir = nullptr;
    // 1つずつ読み進める。知らないオプションと、値のない最後のオプションは失敗にする
    for (int i = 1; i < argc; ++i) {
        const std::string_view option = argv[i];
        if (option != "--scene" && option != "--out") {
            TraceLog(LOG_ERROR, "SCENE: Unknown argument: %s", argv[i]);
            return std::nullopt;
        }
        if (i + 1 >= argc) {
            TraceLog(LOG_ERROR, "SCENE: Missing value for %s", argv[i]);
            return std::nullopt;
        }
        ++i;
        if (option == "--scene") {
            scene_path = argv[i];
        } else {
            out_dir = argv[i];
        }
    }
    if (scene_path == nullptr || out_dir == nullptr) {
        TraceLog(LOG_ERROR, "SCENE: Usage: 2DShooting --scene <scene.json> --out <directory>");
        return std::nullopt;
    }
    char* text = LoadFileText(scene_path);
    if (text == nullptr) {
        TraceLog(LOG_ERROR, "SCENE: Failed to load %s: File not found or empty", scene_path);
        return std::nullopt;
    }
    std::string error;
    std::optional<SceneScript> script = parse_scene_script(text, error);
    UnloadFileText(text);
    if (!script.has_value()) {
        TraceLog(LOG_ERROR, "SCENE: Failed to load %s", scene_path);
        return std::nullopt;
    }
    if (!DirectoryExists(out_dir) && MakeDirectory(out_dir) != 0) {
        TraceLog(LOG_ERROR, "SCENE: Failed to create the output directory %s", out_dir);
        return std::nullopt;
    }
    return SceneRun{std::move(*script), out_dir, GetFileNameWithoutExt(scene_path)};
}

}  // namespace stg::debug

#endif  // DEBUG
