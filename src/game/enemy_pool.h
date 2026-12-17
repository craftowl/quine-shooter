#pragma once

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <span>
#include <utility>

#include "raylib.h"

#include "enemies/enemy_text.h"
#include "game/params.h"
#include "game/wave_data.h"

namespace stg {

// 敵のプールの容量（tasks.md T16 の決定5）。ウェーブ定義の検査（T20 の決定7）でも使うので、ここに置く（T20 の決定10）。
// 雑魚は T21 で見直す。ボスは requirements.md で1体
inline constexpr std::size_t ZAKO_CAPACITY = 32;
inline constexpr std::size_t BOSS_CAPACITY = 1;

// 敵1体が持てるマスの数の上限（ボスの上限 60×24。ADR 0002）
inline constexpr std::size_t MAX_ENEMY_CELLS = 60 * 24;

// マスの大きさ（tasks.md T16 の決定6。ADR 0002 の 5.5 × 14px）。幅は、文字の送り幅（拡大率によって 4.8〜5.45px）より
// 少し広い定数にし、どの画面でも敵の大きさと当たり判定が同じになるようにする（ADR 0003）。
// 当たり判定の表示（src/debug/hitbox_view）でも使うので、ここに置く（T16b の着手前に決めたことの1）
inline constexpr float ENEMY_CELL_WIDTH = 5.5f;
inline constexpr float ENEMY_CELL_HEIGHT = 14.0f;

// 敵1体（tasks.md T16 の決定5）。雑魚とボスで同じ型を使う
struct Enemy {
    EnemyText text{};                                 // 体のテキスト（埋め込んだデータを指す）
    Vector2 position{};                               // マスクの左上の角（480×640 の座標）
    std::array<bool, MAX_ENEMY_CELLS> alive_cells{};  // 行 × 列数 ＋ 列 の番号で引く。'#' と '$' だけが初めに true
    int alive_cell_count = 0;                         // alive_cells の true の数
    int hp = 0;                                       // 残りの HP（T16b の着手前に決めたことの3）
    int max_hp = 0;                                   // 置いたときの HP（params の値を写す）
    EnemyScoreParams score{};  // 置いたときの点（params の値を写す。tasks.md T23 の決定8）
    bool entered = false;  // 体が一度でも画面と重なったか（tasks.md T20 の決定6。入ったあとで外に出たら消す）
    // 雑魚の種類と状態（tasks.md T21 の決定3、T21a の決定3）。ボスは kind と、boss_core の止まる位置（spawn_position）と
    // 入ってくる間の age_updates、displacement を使う（T22 の決定4、T22a の決定2）
    EnemyKind kind = EnemyKind::ZakoDummy;
    int age_updates = 0;         // 置いてから呼ばれた update() の回数（その回の動きを求めたあとで1増やす）
    Vector2 spawn_position{};    // 置いた位置（マスクの左上）
    int stop_age_updates = -1;   // 止まる y に着いたときの age_updates（雑魚C。着く前は −1）
    int updates_since_shot = 0;  // 体が画面と重なっている間に、置いてから、または撃ってから呼ばれた update() の回数
    Vector2 displacement{};      // その update() で動いた分（自機の弾の当たり判定で、通り道の始点に足す）
};

// 敵のプール（tasks.md T16 の決定5）。BulletPool と同じく、生きている敵を配列の前に詰めて持ち、
// 消すときは、消す敵の場所に末尾の敵を移して数を1減らす。動かし方は敵ごとに違うので、update は持たず、
// 使う側が enemies() を回して動かす。確保はしない。使う側のメンバーとして、静的な領域に置く（ADR 0007）
template <std::size_t Capacity>
class EnemyPool {
public:
    // 置く。満杯なら置かずに false を返す。text の列数 × 行数は MAX_ENEMY_CELLS 以下。hp は 1 以上
    [[nodiscard]] bool spawn(EnemyKind kind, const EnemyText& text, Vector2 position, int hp, EnemyScoreParams score) {
        assert(text.columns > 0 && text.rows > 0);
        assert(hp >= 1);
        const std::size_t cell_count = static_cast<std::size_t>(text.columns) * static_cast<std::size_t>(text.rows);
        assert(cell_count <= MAX_ENEMY_CELLS && text.mask.size() == cell_count && text.text.size() == cell_count);
        if (count_ == Capacity) {
            return false;
        }
        Enemy& enemy = enemies_[count_];
        enemy.text = text;
        enemy.position = position;
        enemy.alive_cells.fill(false);
        enemy.alive_cell_count = 0;
        for (std::size_t index = 0; index < cell_count; ++index) {
            const char cell = text.mask[index];
            if (cell == '#' || cell == '$') {
                enemy.alive_cells[index] = true;
                ++enemy.alive_cell_count;
            }
        }
        enemy.hp = hp;
        enemy.max_hp = hp;
        enemy.score = score;
        enemy.entered = false;
        enemy.kind = kind;
        enemy.age_updates = 0;
        enemy.spawn_position = position;
        enemy.stop_age_updates = -1;
        enemy.updates_since_shot = 0;
        enemy.displacement = Vector2{0.0f, 0.0f};
        ++count_;
        return true;
    }

