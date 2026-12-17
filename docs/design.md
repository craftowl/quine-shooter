# 設計（design.md）

> 状態: 骨子（2026-09-22）。雛形の作成に必要な部分だけを決めてある。「未決」の項目は実装が進んだ週に決める。2026-09-23 に、AGENT.md の見直しに合わせて §2〜§5 を更新した。同日、文書の見直し（ADR 0002 の更新など）に合わせて §4 と §5 を更新した。2026-09-24 に、ゲームの規則（requirements.md §1）に合わせて、§5 に調整値の一覧を足した。同日、§2 のコード例に `SetExitKey(KEY_NULL)` を足した（raylib 6.0 では、何もしないと Esc で `WindowShouldClose()` が真になり、requirements.md §1 の「Esc ではゲームを終了しない」に反するため）。また、§5 の当たり判定を決める時期を「敵弾を作るとき」から「自機の弾と敵の文字の判定を作るとき」に変えた（当たり判定が最初に要るのは、敵弾より先に作る自機の弾と敵の文字の判定のため）。同じく、§5 の押した瞬間の入力の扱いを決める時期を「入力の処理を作るとき」から「押した瞬間の入力を最初に使うとき（シーン遷移）」に変えた（最初に作る入力の処理は自機の移動で、押し続けている間しか使わないため）。T01 の実装のあと、§2 のコード例の関数を、グローバルな `static` 関数から名前空間 `stg` の中の無名名前空間に移した（AGENT.md の「すべてのコードを名前空間 `stg` に入れる」に合わせるため）。T02 で、§3 に `cmake/check_sources.cmake` を足した。T05 の前に、§5 のウィンドウの大きさの決め方と Web 版でファイルを開く基準を決め（人が決めた）、§3 に `assets/README.md` を足した。2026-09-25 に、§5 の高 DPI の試行にかける時間の上限を決めた（人が決めた）。2026-10-02 に、§1 の1フレームの流れを、フレームの最初に読んだ入力を `update()` に渡す形に直した（T09。人が採用した）。同日、§5 の Windows 版をビルドするコンパイラを MSVC に決めた（T10。人が決めた）。同日、§5 の調整値の JSON の形、ホットリロードの方式、失敗したときの知らせ方を決め、params.json のキーの表を足した（T12。人が決めた）。2026-10-03 に、§4 の quine_pack を何で書くかと、動かすタイミング、埋め込みの形、マスクの扱いを決めた（T15。人が決めた）。同日、§5 にボスの Quine の行を足した（T15q。人が決めた）。2026-10-05 に、§4 にボスの扱いを足し、§5 のボスの Quine を決定にした（ADR 0009。人が決めた）。2026-11-24 に、§5 の当たり判定の通り道を、敵から見た弾の動きで求める形に直した（T16b。人が決めた）。2026-12-08 に、§1 にフレームの時間の丸めを足した（T16c。人が決めた）。同日、§5 の当たり判定に自機と敵弾・敵の体の判定を、描画の分離に敵弾を、params.json のキーの表に自機の残機・無敵の時間・当たり判定の大きさとボスの撃ち方を足した（T17。人が決めた）。2026-12-10 に、§5 のシーン管理と押した瞬間の入力の扱いを決定にした（T19。人が決めた）。同日、params.json のキーの表に `progress` の3つのキーを足した（T20。人が決めた）。

## 1. ゲームループ

更新は 1/60 秒の固定間隔、描画は毎フレーム。詳細は [ADR 0003](decisions/0003-game-loop.md)。

1フレームの流れ:

1. 入力を読む（`read_input()` が `InputState` を返す）
2. 溜まった時間の分だけ `update(input, FIXED_DT)` を回す。どの回にも、1 で読んだ同じ入力を渡す。フレームの時間が 1/60 秒から ±1 ms の中なら、ちょうど 1/60 秒とみなしてから溜める（ADR 0003。T16c）
3. `render()` で描く

## 2. プラットフォームの切り替え

デスクトップと Web ではメインループの形が違う。この差は `main.cpp` の先頭にある1つの `#if` に閉じ込める（[ADR 0004](decisions/0004-platforms.md)、AGENT.md）。

