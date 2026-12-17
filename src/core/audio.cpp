#include "core/audio.h"

#include <string>

#include "game/params.h"

namespace stg {
namespace {

// 素材の置き場所（tasks.md T25 の決定1・8）。実行ファイルの場所から開く（ADR 0006）
constexpr const char* SOUND_DIRECTORY = "assets/sounds/";
constexpr const char* BGM_FILE = "bgm.ogg";
constexpr const char* SE_EXTENSION = ".wav";

constexpr std::array<SoundEffect, SOUND_EFFECT_COUNT> ALL_SOUND_EFFECTS = {
    SoundEffect::EnemyDestroyed, SoundEffect::PlayerHit, SoundEffect::ItemTaken};

}  // namespace

void Audio::init(bool device_available) {
    device_ready_ = false;
    sound_loaded_.fill(false);
    bgm_loaded_ = false;
    bgm_state_ = BgmState::Stopped;
    muted_ = false;
    if (!device_available) {
        TraceLog(LOG_INFO, "AUDIO: No audio device (headless), logging only");
        return;
    }
    InitAudioDevice();
    if (!IsAudioDeviceReady()) {
        TraceLog(LOG_WARNING, "AUDIO: Failed to open the audio device, playing without sound");
        return;
    }
    device_ready_ = true;
    const std::string directory = std::string(GetApplicationDirectory()) + SOUND_DIRECTORY;
    for (const SoundEffect effect : ALL_SOUND_EFFECTS) {
        const std::string path = directory + sound_effect_name(effect) + SE_EXTENSION;
        const auto index = static_cast<std::size_t>(effect);
        sounds_[index] = LoadSound(path.c_str());
        sound_loaded_[index] = IsSoundValid(sounds_[index]);
        if (!sound_loaded_[index]) {
            TraceLog(LOG_WARNING, "AUDIO: Failed to load %s, playing without it", path.c_str());
        }
    }
    const std::string bgm_path = directory + BGM_FILE;
    bgm_ = LoadMusicStream(bgm_path.c_str());
    bgm_loaded_ = IsMusicValid(bgm_);
    if (!bgm_loaded_) {
        TraceLog(LOG_WARNING, "AUDIO: Failed to load %s, playing without it", bgm_path.c_str());
        return;
    }
    bgm_.looping = true;
    // UpdateMusicStream は、初めて呼ばれたときに作業用の領域を確保する（raylib 6.0 の raudio.c）。ゲーム中に確保しない
    // ように、音量 0 で1回回して、起動時に確保しておく（tasks.md T25 の決定6、ADR 0007）
    SetMusicVolume(bgm_, 0.0f);
    PlayMusicStream(bgm_);
    UpdateMusicStream(bgm_);
    StopMusicStream(bgm_);
}

void Audio::shutdown() {
    if (!device_ready_) {
        return;
    }
    for (std::size_t i = 0; i < SOUND_EFFECT_COUNT; ++i) {
        if (sound_loaded_[i]) {
            UnloadSound(sounds_[i]);
        }
    }
    if (bgm_loaded_) {
        UnloadMusicStream(bgm_);
    }
    CloseAudioDevice();
    device_ready_ = false;
}

void Audio::update(const SoundEffects& effects, BgmState bgm, bool muted, const AudioParams& params) {
    // 消音の間は、BGM も SE も聞こえない。BGM は裏で進め、解除するとその時点から聞こえる（決定3）
    if (muted != muted_) {
        muted_ = muted;
        TraceLog(LOG_INFO, "AUDIO: %s", muted_ ? "Muted" : "Unmuted");
        if (device_ready_) {
            SetMasterVolume(muted_ ? 0.0f : 1.0f);
        }
    }
    if (bgm != bgm_state_) {
        change_bgm(bgm);
    }
    // 音量は毎フレーム入れる（ホットリロードですぐ効く。決定4）
    if (device_ready_ && bgm_loaded_) {
        SetMusicVolume(bgm_, params.bgm_volume);
        if (bgm_state_ == BgmState::Playing) {
            UpdateMusicStream(bgm_);
        }
    }
    // 同じ SE は1フレームに1回。前の音が鳴っていたら、頭から鳴らし直す（決定2）
    for (const SoundEffect effect : ALL_SOUND_EFFECTS) {
        if (!effects.has(effect)) {
            continue;
        }
        TraceLog(LOG_INFO, "AUDIO: SE %s", sound_effect_name(effect));
        const auto index = static_cast<std::size_t>(effect);
        if (device_ready_ && sound_loaded_[index]) {
            SetSoundVolume(sounds_[index], params.se_volume);
            PlaySound(sounds_[index]);
        }
    }
}

void Audio::change_bgm(BgmState next) {
    const bool playable = device_ready_ && bgm_loaded_;
    switch (next) {
    case BgmState::Stopped:
        TraceLog(LOG_INFO, "AUDIO: BGM stop");
        if (playable) {
            StopMusicStream(bgm_);
        }
        break;
    case BgmState::Playing:
        // 止まっていたら頭から、一時停止していたら続きから鳴らす（決定2）
        if (bgm_state_ == BgmState::Stopped) {
            TraceLog(LOG_INFO, "AUDIO: BGM play");
            if (playable) {
                PlayMusicStream(bgm_);
            }
        } else {
            TraceLog(LOG_INFO, "AUDIO: BGM resume");
            if (playable) {
                ResumeMusicStream(bgm_);
            }
        }
        break;
    case BgmState::Paused:
        // 1フレームの中で、止まっていた BGM が鳴り始めてすぐ一時停止したときは、頭から鳴らしてから一時停止する
        if (bgm_state_ == BgmState::Stopped) {
            TraceLog(LOG_INFO, "AUDIO: BGM play");
            if (playable) {
                PlayMusicStream(bgm_);
            }
        }
        TraceLog(LOG_INFO, "AUDIO: BGM pause");
        if (playable) {
            PauseMusicStream(bgm_);
        }
        break;
    }
    bgm_state_ = next;
}

}  // namespace stg