    // 条件に当たる敵を消す。敵を前から1体ずつ一度だけ predicate に渡し、true が返った敵を消す
    // （末尾の敵をそこへ移し、移してきた敵も同じ回で渡す）
    template <typename Predicate>
    void remove_if(Predicate predicate) {
        std::size_t index = 0;
        while (index < count_) {
            if (!predicate(static_cast<const Enemy&>(enemies_[index]))) {
                ++index;
                continue;
            }
            // 末尾の敵をここへ移す。移してきた敵はまだ渡していないので、index を進めずに、次の回で渡す
            --count_;
            enemies_[index] = enemies_[count_];
        }
    }

    // すべて消す
    void clear() { count_ = 0; }

    // 生きている敵だけ（配列の前から count() 個）。並びの順は、消すたびに変わる。
    // 書き換えられる形は、動かすときと文字を壊すときに使う
    [[nodiscard]] std::span<Enemy> enemies() { return std::span<Enemy>(enemies_.data(), count_); }
    [[nodiscard]] std::span<const Enemy> enemies() const { return std::span<const Enemy>(enemies_.data(), count_); }

    [[nodiscard]] std::size_t count() const { return count_; }

    [[nodiscard]] static constexpr std::size_t capacity() { return Capacity; }

private:
    std::array<Enemy, Capacity> enemies_{};
    std::size_t count_ = 0;
};

// 弾の通り道が最初に通る生きているマス（T16b の着手前に決めたことの1）
struct CellHit {
    float t = 0.0f;        // 通り道のどこで当たったか（from が 0、to が 1）。いちばん手前の敵を選ぶのに使う
    std::size_t cell = 0;  // 行 × 列数 ＋ 列
};

// 弾の通り道（from から to への線分。t は 0 から 1 で、両端を含む）が、手前から順に最初に通る生きているマスを探す
// （tasks.md T16 の決定9）。マスは左と上の端を含み、右と下の端を含まない（行の間の 2px は上の行のマスに含む）。
// まず体の四角形と重なる範囲を求め、重なったときだけ格子をたどる。斜めの通り道がマスの角をちょうど通るときは、
// 角だけが触れるマスに当たることも、飛ばすこともある（体の中で縦と横の線を同時に越えれば飛ばし、体の辺の上で角を
// 通って入るときや、計算の誤差で片方の線を先に越えたときは当たりうる）。どちらになっても、当たるのは角を共有する隣の
// マスか斜め向かいのマスで、すり抜けはしない（飛ばしたときも斜め向かいのマスを調べ続ける）。float の計算では角を
// ちょうど通ることはほとんど起きず、決まりを守らせるには許容の値が要るので、決まりは作らない（tasks.md T18 の決定3）。
// 敵の動いた分は、呼ぶ側が from に足して渡す
[[nodiscard]] inline std::optional<CellHit> find_first_hit_cell(const Enemy& enemy, Vector2 from, Vector2 to) {
    const EnemyText& body = enemy.text;
    assert(body.columns > 0 && body.rows > 0);
    // マスの格子の座標（1マスが 1 × 1、体の左上が (0, 0)）に直す
    const float start_x = (from.x - enemy.position.x) / ENEMY_CELL_WIDTH;
    const float start_y = (from.y - enemy.position.y) / ENEMY_CELL_HEIGHT;
    const float delta_x = (to.x - from.x) / ENEMY_CELL_WIDTH;
    const float delta_y = (to.y - from.y) / ENEMY_CELL_HEIGHT;

    // 通り道の1つの軸を、[0, size] に収まる t の範囲に切り詰める。範囲がなくなれば false。
    // 動かない軸は、マスの左と上の端を含み、右と下の端を含まない（半開区間）
    float t_enter = 0.0f;
    float t_exit = 1.0f;
    const auto clip_cell_axis = [&t_enter, &t_exit](float start, float delta, float size) {
        if (delta == 0.0f) {
            return start >= 0.0f && start < size;
        }
        float t_low = (0.0f - start) / delta;
        float t_high = (size - start) / delta;
        if (t_low > t_high) {
            std::swap(t_low, t_high);
        }
        t_enter = std::max(t_enter, t_low);
        t_exit = std::min(t_exit, t_high);
        return t_enter <= t_exit;
    };
    if (!clip_cell_axis(start_x, delta_x, static_cast<float>(body.columns)) ||
        !clip_cell_axis(start_y, delta_y, static_cast<float>(body.rows))) {
        return std::nullopt;
    }

    // 通り道の終わり。境目を越えるかどうかは、t ではなく、終わりの座標と線の座標を比べて決める
    // （t どうしを比べると、ちょうど線の上で終わる通り道を、計算の誤差で見分けられないため）
    const float end_x = (to.x - enemy.position.x) / ENEMY_CELL_WIDTH;
    const float end_y = (to.y - enemy.position.y) / ENEMY_CELL_HEIGHT;
    // 右と下の端は体に含まない。右（下）から入ってくる通り道が、右（下）の端の上か外で終わるなら、体に入らない
    if ((delta_x < 0.0f && end_x >= static_cast<float>(body.columns)) ||
        (delta_y < 0.0f && end_y >= static_cast<float>(body.rows))) {
        return std::nullopt;
    }

    // 入ったところのマス。右と下の端の上は体の外なので、そこから外へ向かう（または止まっている）なら当たらない
    int column = static_cast<int>(std::floor(start_x + delta_x * t_enter));
    int row = static_cast<int>(std::floor(start_y + delta_y * t_enter));
    if (column >= body.columns) {
        if (delta_x >= 0.0f) {
            return std::nullopt;
        }
        column = body.columns - 1;
    }
    if (row >= body.rows) {
        if (delta_y >= 0.0f) {
            return std::nullopt;
        }
        row = body.rows - 1;
    }
    // 切り詰めの計算の誤差で、わずかに負になることがある
    column = std::max(column, 0);
    row = std::max(row, 0);

    constexpr float NEVER = std::numeric_limits<float>::infinity();
    const int step_x = delta_x > 0.0f ? 1 : (delta_x < 0.0f ? -1 : 0);
    const int step_y = delta_y > 0.0f ? 1 : (delta_y < 0.0f ? -1 : 0);
    // 次の縦の線（横の線）を越える t と、1マス進むのにかかる t。どちらの線を先に越えるかを決めるのに使う
    const float t_step_x = step_x != 0 ? 1.0f / std::fabs(delta_x) : NEVER;
    const float t_step_y = step_y != 0 ? 1.0f / std::fabs(delta_y) : NEVER;
    float t_next_x = step_x > 0 ? (static_cast<float>(column + 1) - start_x) / delta_x
                     : step_x < 0 ? (static_cast<float>(column) - start_x) / delta_x
                                  : NEVER;
    float t_next_y = step_y > 0 ? (static_cast<float>(row + 1) - start_y) / delta_y
                     : step_y < 0 ? (static_cast<float>(row) - start_y) / delta_y
                                  : NEVER;

    float t = t_enter;
    while (true) {
        const std::size_t cell =
            static_cast<std::size_t>(row) * static_cast<std::size_t>(body.columns) + static_cast<std::size_t>(column);
        if (enemy.alive_cells[cell]) {
            return CellHit{t, cell};
        }
        // 通り道が次の線を越えるか。正の向きは、線の上で終わっても次のマスに入る（線は次のマスに含む）。
        // 負の向きは、線の上で終わるなら今のマスのまま（線は今のマスに含む）
        const bool can_cross_x = step_x > 0   ? end_x >= static_cast<float>(column + 1)
                                 : step_x < 0 ? end_x < static_cast<float>(column)
                                              : false;
        const bool can_cross_y = step_y > 0   ? end_y >= static_cast<float>(row + 1)
                                 : step_y < 0 ? end_y < static_cast<float>(row)
                                              : false;
        if (!can_cross_x && !can_cross_y) {
            return std::nullopt;
        }
        // 両方の線を越えるなら、t の小さい方を先に越える。同じなら角を通るので、両方を一度に越える
        const bool cross_x = can_cross_x && (!can_cross_y || t_next_x <= t_next_y);
        const bool cross_y = can_cross_y && (!can_cross_x || t_next_y <= t_next_x);
        const float t_next = cross_x ? t_next_x : t_next_y;
        if (cross_x) {
            column += step_x;
            t_next_x += t_step_x;
        }
        if (cross_y) {
            row += step_y;
            t_next_y += t_step_y;
        }
        if (column < 0 || column >= body.columns || row < 0 || row >= body.rows) {
            return std::nullopt;
        }
        // 誤差で入ったところより手前にならないようにする
        t = std::max(t, std::min(t_next, 1.0f));
    }
}

}  // namespace stg
