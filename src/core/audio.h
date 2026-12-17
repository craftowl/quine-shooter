#pragma once

#include <array>

#include "raylib.h"

#include "core/sound_effects.h"

namespace stg {

struct AudioParams;  // game/params.h（core から game のヘッダーを読まないように、宣言だけにする）

// BGM をどうするか（tasks.md T25 の決定2）
enum class BgmState { Stopped, Playing, Paused };

// 音の装置と素材（tasks.md T25 の決定5・6）。音の関数は update() の外（フレームの最後）でだけ呼ぶ
class Audio {
public:
    // 起動時に1回呼ぶ。device_available が false（ヘッドレス版）なら、装置を開かず素材も読まず、ログだけを出す。
    // 読めない素材は、警告を出してその音を鳴らさない（AGENT.md、ADR 0006）
    void init(bool device_available);
    void shutdown();
    // フレームの最後に呼ぶ。effects の SE を鳴らし、BGM を bgm にそろえ、音量と消音を入れる。
    // SE、BGM の再生・一時停止・再開・停止、消音の切り替えは、装置がなくてもログに出す（決定6）
    void update(const SoundEffects& effects, BgmState bgm, bool muted, const AudioParams& params);

private:
    bool device_ready_ = false;
    std::array<Sound, SOUND_EFFECT_COUNT> sounds_{};
    std::array<bool, SOUND_EFFECT_COUNT> sound_loaded_{};
    Music bgm_{};
    bool bgm_loaded_ = false;
    BgmState bgm_state_ = BgmState::Stopped;
    bool muted_ = false;

    void change_bgm(BgmState next);
};

}  // namespace stg