```cpp
// main.cpp（main() のほかは、名前空間 stg に入れる。AGENT.md）
namespace stg {
namespace {
void frame();   // 1フレーム分の処理（上の 1〜3）
}
}

// プラットフォームの違いは、このブロックの中だけに書く
#if defined(PLATFORM_WEB)
#include <emscripten/emscripten.h>
namespace stg {
namespace {
void run_main_loop() { emscripten_set_main_loop(frame, 0, 1); }
}
}
#else
namespace stg {
namespace {
void run_main_loop() {
    SetTargetFPS(60);
    while (!WindowShouldClose()) frame();
}
}
}
#endif

int main() {
    // ウィンドウの大きさは起動時に決めて固定する（ADR 0008）
    InitWindow(window_width, window_height, "...");
    // Esc で終了しない（requirements.md §1）。InitWindow の中で終了キーが Esc に戻されるので、InitWindow の後に呼ぶ
    SetExitKey(KEY_NULL);
    stg::run_main_loop();
    CloseWindow();
}
```

## 3. ディレクトリ構成

```
2DShooting/
  CMakeLists.txt
  README.md
  cmake/
    check_sources.cmake   # ソースの検査（AGENT.md の「検査」）。ビルドのたびに実行する
  .gitignore
  .github/workflows/      # Windows 版と Web 版のビルド、Web 版の公開（GitHub Pages）
  docs/
    AGENT.md              # プロジェクト原則
    requirements.md       # 何を作るか
    design.md             # このファイル
    tasks.md              # 実装タスク
    decisions/            # ADR
    verification/         # 受け入れ基準の検証ログ
  src/
    main.cpp              # 起動とメインループ
    core/                 # 時間、入力、固定ステップ
    render/               # 文字の描画
    game/                 # シーン、自機、弾、当たり判定
    enemies/              # 敵の挙動（QUINE マーカーで囲む）
    debug/                # デバッグ機能（Debug と RelWithDebInfo のみ）
  data/
    params.json           # 調整値
    waves/                # ウェーブ定義
    masks/                # 敵の形のマスク（*.txt）
  quines/                 # ボスの体のテキストにする、生成した本物の Quine（<敵ID>.cpp。ADR 0009）
  assets/
    README.md             # 素材の出典とライセンスの一覧
    fonts/                # JetBrains Mono と OFL.txt
    sounds/
  tools/
    quine_pack/           # ビルド時に QUINE 範囲を切り出して検査し、マスクに流し込むツール（CMake スクリプト）と、そのテスト。ボスの Quine のファイルの検査は boss_quine.cmake
    quine_gen/            # ボスの Quine をマスクから生成するツール（C++、ゲームとは別の CMake プロジェクト）と、CI と手元で Quine を確かめる check_quine.cmake
  web/
    shell.html            # Web 版の HTML テンプレート
```

## 4. Quine の敵の生成（ビルド時）

1. `src/enemies/` の `.h` と `.cpp`（サブディレクトリを含む）から `QUINE-BEGIN` と `QUINE-END` の行にはさまれた範囲を切り出す（マーカーの行は含めない）。同じ敵 ID の範囲が2つあれば、ビルドエラーにする
2. 範囲の中を検査する。ASCII 以外の文字、制御文字（タブ、CR、LF のほか）、コメント、文字列と文字のリテラル、`\`、認めていない数値や大文字の名前があれば、ビルドエラーにする。敵のソースとマスクの先頭の BOM も、ビルドエラーにする
3. `data/masks/<敵ID>.txt` を検査する。範囲とマスクが1対1で対応しているか、使える文字、行の長さ、`#` の数、大きさの上限（雑魚かボスかは敵 ID で決まる）のどれかに違反があれば、ビルドエラーにする
4. 空白・タブ・改行をすべて取り除く（2026-10-05 に変えた。ADR 0002 のルール3）
5. マスクの `#` に詰める。コードが短ければ、すき間を入れずに先頭から繰り返す
6. 結果をビルドディレクトリに生成する `.cpp` に書き、実行ファイルに埋め込む

ルールの詳細は [ADR 0002](decisions/0002-quine-enemy-text.md)。

