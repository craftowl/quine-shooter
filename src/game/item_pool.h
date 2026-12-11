#pragma once

#include <array>
#include <cstddef>
#include <span>

#include "raylib.h"

#include "render/text_renderer.h"

namespace stg {

// アイテムのプールの容量（tasks.md T18 の決定10）
inline constexpr std::size_t ITEM_CAPACITY = 128;

// パワーアップアイテム P の1つ（tasks.md T18 の決定6・7）。落ちる速さは毎回 params から読むので持たない
struct Item {
    Vector2 position{};  // 中心（480×640 の座標）
};

// パワーアップアイテム P（tasks.md T18 の決定6〜8・10・11）。生きているアイテムを配列の前に詰めて持ち、消すときは、
// 消すアイテムの場所に末尾のアイテムを移して数を1減らす。確保はしない。Game のメンバーとして、静的な領域に置く（ADR 0007）
class ItemPool {
public:
    // 文字の大きさから、描く位置のずれを決める。起動時に1回だけ呼ぶ
    void init(const render::TextRenderer& text);
    // position に出す。満杯なら出さずに false を返す（満杯は起こりうるので、バグとして止めない。ADR 0006）
    [[nodiscard]] bool spawn(Vector2 position);
    // fall_speed（px/秒）で真下へ動かし、画面の下から出たもの（中心の y が 640 ＋ 12 を超えたもの）を消す（決定7）
    void update(float fall_speed, float dt);
    // 中心が center から radius 以内（縁を含む）のアイテムを消し、消した数を返す（決定8）
    [[nodiscard]] int take_within(Vector2 center, float radius);
    // すべて消す
    void clear();
    // アイテムの位置に、P の文字の中心を合わせて空色で描く（決定11）。text.begin() と text.end() の間で呼ぶ
    void draw(const render::TextRenderer& text) const;
    // 生きているアイテムだけ（配列の前から count() 個）。並びの順は、消すたびに変わる
    [[nodiscard]] std::span<const Item> items() const;
    [[nodiscard]] std::size_t count() const;
    [[nodiscard]] static constexpr std::size_t capacity() { return ITEM_CAPACITY; }

private:
    std::array<Item, ITEM_CAPACITY> items_{};
    std::size_t count_ = 0;
    Vector2 draw_offset_{};  // P の文字の中心を位置に合わせて描くときの、draw_text に渡す位置のずれ

    // index のアイテムを消す（末尾のアイテムをそこへ移す）
    void remove_at(std::size_t index);
};

}  // namespace stg
