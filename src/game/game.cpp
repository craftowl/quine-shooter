#include "game/game.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <optional>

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
// 弾の中心がこの外に出たら消す範囲（画面を左右に 1px ずつ、上下に 5px ずつ広げる。弾の文字が画面から消えるまで残す）。
// tasks.md T16c の決めたことの2。撃つ位置のずれ（SHOT_SPAWN_OFFSET_Y）は player_shot.h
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

// 敵の体（マスク全体の四角形）が、画面の外に完全に出たか（決定4）。4辺のどれから出ても true。
// false なら、体が画面と少しでも重なっている（T20 の決定6 の「入った」）
bool is_enemy_off_screen(const Enemy& enemy) {
    const float width = static_cast<float>(enemy.text.columns) * ENEMY_CELL_WIDTH;
    const float height = static_cast<float>(enemy.text.rows) * ENEMY_CELL_HEIGHT;
    return enemy.position.x + width <= 0.0f || enemy.position.y + height <= 0.0f ||
           enemy.position.x >= static_cast<float>(SCREEN_WIDTH) || enemy.position.y >= static_cast<float>(SCREEN_HEIGHT);
}

// 消す敵か（tasks.md T20 の決定6）。画面に入ったあとで外に完全に出たか、入らないまま置ける範囲の外に出たか
bool should_remove_off_screen(const Enemy& enemy) {
    if (enemy.entered) {
        return is_enemy_off_screen(enemy);
    }
    return enemy.position.x < SPAWN_MIN_X || enemy.position.x > SPAWN_MAX_X || enemy.position.y < SPAWN_MIN_Y ||
           enemy.position.y > SPAWN_MAX_Y;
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
    // seconds は params.json の範囲（0 より大きく 60 以下。tasks.md T20 の決定3）。dt が 1/60 なら、回数は 3600 を超えない
    assert(seconds > 0.0f && seconds <= 60.0f && dt > 0.0f);
    const long updates = std::lround(seconds / dt);
    return updates < 1 ? 1 : static_cast<int>(updates);
}

void Game::init(const render::TextRenderer& text, const WaveData& waves) {
    player_movable_area_ = compute_player_movable_area(text);

    // 自機の弾（tasks.md T14）。撃つ位置と消す範囲は定数（T16c）。文字の大きさは描く位置のずれにだけ使う
    bullet_draw_offset_ = glyph_center_offset(text, PLAYER_BULLET_CHAR);
    const Rectangle& alive = PLAYER_BULLET_ALIVE_AREA;
    TraceLog(LOG_INFO, "SHOT: Spawn offset y %.2f, alive area x %.2f-%.2f, y %.2f-%.2f",
             static_cast<double>(SHOT_SPAWN_OFFSET_Y), static_cast<double>(alive.x),
             static_cast<double>(alive.x + alive.width), static_cast<double>(alive.y),
             static_cast<double>(alive.y + alive.height));

    // 敵（tasks.md T16a）。置くのはステージの進行（T20 の決定10）
    TraceLog(LOG_INFO, "ENEMY: Cell %.2f x %.2f", static_cast<double>(ENEMY_CELL_WIDTH),
             static_cast<double>(ENEMY_CELL_HEIGHT));
    progress_.init(waves);

    // 敵弾（tasks.md T17）
    enemy_bullet_draw_offset_ = glyph_center_offset(text, ENEMY_BULLET_CHAR);
    // アイテム（tasks.md T18 の決定11）
    items_.init(text);
}

void Game::reset(const Params& params) {
    place_player_at_start(params);
    // 残機と無敵（tasks.md T17 の決定6・7）。始めたときは無敵にしない
    lives_ = params.player.lives;
    game_over_ = false;
    invincible_updates_ = 0;
    player_hitbox_radius_ = params.player.hitbox_radius;

    player_bullets_.clear();
    // 段階を 1 に戻し、最初の update() で撃つようにする（T14 の決定8、T19 の決定6、T18 の決定5）
    shot_.reset();

    zakos_.clear();
    bosses_.clear();
    enemy_bullets_.clear();
    updates_since_boss_shot_ = 0;
    // アイテムは START のときだけ消す（tasks.md T18 の決定7）
    items_.clear();
    item_pickup_radius_ = params.item.pickup_radius;
    TraceLog(LOG_INFO, "GAME: Reset, lives %d", lives_);
    progress_.reset();
}