ボス（`boss_` で始まる ID の敵）は、上の 1・2・4・5 を使わない。2 のうちマスクの先頭の BOM の検査と、3 のうち範囲とマスクの対応を除く検査（使える文字、行の長さ、`#` の数、大きさの上限）は、ボスにも行う。体のテキストは、前もって生成して `quines/<敵ID>.cpp` に置いた本物の Quine（C++）から取る。quine_pack は、ボスのマスクと Quine のファイルが1対1で対応し、Quine のファイルがマスクの形と1文字もずれていないこと（`.` は空白、`$` は `$`、`#` は空白と `$` のほかの表示できる ASCII、改行は LF だけで最後の行にもある）を確かめ、そのまま埋め込む（T15c1）。`boss_` で始まる ID の QUINE 範囲と、`quines/` の `boss_` で始まらない `.cpp` は、ビルドエラーにする。生成ツールは C++ で書き、ゲームのビルドとは別の小さな CMake プロジェクト（`tools/quine_gen/`）としてデスクトップでだけ作り、開発者が動かす。CI は、生成し直して同じになることと、コンパイル・実行・比較で自分を出力することを確かめる（[ADR 0009](decisions/0009-boss-quine.md)。生成ツールと CI は T15c2 で作った）。

決定（2026-10-03）：`tools/quine_pack/quine_pack.cmake`（CMake スクリプト）で書き、入力（`src/enemies/` のソースと `data/masks/` のマスク。T15c1 から `quines/` のボスの Quine も）が変わったときだけ動かす。C++ で書くと、Web 版のビルド（emcmake）では em++ でコンパイルされるので、ビルドの途中でそのままでは実行できない。CMake スクリプトなら、この問題は起きず、依存も増えない。`src/enemies/` の外の QUINE マーカーは、`cmake/check_sources.cmake` が止める。埋め込みの型と関数の形、テストのしかたは [tasks.md](tasks.md) の T15。

マスクは実行時には読まない。直したらビルドし直す（ホットリロードでは変わらない）。`data/` ごと配布物に入るのは許す。

## 5. 未決の設計

「決める時期」の列に書いた時期に決める。

