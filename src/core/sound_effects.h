#pragma once

#include <array>
#include <cstddef>

namespace stg {

// ゲームの中で起きた SE（tasks.md T25 の決定1）
enum class SoundEffect { EnemyDestroyed, PlayerHit, ItemTaken };

// SoundEffect の数（SoundEffects の配列の大きさ）
inline constexpr std::size_t SOUND_EFFECT_COUNT = 3;

// 1回の update()、または1フレームに起きた SE。同じ SE は何回起きても1つ（決定2）
struct SoundEffects {
    void add(SoundEffect effect);
    [[nodiscard]] bool has(SoundEffect effect) const;
    void merge(const SoundEffects& other);  // 複数の update() の分をまとめる
    void clear();

private:
    std::array<bool, SOUND_EFFECT_COUNT> flags_{};
};

// ログに出す SE の名前（"enemy_destroyed"、"player_hit"、"item_taken"）。assets/sounds/ のファイル名にも使う
[[nodiscard]] const char* sound_effect_name(SoundEffect effect);

}  // namespace stg
