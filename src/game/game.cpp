#include "game/game.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>
#include <optional>
#include <string_view>

#include "core/window.h"
#include "enemies/zako_dummy.h"
#include "game/collision.h"

namespace stg {
namespace {

// 自機と当たり判定を描く文字（tasks.md T09 の仮の文字）。当たり判定の点は、自機の文字の中心に重ねる
constexpr char PLAYER_CHAR = 'A';
constexpr char HITBOX_CHAR = '.';
constexpr Color HITBOX_COLOR = RED;  // 自機の文字に重ねても見えるように、色を変える
// 自機の弾の文字と色（tasks.md T14 の決定9）。動かしてみて見えにくければ変える
constexpr char PLAYER_BULLET_CHAR = '|';
constexpr Color PLAYER_BULLET_COLOR = RAYWHITE;
// 弾を撃つ位置の、自機の中心からのずれ（自機の文字の上端のあたり）と、弾の中心がこの外に出たら消す範囲
// （画面を左右に 1px ずつ、上下に 5px ずつ広げる。弾の文字が画面から消えるまで残す）。tasks.md T16c の決めたことの2。
// 起動時に文字の大きさから測ると拡大率で少し変わり、画面によって当たる文字が変わるので、定数にする（ADR 0003）
constexpr float SHOT_SPAWN_OFFSET_Y = -3.5f;
constexpr Rectangle PLAYER_BULLET_ALIVE_AREA = {-1.0f, -5.0f, static_cast<float>(SCREEN_WIDTH) + 2.0f,
                                                static_cast<float>(SCREEN_HEIGHT) + 10.0f};

// 敵弾の文字と色（tasks.md T17 の決定9）と、弾の中心がこの外に出たら消す範囲（画面を上下左右に 8px ずつ広げる。決定8）
constexpr char ENEMY_BULLET_CHAR = '*';
constexpr Color ENEMY_BULLET_COLOR = PINK;
constexpr Rectangle ENEMY_BULLET_ALIVE_AREA = {-8.0f, -8.0f, static_cast<float>(SCREEN_WIDTH) + 16.0f,
                                               static_cast<float>(SCREEN_HEIGHT) + 16.0f};
// 無敵の間、自機の文字を何回の update() ごとに出したり消したりするか（決定7。約 7.5 回/秒）
constexpr int BLINK_UPDATES = 4;

// 敵の色（tasks.md T16 の決定7）。マスの大きさ（決定6）は enemy_pool.h
constexpr Color ENEMY_BODY_COLOR = GREEN;
constexpr Color ENEMY_WEAK_POINT_COLOR = YELLOW;  // 弱点の $（ADR 0002 のルール4）
// 仮の出し方（決定3）。T20 のウェーブ定義で置き換える
constexpr std::string_view ZAKO_ID = "zako_dummy";
constexpr std::string_view BOSS_ID = "boss_dummy";
constexpr Vector2 BOSS_SPAWN_POSITION = {24.0f, 24.0f};  // マスクの左上
constexpr float ZAKO_SPAWN_Y = 360.0f;                   // マスクの左上。x は横に等しい間隔で並べる
static_assert(ZAKO_SPAWN_COUNT == 3, "ENEMY: のログは3体の位置を出す");

// 文字の点や線の中心を position に合わせて描くときの、draw_text に渡す位置のずれ
Vector2 glyph_center_offset(const render::TextRenderer& text, char character) {
    const Rectangle bounds = text.glyph_bounds(character);
    return {bounds.x + bounds.width / 2.0f, bounds.y + bounds.height / 2.0f};
}

// 自機の文字が画面に収まるように、当たり判定の中心が動ける範囲を決める（tasks.md T09）
Rectangle compute_player_movable_area(const render::TextRenderer& text) {
    const Rectangle bounds = text.glyph_bounds(PLAYER_CHAR);
    const float half_width = bounds.width / 2.0f;
    const float half_height = bounds.height / 2.0f;
    const Rectangle area = {half_width, half_height, static_cast<float>(SCREEN_WIDTH) - bounds.width,
                            static_cast<float>(SCREEN_HEIGHT) - bounds.height};
    TraceLog(LOG_INFO, "PLAYER: Glyph %.2f x %.2f, movable area x %.2f-%.2f, y %.2f-%.2f", static_cast<double>(bounds.width),
             static_cast<double>(bounds.height), static_cast<double>(area.x), static_cast<double>(area.x + area.width),
             static_cast<double>(area.y), static_cast<double>(area.y + area.height));
    return area;
}

// 埋め込んだ敵の体のテキスト。埋め込みはビルドのときに quine_pack が作るので、ないのはバグ（ADR 0006）
EnemyText find_embedded_enemy(std::string_view id) {
    const std::optional<EnemyText> text = find_enemy_text(id);
    assert(text.has_value());
    return *text;
}

// 敵の体（マスク全体の四角形）が、画面の外に完全に出たか（決定4）。4辺のどれから出ても true
bool is_enemy_off_screen(const Enemy& enemy) {
    const float width = static_cast<float>(enemy.text.columns) * ENEMY_CELL_WIDTH;
    const float height = static_cast<float>(enemy.text.rows) * ENEMY_CELL_HEIGHT;
    return enemy.position.x + width <= 0.0f || enemy.position.y + height <= 0.0f ||
           enemy.position.x >= static_cast<float>(SCREEN_WIDTH) || enemy.position.y >= static_cast<float>(SCREEN_HEIGHT);
}

// HP が 0 になったか、文字がすべて壊れたか（決定11）。倒れた敵は、そのフレームのあとの弾の当たる相手から外し、
// すべての弾を調べたあとでまとめて消す（決定9）
bool is_enemy_defeated(const Enemy& enemy) {
    return enemy.hp <= 0 || enemy.alive_cell_count <= 0;
}

// character の点や線の中心が center に来るように描く
void draw_char_centered(const render::TextRenderer& text, char character, Vector2 center, Color color) {
    const char chars[] = {character, '\0'};
    const Vector2 offset = glyph_center_offset(text, character);
    text.draw_text(chars, {center.x - offset.x, center.y - offset.y}, color);
}

}  // namespace

int seconds_to_updates(float seconds, float dt) {
    // seconds は params.json の範囲（0 より大きく 10 以下）。dt が 1/60 なら、回数は 600 を超えない
    assert(seconds > 0.0f && seconds <= 10.0f && dt > 0.0f);
    const long updates = std::lround(seconds / dt);
    return updates < 1 ? 1 : static_cast<int>(updates);
}

void Game::init(const render::TextRenderer& text) {
    player_movable_area_ = compute_player_movable_area(text);

    // 自機の弾（tasks.md T14）。撃つ位置と消す範囲は定数（T16c）。文字の大きさは描く位置のずれにだけ使う
    bullet_draw_offset_ = glyph_center_offset(text, PLAYER_BULLET_CHAR);
    const Rectangle& alive = PLAYER_BULLET_ALIVE_AREA;
    TraceLog(LOG_INFO, "SHOT: Spawn offset y %.2f, alive area x %.2f-%.2f, y %.2f-%.2f",
             static_cast<double>(SHOT_SPAWN_OFFSET_Y), static_cast<double>(alive.x),
             static_cast<double>(alive.x + alive.width), static_cast<double>(alive.y),
             static_cast<double>(alive.y + alive.height));

    // 敵（tasks.md T16a）。位置はマスクの左上（決定6）
    zako_text_ = find_embedded_enemy(ZAKO_ID);
    boss_text_ = find_embedded_enemy(BOSS_ID);
    // 雑魚は、画面の幅から雑魚の幅 × 数を引いた残りを、数 ＋ 1 に等しく分けた間隔で並べる（決定3）
    const float zako_width = static_cast<float>(zako_text_.columns) * ENEMY_CELL_WIDTH;
    const float gap = (static_cast<float>(SCREEN_WIDTH) - zako_width * static_cast<float>(ZAKO_SPAWN_COUNT)) /
                      static_cast<float>(ZAKO_SPAWN_COUNT + 1);
    // 仮の配置の前提（雑魚が横に並んで画面に収まる）。マスの幅 5.5px では、雑魚のマスクが 30 列以上になると崩れる。
    // 雑魚のマスクの上限は 24 列（ADR 0002）なので、上限の中なら収まる（T20 で配置ごと置き換える）
    assert(gap >= 0.0f);
    for (std::size_t index = 0; index < ZAKO_SPAWN_COUNT; ++index) {
        zako_spawn_positions_[index] = {gap + static_cast<float>(index) * (zako_width + gap), ZAKO_SPAWN_Y};
    }
    const std::array<Vector2, ZAKO_SPAWN_COUNT>& zako = zako_spawn_positions_;
    TraceLog(LOG_INFO, "ENEMY: Cell %.2f x %.2f, boss at (%.2f, %.2f), zako at (%.2f, %.2f), (%.2f, %.2f), (%.2f, %.2f)",
             static_cast<double>(ENEMY_CELL_WIDTH), static_cast<double>(ENEMY_CELL_HEIGHT),
             static_cast<double>(BOSS_SPAWN_POSITION.x), static_cast<double>(BOSS_SPAWN_POSITION.y),
             static_cast<double>(zako[0].x), static_cast<double>(zako[0].y), static_cast<double>(zako[1].x),
             static_cast<double>(zako[1].y), static_cast<double>(zako[2].x), static_cast<double>(zako[2].y));

    // 敵弾（tasks.md T17）
    enemy_bullet_draw_offset_ = glyph_center_offset(text, ENEMY_BULLET_CHAR);
}

void Game::reset(const Params& params) {
    place_player_at_start(params);
    // 残機と無敵（tasks.md T17 の決定6・7）。始めたときは無敵にしない
    lives_ = params.player.lives;
    game_over_ = false;
    invincible_updates_ = 0;
    player_hitbox_radius_ = params.player.hitbox_radius;

    player_bullets_.clear();
    // 最初の update() で撃つように、撃つ回数に達した状態にしておく（T14 の決定8、T19 の決定6）
    updates_since_shot_ = std::numeric_limits<int>::max();

    zakos_.clear();
    bosses_.clear();
    spawn_zakos(params.enemies.zako_dummy.hp);
    spawn_boss(params.enemies.boss_dummy.hp);
    enemy_bullets_.clear();
    TraceLog(LOG_INFO, "GAME: Reset, lives %d", lives_);
}

bool Game::is_game_over() const {
    return game_over_;
}

void Game::continue_play(const Params& params, float dt) {
    assert(game_over_);
    lives_ = params.player.lives;
    game_over_ = false;
    TraceLog(LOG_INFO, "GAME: Continue, lives reset to %d", lives_);
    respawn_player(params, dt);
}

void Game::place_player_at_start(const Params& params) {
    // 開始位置が動ける範囲の外でも（画面の端など）、最初のフレームから範囲の中に描くように収めておく
    const Rectangle& area = player_movable_area_;
    const Vector2 start = params.player.start_position;
    player_ = Player{{std::clamp(start.x, area.x, area.x + area.width), std::clamp(start.y, area.y, area.y + area.height)}};
}

void Game::spawn_zakos(int hp) {
    for (const Vector2 position : zako_spawn_positions_) {
        // T16 では容量に届かないので、満杯はバグとして止める（決定14。T20 で見直す）
        [[maybe_unused]] const bool spawned = zakos_.spawn(zako_text_, position, hp);
        assert(spawned);
    }
}

void Game::spawn_boss(int hp) {
    [[maybe_unused]] const bool spawned = bosses_.spawn(boss_text_, BOSS_SPAWN_POSITION, hp);
    assert(spawned);
    // 置いてから間隔がたってから撃つ（tasks.md T17 の決定2）
    updates_since_boss_shot_ = 0;
}

const char* Game::hit_name(PlayerHit hit) {
    switch (hit) {
    case PlayerHit::Bullet:
        return "bullet";
    case PlayerHit::Body:
        return "body";
    case PlayerHit::None:
        break;
    }
    assert(false && "PlayerHit::None has no name");
    return "none";
}

Game::PlayerHit Game::find_player_hit(Vector2 player_displacement, float dt) const {
    // 敵弾は、自機から見た通り道（前の位置に自機の動いた分を足した点から、今の位置まで）で調べる（決定4）
    for (const Bullet& bullet : enemy_bullets_.bullets()) {
        const Vector2 from = {bullet.position.x - bullet.velocity.x * dt + player_displacement.x,
                              bullet.position.y - bullet.velocity.y * dt + player_displacement.y};
        if (segment_hits_circle(from, bullet.position, player_.position, player_hitbox_radius_)) {
            return PlayerHit::Bullet;
        }
    }
    // 敵の体は、動いたあとの位置だけで調べる。倒れた敵は、この前に消してある（決定5）
    for (const Enemy& zako : zakos_.enemies()) {
        if (circle_hits_enemy(zako, player_.position, player_hitbox_radius_)) {
            return PlayerHit::Body;
        }
    }
    for (const Enemy& boss : bosses_.enemies()) {
        if (circle_hits_enemy(boss, player_.position, player_hitbox_radius_)) {
            return PlayerHit::Body;
        }
    }
    return PlayerHit::None;
}

void Game::defeat_player(PlayerHit hit, const Params& params, float dt) {
    assert(hit != PlayerHit::None);
    const char* name = hit_name(hit);
    if (lives_ == 0) {
        // ゲームオーバー（T19 の決定6）。当たった瞬間のまま止め、残機を戻すことと復活は continue_play で行う
        game_over_ = true;
        TraceLog(LOG_INFO, "GAME: Game over (hit by %s)", name);
        return;
    }
    --lives_;
    TraceLog(LOG_INFO, "GAME: Player hit by %s, lives %d", name, lives_);
    respawn_player(params, dt);
}

void Game::respawn_player(const Params& params, float dt) {
    // 敵弾をすべて消し、開始位置から復活して無敵にする。敵、自機の弾、撃つ間隔はそのまま（T17 の決定6）
    enemy_bullets_.clear();
    place_player_at_start(params);
    invincible_updates_ = seconds_to_updates(params.player.invincible_time, dt);
}

void Game::shoot_from_bosses(const Params& params, float dt) {
    if (bosses_.count() == 0) {
        return;
    }
    ++updates_since_boss_shot_;
    if (updates_since_boss_shot_ < seconds_to_updates(params.enemies.boss_dummy.shot_interval, dt)) {
        return;
    }
    updates_since_boss_shot_ = 0;
    const float speed = params.enemies.boss_dummy.bullet_speed;
    for (const Enemy& boss : bosses_.enemies()) {
        // マスクの下端の中央から、撃つ瞬間の自機の位置へ向けて撃つ。同じ位置なら真下（決定2）
        const Vector2 origin = {boss.position.x + static_cast<float>(boss.text.columns) * ENEMY_CELL_WIDTH / 2.0f,
                                boss.position.y + static_cast<float>(boss.text.rows) * ENEMY_CELL_HEIGHT};
        const float dx = player_.position.x - origin.x;
        const float dy = player_.position.y - origin.y;
        const float distance = std::sqrt(dx * dx + dy * dy);
        const Vector2 velocity =
            distance > 0.0f ? Vector2{dx / distance * speed, dy / distance * speed} : Vector2{0.0f, speed};
        // 満杯なら撃たない（決定8）。撃てなかった回数を数えるのは、デバッグ機能のあるビルドだけ
        [[maybe_unused]] const bool spawned = enemy_bullets_.spawn(origin, velocity);
#ifdef DEBUG
        if (!spawned) {
            ++enemy_bullets_dropped_;
        }
#endif
    }
}

bool Game::break_enemy_cell_hit_by(const Bullet& bullet, Vector2 zako_displacement, float dt) {
    // 前の位置は、今の位置から「速度 × dt」を引いて求める（決定9。弾に前の位置を持たせない）
    const Vector2 from = {bullet.position.x - bullet.velocity.x * dt, bullet.position.y - bullet.velocity.y * dt};
    Enemy* nearest = nullptr;
    CellHit nearest_hit{};
    // すべての敵のうち t がいちばん小さい敵に当てる。雑魚を先に調べ、ボスは t が小さいときだけ選ぶので、
    // 同じなら雑魚に当たる（T16b の着手前に決めたことの1）
    for (Enemy& zako : zakos_.enemies()) {
        if (is_enemy_defeated(zako)) {
            continue;
        }
        const Vector2 zako_from = {from.x + zako_displacement.x, from.y + zako_displacement.y};
        const std::optional<CellHit> hit = find_first_hit_cell(zako, zako_from, bullet.position);
        if (hit.has_value() && (nearest == nullptr || hit->t < nearest_hit.t)) {
            nearest = &zako;
            nearest_hit = *hit;
        }
    }
    for (Enemy& boss : bosses_.enemies()) {
        if (is_enemy_defeated(boss)) {
            continue;
        }
        // ボスは動かないので、敵の動いた分は足さない
        const std::optional<CellHit> hit = find_first_hit_cell(boss, from, bullet.position);
        if (hit.has_value() && (nearest == nullptr || hit->t < nearest_hit.t)) {
            nearest = &boss;
            nearest_hit = *hit;
        }
    }
    if (nearest == nullptr) {
        return false;
    }
    // 文字を壊し、HP を1減らす（$ も同じ。決定11）
    assert(nearest->alive_cells[nearest_hit.cell]);
    nearest->alive_cells[nearest_hit.cell] = false;
    --nearest->alive_cell_count;
    --nearest->hp;
    return true;
}

void Game::update(const InputState& input, const Params& params, float dt) {
    assert(!game_over_);
    const Vector2 player_before = player_.position;
    update_player(player_, input, params.player, player_movable_area_, dt);
    const Vector2 player_displacement = {player_.position.x - player_before.x, player_.position.y - player_before.y};
    player_hitbox_radius_ = params.player.hitbox_radius;

    // 敵を動かす（tasks.md T16 の決定4）。雑魚の速度は毎回求めるので、ホットリロードで速さを変えるとすぐ変わる。
    // ボスは動かない
    const Vector2 zako_velocity = zako_dummy_velocity(params.enemies.zako_dummy.speed);
    for (Enemy& zako : zakos_.enemies()) {
        zako.position.x += zako_velocity.x * dt;
        zako.position.y += zako_velocity.y * dt;
    }
    zakos_.remove_if([](const Enemy& zako) { return is_enemy_off_screen(zako); });

    // 飛んでいる弾を先に動かし、撃った弾は撃った位置に描かれるようにする
    player_bullets_.update(dt, PLAYER_BULLET_ALIVE_AREA);

    // 当たり判定（決定9）。動いたあとの位置どうしで調べ、当たった弾を消す。倒れた敵は、すべての弾を調べたあとで消す
    const Vector2 zako_displacement = {zako_velocity.x * dt, zako_velocity.y * dt};
    player_bullets_.remove_if(
        [this, zako_displacement, dt](const Bullet& bullet) { return break_enemy_cell_hit_by(bullet, zako_displacement, dt); });
    zakos_.remove_if([](const Enemy& zako) { return is_enemy_defeated(zako); });
    bosses_.remove_if([](const Enemy& boss) { return is_enemy_defeated(boss); });

    // 自機の当たり判定（tasks.md T17 の決定5）。敵弾は動かすだけにし、画面の外に出た弾は判定のあとで消す
    // （画面の端の近くの自機を、速い弾が1フレームで抜けても当たるように）。無敵の間は調べない
    enemy_bullets_.move(dt);
    if (invincible_updates_ > 0) {
        --invincible_updates_;
    } else if (const PlayerHit hit = find_player_hit(player_displacement, dt); hit != PlayerHit::None) {
        defeat_player(hit, params, dt);
        // ゲームオーバーなら、この update() の残り（敵弾を消す、置き直す、撃つ）を飛ばし、当たった瞬間のまま止める
        // （T19 の決定6）
        if (game_over_) {
            return;
        }
    }
    enemy_bullets_.remove_if([](const Bullet& bullet) {
        return !BulletPool<ENEMY_BULLET_CAPACITY>::is_inside(bullet.position, ENEMY_BULLET_ALIVE_AREA);
    });

    // いなくなったら、同じ update() の中ですぐ置き直す（決定3）。HP は置くときの params の値（決定11）
    if (zakos_.count() == 0) {
        spawn_zakos(params.enemies.zako_dummy.hp);
    }
    if (bosses_.count() == 0) {
        spawn_boss(params.enemies.boss_dummy.hp);
    }
    // 撃つ回数は毎回求める。ホットリロードで interval が変わっても、次の判定から反映される（決定7）
    if (updates_since_shot_ >= seconds_to_updates(params.shot.interval, dt)) {
        const Vector2 position = {player_.position.x, player_.position.y + SHOT_SPAWN_OFFSET_Y};
        // 満杯なら撃たない（決定5）。撃てなかった回数を数えるのは、デバッグ機能のあるビルドだけ
        [[maybe_unused]] const bool spawned = player_bullets_.spawn(position, {0.0f, -params.shot.bullet_speed});
#ifdef DEBUG
        if (!spawned) {
            ++player_bullets_dropped_;
        }
#endif
        updates_since_shot_ = 0;
    }
    ++updates_since_shot_;
    shoot_from_bosses(params, dt);
}

void Game::draw(const render::TextRenderer& text) const {
    // 後に描いたものが上に重なる。ボス → 雑魚 → 自機の弾 → 敵弾 → 自機の順（tasks.md T16 の決定8、T17 の決定9）
    for (const Enemy& boss : bosses_.enemies()) {
        draw_enemy(text, boss);
    }
    for (const Enemy& zako : zakos_.enemies()) {
        draw_enemy(text, zako);
    }

    const char bullet_chars[] = {PLAYER_BULLET_CHAR, '\0'};
    for (const Bullet& bullet : player_bullets_.bullets()) {
        text.draw_text(bullet_chars, {bullet.position.x - bullet_draw_offset_.x, bullet.position.y - bullet_draw_offset_.y},
                       PLAYER_BULLET_COLOR);
    }

    const char enemy_bullet_chars[] = {ENEMY_BULLET_CHAR, '\0'};
    for (const Bullet& bullet : enemy_bullets_.bullets()) {
        text.draw_text(enemy_bullet_chars,
                       {bullet.position.x - enemy_bullet_draw_offset_.x, bullet.position.y - enemy_bullet_draw_offset_.y},
                       ENEMY_BULLET_COLOR);
    }

    // 無敵の間は、自機の文字を BLINK_UPDATES 回ごとに出したり消したりする。当たり判定の点は常に描く（T17 の決定7）
    const bool hidden = invincible_updates_ > 0 && (invincible_updates_ / BLINK_UPDATES) % 2 == 1;
    if (!hidden) {
        draw_char_centered(text, PLAYER_CHAR, player_.position, RAYWHITE);
    }
    draw_char_centered(text, HITBOX_CHAR, player_.position, HITBOX_COLOR);
}

void Game::draw_enemy(const render::TextRenderer& text, const Enemy& enemy) const {
    // 壊れていない '#' と '$' のマスの文字を、マスの左上に1文字ずつ描く（決定6・7）。マスの幅は文字の送り幅より
    // 少し広いので、文字列としてまとめて描かず、マスの格子に合わせる。空白は描かない
    const EnemyText& body = enemy.text;
    char chars[] = {'\0', '\0'};
    for (int row = 0; row < body.rows; ++row) {
        for (int column = 0; column < body.columns; ++column) {
            const std::size_t index = static_cast<std::size_t>(row) * static_cast<std::size_t>(body.columns) +
                                      static_cast<std::size_t>(column);
            if (!enemy.alive_cells[index] || body.text[index] == ' ') {
                continue;
            }
            chars[0] = body.text[index];
            const Color color = body.mask[index] == '$' ? ENEMY_WEAK_POINT_COLOR : ENEMY_BODY_COLOR;
            text.draw_text(chars,
                           {enemy.position.x + static_cast<float>(column) * ENEMY_CELL_WIDTH,
                            enemy.position.y + static_cast<float>(row) * ENEMY_CELL_HEIGHT},
                           color);
        }
    }
}

#ifdef DEBUG
debug::ObjectCounts Game::object_counts() const {
    return {.player_bullets = player_bullets_.count(),
            .player_bullet_capacity = player_bullets_.capacity(),
            .player_bullets_dropped = player_bullets_dropped_,
            .zako = zakos_.count(),
            .zako_capacity = zakos_.capacity(),
            .boss = bosses_.count(),
            .boss_capacity = bosses_.capacity(),
            .boss_hp = bosses_.count() > 0 ? bosses_.enemies()[0].hp : 0,
            .boss_max_hp = bosses_.count() > 0 ? bosses_.enemies()[0].max_hp : 0,
            .enemy_bullets = enemy_bullets_.count(),
            .enemy_bullet_capacity = enemy_bullets_.capacity(),
            .enemy_bullets_dropped = enemy_bullets_dropped_,
            .lives = lives_};
}

debug::HitboxView Game::hitbox_view() const {
    return {.zakos = zakos_.enemies(),
            .bosses = bosses_.enemies(),
            .player_bullets = player_bullets_.bullets(),
            .enemy_bullets = enemy_bullets_.bullets(),
            .player_position = player_.position,
            .player_hitbox_radius = player_hitbox_radius_};
}
#endif

}  // namespace stg
