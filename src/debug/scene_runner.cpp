#include "debug/scene_runner.h"

#ifdef DEBUG

#include <array>
#include <cstddef>
#include <cstdio>

#include "raylib.h"

#include "debug/screen_capture.h"

namespace stg::debug {
namespace {

// 書き出すパスを入れる配列の大きさ。フレームの途中で operator new を使わないように、固定長にする（ADR 0010 の決定6）
constexpr std::size_t MAX_PATH_LENGTH = 1024;

}  // namespace

bool run_scene(const SceneScript& script, SceneFrameFunc frame, const char* out_dir, const char* scene_name) {
    TraceLog(LOG_INFO, "SCENE: Running %s (%d frames, %d captures, hitboxes %s)", scene_name, script.frames,
             static_cast<int>(script.captures.size()), script.show_hitboxes ? "on" : "off");
    // 無敵とスキップは、使う台本でだけログに出す（今までの台本のログを変えない）
    if (script.invincible || !script.skips.empty()) {
        TraceLog(LOG_INFO, "SCENE: Invincible %s, %d skips", script.invincible ? "on" : "off",
                 static_cast<int>(script.skips.size()));
    }
    std::size_t next_capture = 0;
    std::size_t next_skip = 0;
    std::array<char, MAX_PATH_LENGTH> path{};
    DebugControls controls{.show_hitboxes = script.show_hitboxes, .invincible = script.invincible, .skip = std::nullopt};
    for (int index = 0; index < script.frames; ++index) {
        // そのフレームの skip だけを入れる（tasks.md T26 の決定10）
        controls.skip.reset();
        if (next_skip < script.skips.size() && script.skips[next_skip].frame == index) {
            controls.skip = script.skips[next_skip].to;
            ++next_skip;
        }
        if (!frame(script.input_at(index), controls)) {
            // false を返すのは、skip で飛べなかったときだけ（理由は SceneManager がログに出してある）
            TraceLog(LOG_ERROR, "SCENE: Could not skip to %s at frame %d",
                     controls.skip.has_value() ? skip_target_name(*controls.skip) : "-", index);
            return false;
        }
        if (next_capture >= script.captures.size() || script.captures[next_capture] != index) {
            continue;
        }
        const int length = std::snprintf(path.data(), path.size(), "%s/%s_%05d.png", out_dir, scene_name, index);
        if (length < 0 || static_cast<std::size_t>(length) >= path.size()) {
            TraceLog(LOG_ERROR, "SCENE: The output path is too long (more than %d characters): %s/%s_%05d.png",
                     static_cast<int>(path.size() - 1), out_dir, scene_name, index);
            return false;
        }
        if (!capture_screen(path.data())) {
            return false;
        }
        TraceLog(LOG_INFO, "SCENE: Captured frame %d to %s", index, path.data());
        ++next_capture;
    }
    return true;
}

}  // namespace stg::debug

#endif  // DEBUG