| 項目 | 決める時期 | 候補 |
| --- | --- | --- |
| ウィンドウの大きさの決め方（デスクトップと Web。[ADR 0008](decisions/0008-screen-scaling.md)） | 決定（2026-09-24）：画面（デスクトップはモニターの幅と高さの 90%、Web はブラウザの表示領域）に収まる最大の大きさ。拡大率は 0.25 刻みで切り下げ、最小 1.0。詳しくは [tasks.md](tasks.md) の T05 | — |
| 高 DPI の試行にかける時間の上限（[ADR 0008](decisions/0008-screen-scaling.md)） | 決定（2026-09-25）：半日（AI の実装と人の確認を合わせて 4 時間）。詳しくは [tasks.md](tasks.md) の T06 | — |
| Web 版でファイルを開く基準（[ADR 0006](decisions/0006-error-handling.md) の「実行ファイルの場所を基準に開く」が、Web では成り立たない） | 決定（2026-09-24）：`GetApplicationDirectory()` の結果をそのまま使う（Web では `"/"` を返す）。ADR 0006 §6 と AGENT.md に書いた | — |
| 書式（インデントなど） | 決定（2026-09-24）：AI が決めて完了報告に書く。clang-format は入れない | — |
| 押した瞬間の入力の扱い（`update()` が0回や2回呼ばれるフレーム） | 決定（2026-12-10）：`update()` ごとに、押しているかどうかの変化から判定する。`InputState` は押しているかどうかだけを持ち、`SceneManager` が前の `update()` の入力を覚えて、「今は押していて、前は押していなかった」を押した瞬間とする。キーリピートはしない。押してから離すまでに `update()` が1回もないと見落とすが、まれなので認める。詳しくは [tasks.md](tasks.md) の T19 | — |
| ボスの体のテキストを本物の Quine にするか（[ADR 0002](decisions/0002-quine-enemy-text.md) の考え方の見直し。雑魚は今の方式のまま） | 決定（2026-10-05）：本物の Quine（C++）にする。前もって生成して置き、生成ツールは C++、形は1つ、CI では `-Wno-misleading-indentation` を足してゲームと同じ警告の設定でコンパイルする（gcc で出る `-Wparentheses` は、生成ツールの出力部の書き換えで消す。T15c の着手前に決めた）。詳しくは [ADR 0009](decisions/0009-boss-quine.md) と [tasks.md](tasks.md) の T15q、T15c の着手前に決めたこと | — |
| Windows 版をビルドするコンパイラ（[ADR 0004](decisions/0004-platforms.md)。例外と警告の設定に関係する。決めたら、コンパイラの最低バージョンを [ADR 0001](decisions/0001-tech-stack.md) に書く） | 決定（2026-10-02）：MSVC（Visual Studio 2026 以上）。ジェネレータは Visual Studio。詳しくは [tasks.md](tasks.md) の T10 | — |
| シーン管理 | 決定（2026-12-10）：列挙型（`SceneId`）と switch。`SceneManager`（`src/game/scene_manager.h`）が `Game` とメニューの選択を持ち、`main.cpp` の静的な変数に置く（確保しない。[ADR 0007](decisions/0007-dynamic-allocation.md)）。ポーズとゲームオーバーでは `Game::update` を呼ばず、止まったゲームの上にメニューを重ねる。詳しくは [tasks.md](tasks.md) の T19 | — |
| エンティティ管理 | 決定（2026-11-19）：種類ごとのプール。種類ごとに固定長の配列を持ち、生きているものを前に詰めて並べる（消すときは末尾を移す）。弾は自機と敵で共通の型で、容量は型のパラメーター。プールは `Game` のメンバーに置き、確保しない（[ADR 0007](decisions/0007-dynamic-allocation.md)）。敵のプールの並べ方は、敵を作るタスクで決める。詳しくは [tasks.md](tasks.md) の T14 の着手前に決めたこと | — |
| 当たり判定 | 決定（2026-11-20）：自機の弾と敵の文字は、円と円を使わず、マスの格子で引く（弾は点として扱い、前の位置から今の位置までの通り道のマスを手前から順にたどる。前の位置には、そのフレームに敵が動いた分を足し、敵から見た弾の動きで調べる）。空間分割はしない。自機の当たり判定は円で、敵弾は点として扱い、自機から見た敵弾の通り道（前の位置に、そのフレームに自機が動いた分を足す）と円で調べる。自機と敵の体は、円と壊れていないマスの四角が重なるかを、動いたあとの位置で調べる（2026-12-08。T17）。詳しくは [tasks.md](tasks.md) の T16 の着手前に決めたことと T17 | — |
| 描画の分離 | 決定（2026-11-20）：描画コマンドのキューは作らず、`Game::draw` から、ものごとに描く（描く関数は `const`）。描く順は、ボス → 雑魚 → 自機の弾 → 敵弾 → 自機（敵弾は T17 で足した）。詳しくは [tasks.md](tasks.md) の T16 の着手前に決めたことと T17 | — |
| `Draw*` を呼んでよいディレクトリ（検査に加える） | 決定（2026-11-20）：`src/render/`、`src/debug/`、`src/main.cpp` だけ。`cmake/check_sources.cmake` の検査に足す（T16a）。詳しくは [tasks.md](tasks.md) の T16 の着手前に決めたこと | — |
| 調整値の JSON の形（乱数のシードの置き場所を含む）とホットリロードの方式 | 決定（2026-10-02）：種類ごとの入れ子、キーは snake_case、座標は `{"x", "y"}`、単位と範囲は下の表。シードは `random.seed`。ホットリロードは 0.5 秒ごとに中身を読み、前と違えば読み直す（Debug と RelWithDebInfo のみ。Web 版はしない）。詳しくは [tasks.md](tasks.md) の T12 | — |
| ホットリロードに失敗したときの知らせ方 | 決定（2026-10-02）：前の値を使い続け、ログとデバッグ表示に出す。詳しくは [tasks.md](tasks.md) の T12 | — |

### 調整値の JSON に置く値

[requirements.md](requirements.md) §1「ゲームの流れと規則」で、JSON に書くと決めた値。ファイルの分け方やキーの名前は、上の表の「調整値の JSON の形」で決める。

