# 素材の出典とライセンス

ゲームに入れる素材（フォント、音）の一覧。素材を足すときは、この表に1行足す（[AGENT.md](../docs/AGENT.md) の「素材」）。ライセンスの本文は、素材と同じディレクトリに置く。

| ファイル | 素材 | バージョン | 入手先 | ライセンス |
| --- | --- | --- | --- | --- |
| `fonts/JetBrainsMono-Regular.ttf` | JetBrains Mono（Regular） | `v2.304` | https://github.com/JetBrains/JetBrainsMono/releases/tag/v2.304 の `JetBrainsMono-2.304.zip` の `fonts/ttf/` | SIL Open Font License 1.1（`fonts/OFL.txt`） |
| `sounds/bgm.ogg` | Juhani Junkala「Level 1」（Retro Game Music Pack） | 2015 | https://opengameart.org/content/5-chiptunes-action の `5 Action Chiptunes By Juhani Junkala.zip` の `Juhani Junkala [Retro Game Music Pack] Level 1.wav`（WAV、13MB）を、ffmpeg 9.0.2 の組み込みの Vorbis エンコーダーで OGG にした（`ffmpeg -i "Juhani Junkala [Retro Game Music Pack] Level 1.wav" -c:a vorbis -strict experimental -q:a 4 -map_metadata -1 bgm.ogg`。1.69MB） | CC0（`sounds/bgm_INFO.txt`。作者が zip に入れた `INFO.txt` をそのまま写したもの） |
| `sounds/enemy_destroyed.wav` | 敵を倒した音 | — | 自作（jsfxr で作成。「explosion」） | このリポジトリの作者の著作物（リポジトリのライセンスはまだ決めていない） |
| `sounds/player_hit.wav` | 自機がやられた音 | — | 自作（jsfxr で作成。「hitHurt」） | このリポジトリの作者の著作物（リポジトリのライセンスはまだ決めていない） |
| `sounds/item_taken.wav` | `P` を取った音 | — | 自作（jsfxr で作成。「pickupPower」） | このリポジトリの作者の著作物（リポジトリのライセンスはまだ決めていない） |
