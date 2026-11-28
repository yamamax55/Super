# mvp 進み具合

- ブランチ：`ccr-fb1175e3-1lw37w`（Super、PR #1）。自走の期限：日本時間 2026-11-29 9:00（UTC 00:00）、MVP が完成したら止める（ユーザーの指示）。
- 予約した見回り：毎時の見回り（send_later）、UTC 23:40 の締め。

## 完了工程
- UTC 17:50〜18:10：vendor・doctest・platform（d3d_device・ui_style・crash_*・display_settings）を g4exlike `7015f66` から写し、名前空間 `title`→`sm`・製品名を置き換えた。新しい `app_main.cpp`（窓・`--capture-ui`・`--headless`）、`src/build-app.ps1`・`tests/run.ps1`・`scripts/run-preview.ps1`・`scripts/check_layers.py`・`scripts/test-linux.sh`、Actions の `logic-linux`・`build-test`（ビルド・試験・ヘッドレス・場面）。Windows の初回ビルドでコンパイルとリンクが通った（run 46173250476。資産の写しで落ちたのは直した）。
- 共有の見出し（core・model・world・observe・belief・sim・ui）を司令塔が書き、`sim/game.cpp`・`sim/autoplay.cpp`・`headless/headless_cli.cpp`・`tests/sim_tests.cpp` を書いた。
- GLM の作業員：mvp-core（乱数・暦）、mvp-model（効果・需要）、mvp-data（データ・読み込み）、mvp-world（在庫）、mvp-ui（画面）を UTC 17:58〜18:10 に起動。

## 判断と理由
- MVP の範囲は `task.md`。おすすめの採用（ユーザーの指示）：PCH と .obj のキャッシュは使わない（Actions は毎回まっさらで、1回のビルドは1分ほど）。ビルドとテストの一覧はフォルダーの中の全部の `.cpp`（登録の手間を省く。AGENTS.md §2 の「一覧に登録」は MVP の後に戻すか決める）。
- Linux の g++ でロジックの試験を回せるようにした（`scripts/test-linux.sh`）。GLM の作業員が自分で試験を回せるので、手戻りが減る。
- `Game` は `sim/public.h` で不透明にした（`GamePtr`）。画面が真の世界の状態に触れない形を型で守る。
- ヘッドレスの方針（`keep`・`random`）と画面の「おまかせ発注」を `sim/autoplay` に1つにした。

- UTC 18:25〜19:05：第1波・画面・第2波を取り込み、司令塔が直した（`checks.md` の M1〜M8）。Linux の試験 13 件合格、ヘッドレス 365 日は keep で完走。`9f47d36` を push。

## 未解決
- Windows の全部の試験・ヘッドレス 20 本・3場面（`9f47d36` の Actions）。
- 場面の PNG の目視（`git fetch origin ci-previews` で取る）。

## 次の一手
1. `9f47d36` の Actions の結果を見る。落ちたら直す。
2. `git fetch origin ci-previews` で PNG を取り、`title.png`・`desk-day1.png`・`game-month.png` を Read で見る。崩れがあれば直す。
3. 完成条件（`task.md`）を全部確かめ、`checks.md` の判定の表を書き、PR の本文を直して止める（ユーザーの指示「MVP完成で停止」）。