- 自機：残機の数、復活したあとの無敵の時間、当たり判定の大きさ、通常と低速の速さ、開始位置（復活の位置と同じ。T12 で足した）
- ショット：段階の数、各段階の弾の並び
- アイテム：落ちる速さ、取れる範囲の大きさ、段階が上限のときに取ったときの点
- 進行：ウェーブの制限時間、「STAGE n」と「ALL CLEAR」の表示時間
- 敵ごと：HP、文字を1つ壊したときの点、倒したときの点、挙動の値（移動や弾の速さなど。[ADR 0002](decisions/0002-quine-enemy-text.md) のルール5）
- ボス：攻撃が変わる HP の割合
- そのほか：音量、乱数のシード（AGENT.md）

ウェーブの中身（どの敵がどこに出るか）は、調整値ではなくウェーブ定義（`data/waves/`）に書く。

### params.json のキー

`data/params.json` の形の決まり（2026-10-02 に決めた。[tasks.md](tasks.md) の T12）。

- 上の一覧の分け方で入れ子にする（`player`、`shot`、`item`、`progress`、`enemies`、`audio`、`random`）。一覧の「ボス」は、ほかの敵と同じく `enemies.<ボスの ID>` に置く（敵はすべて ID で引くため。[tasks.md](tasks.md) の T22 の決定10）。一覧の「そのほか」は、音量を `audio`、乱数のシードを `random` に分ける。キーは snake_case
- 座標は `{"x": …, "y": …}`（480×640 の座標）
- 値は、使うタスクで足す。足すときは、この表に単位と範囲を書く。表にあるキーは、すべて必須
- 乱数のシードは `random.seed` に置く（T12 で置き場所だけ決めた）。キーと表の行は T13 で足す
- キーがない、型が違う、範囲の外のどれかなら、読み込みの失敗にする。知らないキーは、ログに警告を出すだけにする