bool Game::is_game_over() const {
    return game_over_;
}

bool Game::is_cleared() const {
    return progress_.is_finished();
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
    // ゲームオーバーになるときも、ショットの段階を1つ下げる（tasks.md T18 の決定5）
    shot_.lower_stage();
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
    // ボスがいない間は 0 のままにし、置いてから間隔がたってから撃つ（tasks.md T17 の決定2、T20 の決定10）
    if (bosses_.count() == 0) {
        updates_since_boss_shot_ = 0;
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
    // 壊したのが '$' なら、そのマスの中心にアイテムを出す。倒した一撃でも出す（tasks.md T18 の決定6）
    if (nearest->text.mask[nearest_hit.cell] == '$') {
        const std::size_t columns = static_cast<std::size_t>(nearest->text.columns);
        const Vector2 center = {
            nearest->position.x + (static_cast<float>(nearest_hit.cell % columns) + 0.5f) * ENEMY_CELL_WIDTH,
            nearest->position.y + (static_cast<float>(nearest_hit.cell / columns) + 0.5f) * ENEMY_CELL_HEIGHT};
        // 満杯なら出さない（決定10）。出せなかった数を数えるのは、デバッグ機能のあるビルドだけ
        [[maybe_unused]] const bool spawned = items_.spawn(center);
#ifdef DEBUG
        if (!spawned) {
            ++items_dropped_;
        }
#endif
    }
    return true;
}

void Game::update(const InputState& input, const Params& params, float dt) {
    assert(!game_over_);
    // ホットリロードで段階の数が減ったら、今の段階を新しい上限まで下げる（tasks.md T18 の決定2）
    shot_.clamp_stage(params.shot);
    const Vector2 player_before = player_.position;
    update_player(player_, input, params.player, player_movable_area_, dt);
    const Vector2 player_displacement = {player_.position.x - player_before.x, player_.position.y - player_before.y};
    player_hitbox_radius_ = params.player.hitbox_radius;

    // 敵を動かす（tasks.md T16 の決定4）。雑魚の速度は毎回求めるので、ホットリロードで速さを変えるとすぐ変わる。
    // ボスは動かない
    const Vector2 zako_velocity = zako_dummy_velocity(params.enemies.zako_dummy.speed);
    // 画面の外から出す敵は、一度画面に入るまで消さない（T20 の決定6）
    for (Enemy& zako : zakos_.enemies()) {
        zako.position.x += zako_velocity.x * dt;
        zako.position.y += zako_velocity.y * dt;
        if (!zako.entered && !is_enemy_off_screen(zako)) {
            zako.entered = true;
        }
    }
    zakos_.remove_if([](const Enemy& zako) { return should_remove_off_screen(zako); });

    // アイテムを動かし、画面の下から出たものを消す。このあとの当たり判定で出たアイテムは、この回は動かさない
    // （tasks.md T18 の決定6・8）。落ちる速さは毎回 params から読むので、ホットリロードですぐ変わる（決定7）
    items_.update(params.item.fall_speed, dt);
    item_pickup_radius_ = params.item.pickup_radius;

    // 飛んでいる弾を先に動かし、撃った弾は撃った位置に描かれるようにする。画面の外に出た弾は、当たり判定のあとで消す
    // （1回で画面の外に出た弾が、画面の上の端の近くの文字をすり抜けないように。T20 の決定8）
    player_bullets_.move(dt);

    // 当たり判定（決定9）。動いたあとの位置どうしで調べ、当たった弾を消す。倒れた敵は、すべての弾を調べたあとで消す
    const Vector2 zako_displacement = {zako_velocity.x * dt, zako_velocity.y * dt};
    player_bullets_.remove_if(
        [this, zako_displacement, dt](const Bullet& bullet) { return break_enemy_cell_hit_by(bullet, zako_displacement, dt); });
    player_bullets_.remove_if([](const Bullet& bullet) {
        return !BulletPool<PLAYER_BULLET_CAPACITY>::is_inside(bullet.position, PLAYER_BULLET_ALIVE_AREA);
    });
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

    // ステージの進行（T20 の決定3〜5）。ウェーブを出すこと、区切りとクリアで敵と敵弾を消すことは、自機の当たり判定の
    // あとに行う（決定5）
    progress_.update(params, dt, zakos_, bosses_, enemy_bullets_);
    // アイテムを取る（tasks.md T18 の決定5・8）。撃つより前に取るので、取ったこの回に撃つ弾から新しい段階の並びになる。
    // やられて開始位置に戻ったときは、戻った位置で取る。無敵の間も取れる。上限なら段階は変えない（点は T23）
    const int taken = items_.take_within(player_.position, params.item.pickup_radius);
    for (int i = 0; i < taken; ++i) {
        [[maybe_unused]] const bool raised = shot_.raise_stage(params.shot);
    }
    // 自機が今の段階の並びで撃つ（tasks.md T18 の決定4）
    shot_.update(params.shot, player_.position, dt, player_bullets_);
    shoot_from_bosses(params, dt);
}

void Game::draw(const render::TextRenderer& text, bool show_progress_text) const {
    // 後に描いたものが上に重なる。ボス → 雑魚 → アイテム → 自機の弾 → 敵弾 → 自機の順（tasks.md T16 の決定8、T17 の決定9、
    // T18 の決定11）
    for (const Enemy& boss : bosses_.enemies()) {
        draw_enemy(text, boss);
    }
    for (const Enemy& zako : zakos_.enemies()) {
        draw_enemy(text, zako);
    }
    items_.draw(text);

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

    // 「STAGE n」と「ALL CLEAR」は、ゲームのいちばん上に描く（tasks.md T20 の決定4）。ポーズの画面では描かない
    if (show_progress_text) {
        progress_.draw(text);
    }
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
debug::ObjectCounts Game::object_counts(const Params& params) const {
    debug::ObjectCounts counts{.player_bullets = player_bullets_.count(),
                               .player_bullet_capacity = player_bullets_.capacity(),
                               .player_bullets_dropped = shot_.dropped(),
                               .shot_stage = static_cast<std::size_t>(shot_.stage()) + 1,
                               .shot_stage_count = params.shot.stage_count,
                               .zako = zakos_.count(),
                               .zako_capacity = zakos_.capacity(),
                               .boss = bosses_.count(),
                               .boss_capacity = bosses_.capacity(),
                               .boss_hp = bosses_.count() > 0 ? bosses_.enemies()[0].hp : 0,
                               .boss_max_hp = bosses_.count() > 0 ? bosses_.enemies()[0].max_hp : 0,
                               .enemy_bullets = enemy_bullets_.count(),
                               .enemy_bullet_capacity = enemy_bullets_.capacity(),
                               .enemy_bullets_dropped = enemy_bullets_dropped_,
                               .items = items_.count(),
                               .item_capacity = items_.capacity(),
                               .items_dropped = items_dropped_,
                               .lives = lives_};
    // ステージの進行（tasks.md T20 の決定11）
    progress_.fill_counts(counts);
    return counts;
}

debug::HitboxView Game::hitbox_view() const {
    return {.zakos = zakos_.enemies(),
            .bosses = bosses_.enemies(),
            .player_bullets = player_bullets_.bullets(),
            .enemy_bullets = enemy_bullets_.bullets(),
            .player_position = player_.position,
            .player_hitbox_radius = player_hitbox_radius_,
            .items = items_.items(),
            .item_pickup_radius = item_pickup_radius_};
}

void Game::set_shot_stage_for_debug(int stage) {
    shot_.set_stage_for_debug(stage);
}
#endif

}  // namespace stg
