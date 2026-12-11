#include "game/item_pool.h"

#include <cassert>

#include "core/window.h"

namespace stg {
namespace {

// アイテムの文字と色（tasks.md T18 の決定11）。見た目の値なので、JSON には置かない
constexpr char ITEM_CHAR = 'P';
constexpr Color ITEM_COLOR = SKYBLUE;
// 中心の y がこれを超えたら消す。画面の下の端から文字の高さ1つ分（12px）下で、P が見えなくなってから消える（決定7）
constexpr float ITEM_REMOVE_Y = static_cast<float>(SCREEN_HEIGHT) + 12.0f;

}  // namespace

void ItemPool::init(const render::TextRenderer& text) {
    const Rectangle bounds = text.glyph_bounds(ITEM_CHAR);
    draw_offset_ = {bounds.x + bounds.width / 2.0f, bounds.y + bounds.height / 2.0f};
}

bool ItemPool::spawn(Vector2 position) {
    if (count_ == ITEM_CAPACITY) {
        return false;
    }
    items_[count_] = Item{position};
    ++count_;
    return true;
}

void ItemPool::update(float fall_speed, float dt) {
    std::size_t index = 0;
    while (index < count_) {
        Item& item = items_[index];
        item.position.y += fall_speed * dt;
        if (item.position.y > ITEM_REMOVE_Y) {
            // 移してきたアイテムはまだ動かしていないので、index を進めずに、次の回で動かす
            remove_at(index);
            continue;
        }
        ++index;
    }
}

int ItemPool::take_within(Vector2 center, float radius) {
    int taken = 0;
    std::size_t index = 0;
    while (index < count_) {
        const float dx = items_[index].position.x - center.x;
        const float dy = items_[index].position.y - center.y;
        if (dx * dx + dy * dy <= radius * radius) {
            remove_at(index);
            ++taken;
            continue;
        }
        ++index;
    }
    return taken;
}

void ItemPool::clear() {
    count_ = 0;
}

void ItemPool::draw(const render::TextRenderer& text) const {
    const char chars[] = {ITEM_CHAR, '\0'};
    for (std::size_t index = 0; index < count_; ++index) {
        const Vector2 position = items_[index].position;
        text.draw_text(chars, {position.x - draw_offset_.x, position.y - draw_offset_.y}, ITEM_COLOR);
    }
}

std::span<const Item> ItemPool::items() const {
    return std::span<const Item>(items_.data(), count_);
}

std::size_t ItemPool::count() const {
    return count_;
}

void ItemPool::remove_at(std::size_t index) {
    assert(index < count_);
    --count_;
    items_[index] = items_[count_];
}

}  // namespace stg
