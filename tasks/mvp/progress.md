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

## 未解決
- 第2波：mvp-day（真の世界の1日）・mvp-belief（観測の記録・なぜ？）は、第1波の取り込み後に起動する（依頼文は書いてある）。
- E の試験（`testBeliefIgnoresTrueParams`）は、`belief/` が本当の係数を受け取る口を持たない形で守っている（`check_layers.py` と型）。振る舞いの試験は MVP では書かない。

## 次の一手
1. 第1波の作業員の差分を読み、`scripts/test-linux.sh` を回して取り込む（`work/glm/<id>` から主の checkout へ写す）。
2. 第2波（mvp-day・mvp-belief）を起動する。
3. 画面の差分を取り込み、Actions で Windows のビルドと場面を回し、PNG を目で見る。
