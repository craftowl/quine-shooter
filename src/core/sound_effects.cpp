#include "core/sound_effects.h"

#include <cassert>

namespace stg {
namespace {

std::size_t index_of(SoundEffect effect) {
    const auto index = static_cast<std::size_t>(effect);
    assert(index < SOUND_EFFECT_COUNT);
    return index;
}

}  // namespace

void SoundEffects::add(SoundEffect effect) {
    flags_[index_of(effect)] = true;
}

bool SoundEffects::has(SoundEffect effect) const {
    return flags_[index_of(effect)];
}

void SoundEffects::merge(const SoundEffects& other) {
    for (std::size_t i = 0; i < SOUND_EFFECT_COUNT; ++i) {
        flags_[i] = flags_[i] || other.flags_[i];
    }
}

void SoundEffects::clear() {
    flags_.fill(false);
}

const char* sound_effect_name(SoundEffect effect) {
    switch (effect) {
    case SoundEffect::EnemyDestroyed:
        return "enemy_destroyed";
    case SoundEffect::PlayerHit:
        return "player_hit";
    case SoundEffect::ItemTaken:
        return "item_taken";
    }
    assert(false && "Unknown SoundEffect");
    return "unknown";
}

}  // namespace stg