| キー | 型 | 単位 | 範囲 | 足したタスク |
| --- | --- | --- | --- | --- |
| `player.normal_speed` | 数 | px/秒（480×640 の座標） | 0 より大きく 4800 以下 | T12 |
| `player.slow_speed` | 数 | px/秒（Shift を押している間） | 0 より大きく 4800 以下 | T12 |
| `player.start_position` | 座標 | 480×640 の座標（当たり判定の中心。復活の位置も同じ） | x は 0〜480、y は 0〜640（端を含む） | T12 |
| `player.lives` | 整数 | 残機の最初の数（0 で当たるとゲームオーバー。ホットリロードで変えると、次にゲームオーバーで戻すときから変わる。小数は失敗） | 0 以上 99 以下 | T17 |
| `player.invincible_time` | 数 | 秒（復活したあとの無敵の時間。中では `update()` の回数に丸める。ホットリロードで変えると、次に復活したときから変わる） | 0 より大きく 10 以下 | T17 |
| `player.hitbox_radius` | 数 | px（自機の当たり判定の円の半径） | 0 より大きく 32 以下 | T17 |
| `shot.interval` | 数 | 秒（撃ってから次に撃つまで。中では、`update()` の `dt` で割っていちばん近い整数に丸めた回数（最小 1）ごとに撃つ） | 0 より大きく 1 以下 | T14 |
| `shot.bullet_speed` | 数 | px/秒（自機の弾の速さ。どの段階の弾も同じ速さで、向きは `shot.stages` の `angle` で決める） | 0 より大きく 4800 以下 | T14 |
| `shot.stages` | 配列 | ショットの段階ごとの弾の並び（段階の数は配列の長さ。1つ目が段階1）。各段階は `bullets`（1回に撃つ弾の並び。並びの順に撃つ）を持ち、各弾は `offset_x`（px。自機の中心からの横のずれ。右が正）と `angle`（度。真上が 0、右が正）を持つ。ホットリロードで段階の数を減らし、今の段階が上限を超えたら、次の `update()` の最初で上限まで下げる | 段階は 1〜8 個、`bullets` は段階ごとに 1〜16 個、`offset_x` は −32〜32、`angle` は −60〜60（どれも端を含む） | T18a |
| `enemies.zako_dummy.speed` | 数 | px/秒（仮の雑魚 `zako_dummy` の速さ。下向き。T21 からは、テスト用の台本のウェーブ定義からだけ使う。tasks.md の T21 の決定5） | 0 より大きく 4800 以下 | T16a |
| `enemies.zako_dummy.hp` | 整数 | 置いたときの HP（仮の雑魚 `zako_dummy`。文字に当たるたびに1減る。ホットリロードで変えると、これから置く雑魚から変わる。小数は失敗） | 1 以上 10000 以下 | T16b |
| `enemies.zako_straight.speed` | 数 | px/秒（雑魚A `zako_straight` の速さ。下向き。ホットリロードで変えると、流れている雑魚A の速さも次の `update()` から変わる） | 0 より大きく 150 以下（揺れを含めた雑魚の速さの合計の目安。tasks.md の T21 の決定2） | T21a |
| `enemies.zako_straight.hp` | 整数 | 置いたときの HP（雑魚A。ホットリロードで変えると、これから置く雑魚A から変わる。小数は失敗） | 1 以上 10000 以下 | T21a |
| `enemies.zako_straight.shot_interval` | 数 | 秒（雑魚A が、体が画面と重なってから、または撃ってから、次に真下へ撃つまで。中では `update()` の回数に丸める） | 0 より大きく 10 以下 | T21a |
| `enemies.zako_straight.bullet_speed` | 数 | px/秒（雑魚A が真下へ撃つ弾の速さ） | 0 より大きく 4800 以下 | T21a |
| `enemies.zako_sway.speed` | 数 | px/秒（雑魚B `zako_sway` が下へ進む速さ。ホットリロードで変えると、流れている雑魚B の速さも次の `update()` から変わる） | 0 より大きく 150 以下。さらに、下のキーをまたぐ検査 | T21b |
| `enemies.zako_sway.hp` | 整数 | 置いたときの HP（雑魚B。ホットリロードで変えると、これから置く雑魚B から変わる。小数は失敗） | 1 以上 10000 以下 | T21b |
| `enemies.zako_sway.sway_amplitude` | 数 | px（雑魚B が、置いた x を中心に左右へ揺れる振れ幅。置いた瞬間から右へ揺れ始める。0 なら揺れない。ホットリロードで変えると、次の `update()` で新しい揺れの位置へ一度に跳ぶ） | 0 以上 200 以下。さらに、下のキーをまたぐ検査 | T21b |
| `enemies.zako_sway.sway_period` | 数 | 秒（雑魚B の揺れの周期。ホットリロードで変えると、次の `update()` で新しい揺れの位置へ一度に跳ぶ） | 0.5 以上 60 以下（下限がないと、振れ幅が 0 のときに、とても小さい周期で揺れの位置の式が NaN になる）。さらに、下のキーをまたぐ検査 | T21b |
| （`enemies.zako_sway` のキーをまたぐ検査） | — | 揺れの横の速さの最大と下へ進む速さの合計（`speed ＋ sway_amplitude × 2π ÷ sway_period`。JSON から読んだ値のまま double で計算する）。超えたら読み込みの失敗（ホットリロードなら前の値を使い続ける） | 150 以下（揺れを含めた雑魚の速さの合計の目安。tasks.md の T21 の決定2、T21b の決定3） | T21b |
| `enemies.zako_sway.shot_interval` | 数 | 秒（雑魚B が、体が画面と重なってから、または撃ってから、次に自機を狙って撃つまで。中では `update()` の回数に丸める） | 0 より大きく 10 以下 | T21b |
| `enemies.zako_sway.bullet_speed` | 数 | px/秒（雑魚B が自機を狙って撃つ弾の速さ） | 0 より大きく 4800 以下 | T21b |
| `enemies.zako_turret.speed` | 数 | px/秒（雑魚C `zako_turret` が下へ進む速さ。止まる前も、止まったあとに抜けるときも同じ。ホットリロードで変えると、動いている雑魚C の速さも次の `update()` から変わる） | 0 より大きく 150 以下 | T21b |
| `enemies.zako_turret.hp` | 整数 | 置いたときの HP（雑魚C。ホットリロードで変えると、これから置く雑魚C から変わる。小数は失敗） | 1 以上 10000 以下 | T21b |
| `enemies.zako_turret.stop_y` | 数 | px（雑魚C が止まる位置。体の上端の y。この y に着いた `update()` で位置をそろえて止まる。この y より下に置いた雑魚C は、置いた次の `update()` でその場に止まる。ホットリロードで変えると、まだ止まっていない雑魚C だけに効き、今の y より上に変えると次の `update()` でその場に止まる） | 0 以上 320 以下（画面の上半分） | T21b |
| `enemies.zako_turret.volley_count` | 整数 | 雑魚C が止まっている間に扇を撃つ回数。止まる時間は「回数 × `shot_interval` の回数」。ホットリロードで変えると、止まっている雑魚C も次の `update()` から新しい止まる時間で抜けるかを決める。抜け始めた雑魚C も、新しい止まる時間が止まってからの回数より長くなれば、その場でまた止まって撃つ（デバッグ機能のあるビルドでだけ起きるので認める）。小数は失敗 | 1 以上 10 以下 | T21b |
| `enemies.zako_turret.shot_interval` | 数 | 秒（雑魚C が扇を撃つ間隔。止まった `update()` で1回目を撃つ。中では `update()` の回数に丸める。ホットリロードで変えたときは `volley_count` と同じ。撃つタイミングもずれる） | 0 より大きく 10 以下 | T21b |
| `enemies.zako_turret.spread_angle` | 数 | 度（雑魚C の扇の、隣り合う弾の角度。扇は自機を狙った向きと、その左右にこの角度ずつ回した3発） | 0 より大きく 60 以下 | T21b |
| `enemies.zako_turret.bullet_speed` | 数 | px/秒（雑魚C が撃つ弾の速さ） | 0 より大きく 4800 以下 | T21b |
| `enemies.boss_dummy.hp` | 整数 | 置いたときの HP（仮のボス `boss_dummy`。文字に当たるたびに1減る。ホットリロードで変えると、これから置くボスから変わる。小数は失敗） | 1 以上 10000 以下 | T16b |
| `enemies.boss_dummy.shot_interval` | 数 | 秒（仮のボスが自機を狙って撃つ間隔。中では `update()` の回数に丸める。T22 からは、テスト用のウェーブ定義からだけ使う） | 0 より大きく 10 以下 | T17 |
| `enemies.boss_dummy.bullet_speed` | 数 | px/秒（仮のボスが撃つ弾の速さ） | 0 より大きく 4800 以下 | T17 |
| `enemies.boss_core.hp` | 整数 | 置いたときの HP（ボス `boss_core`。ホットリロードで変えると、これから置くボスから変わる。小数は失敗。マスの数（950）の約 7 割より少なくする。[tasks.md](tasks.md) の T22 の決定15） | 1 以上 10000 以下 | T22a |
| `enemies.boss_core.enter_speed` | 数 | px/秒（上から入ってきて、ウェーブ定義の位置に止まるまでの速さ。入ってくる間の y は置いてからの回数から求めるので、ホットリロードで変えると、入ってくる途中のボスは新しい速さの位置へ一度に跳ぶ） | 0 より大きく 4800 以下 | T22a |
| `enemies.boss_core.fan.shot_interval` | 数 | 秒（攻撃1 の扇を撃つ間隔。中では `update()` の回数に丸める） | 0 より大きく 10 以下 | T22a |
| `enemies.boss_core.fan.way_count` | 整数 | 扇の弾の数（自機を狙った向きを中心に、左右対称に並べる。小数は失敗） | 1 以上 15 以下 | T22a |
| `enemies.boss_core.fan.spread_angle` | 数 | 度（扇の隣り合う弾の間の角度） | 0 より大きく 60 以下 | T22a |
| `enemies.boss_core.fan.bullet_speed` | 数 | px/秒（扇の弾の速さ） | 0 より大きく 4800 以下 | T22a |
| `enemies.boss_core.phase2_hp_ratio` | 数 | 攻撃2（渦）に変わる HP の割合（今の HP が「置いたときの HP × 割合」より小さくなったら変わる。float で比べる。[tasks.md](tasks.md) の T22b の決定1） | 0 より大きく 1 より小さい | T22b |
| `enemies.boss_core.phase3_hp_ratio` | 数 | 攻撃3（輪と狙い撃ち）に変わる HP の割合。`phase2_hp_ratio` より小さくなければ読み込みの失敗（1回で2つをまたいだら攻撃3 にする） | 0 より大きく 1 より小さい | T22b |
| `enemies.boss_core.phase_change_pause` | 数 | 秒（段階が変わったときに、敵弾をすべて消してから撃たない時間。段階が変わってからの回数と毎回比べるので、ホットリロードで変えるとすぐ効く） | 0 より大きく 10 以下 | T22b |
| `enemies.boss_core.spiral.shot_interval` | 数 | 秒（攻撃2 の渦を撃つ間隔。中では `update()` の回数に丸める） | 0 より大きく 10 以下 | T22b |
| `enemies.boss_core.spiral.arm_count` | 整数 | 渦の腕の数（等しい角度で並べる。1本目は攻撃2 の最初の弾で真下を向く。小数は失敗） | 1 以上 8 以下 | T22b |
| `enemies.boss_core.spiral.rotation_speed` | 数 | 度/秒（腕が時計回りに回る速さ。撃つたびに「この値 × `shot_interval`」だけ進める） | 0 より大きく 720 以下 | T22b |
| `enemies.boss_core.spiral.bullet_speed` | 数 | px/秒（渦の弾の速さ） | 0 より大きく 4800 以下 | T22b |
| `enemies.boss_core.ring.shot_interval` | 数 | 秒（攻撃3 の輪を、左右の点から交互に（左から）撃つ間隔） | 0 より大きく 10 以下 | T22b |
| `enemies.boss_core.ring.bullet_count` | 整数 | 1つの輪の弾の数（真下から等しい角度で並べる。小数は失敗） | 1 以上 64 以下 | T22b |
| `enemies.boss_core.ring.bullet_speed` | 数 | px/秒（輪の弾の速さ） | 0 より大きく 4800 以下 | T22b |
| `enemies.boss_core.ring.emitter_offset_x` | 数 | px（輪を撃つ左右の点の、下端の中央からの距離。マスクの形で決まる値だが、調整できるように置く） | 0 以上 240 以下 | T22b |
| `enemies.boss_core.ring.aimed_interval` | 数 | 秒（攻撃3 で、下端の中央から自機を狙って1発撃つ間隔。輪とは別に数える） | 0 より大きく 10 以下 | T22b |
| `enemies.boss_core.ring.aimed_bullet_speed` | 数 | px/秒（狙い撃ちの弾の速さ） | 0 より大きく 4800 以下 | T22b |
| `progress.wave_time_limit` | 数 | 秒（ウェーブを出してから次のウェーブを出すまでの最長。ボスのウェーブには使わない。中では `update()` の回数に丸める） | 0 より大きく 60 以下 | T20b |
| `progress.stage_title_time` | 数 | 秒（「STAGE n」を表示する時間。中では `update()` の回数に丸める） | 0 より大きく 10 以下 | T20b |
| `progress.all_clear_time` | 数 | 秒（「ALL CLEAR」を表示してからリザルトへ進むまで。中では `update()` の回数に丸める） | 0 より大きく 10 以下 | T20b |
| `item.fall_speed` | 数 | px/秒（パワーアップアイテム `P` が真下へ落ちる速さ。ホットリロードで変えると、落ちているアイテムにも次の `update()` から効く） | 0 より大きく 600 以下（1回の `update()` で最大 10px にして、取れる範囲の円を飛び越えないようにする） | T18b |
| `item.pickup_radius` | 数 | px（アイテムの中心のまわりの、取れる範囲の円の半径。自機の当たり判定の中心がこの円に入ったら（縁を含む）取れる） | 0 より大きく 64 以下 | T18b |
| `audio.bgm_volume` | 数 | BGM の音量（ホットリロードで変えると、すぐ効く。[tasks.md](tasks.md) の T25 の決定4） | 0 以上 1 以下 | T25 |
| `audio.se_volume` | 数 | SE の音量（3つの SE に共通。SE ごとの差は素材でそろえる。ホットリロードで変えると、次に鳴らす SE から効く） | 0 以上 1 以下 | T25 |
| `audio.message_time` | 数 | 秒（M で消音と解除を切り替えたときに、右下に「SOUND OFF」「SOUND ON」を出す長さ。中では `update()` の回数に丸める） | 0 より大きく 10 以下 | T25 |
