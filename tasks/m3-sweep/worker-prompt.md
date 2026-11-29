# 作業：決まった直し方の不具合を4件直す（B22・B23・B26・B28）

- 背景：スーパーの経営シミュレーション Super（C++17）。マイルストーンの完了の前に、直し方の決まった小さな不具合を直す。仕様は `tasks/m3-sweep/task.md` の表（全部読む）。
- 読むもの（ここに無いものは探し回らない）：
  - `tasks/m3-sweep/task.md`（全部）
  - `src/core/competitors.cpp:1-50`（`competitorPrice`）と `tests/competitor_tests.cpp`（値段の表の行。「raw 99.4」の行など）
  - `src/world/state.cpp:28-55`（`receiveOrders`）、`src/world/state.h:14-25`（`Order`）、`tests/supply_tests.cpp` の最後の TEST_CASE の終わり（`receiveOrders` を呼ぶ所）
  - `src/ui/ui_app_view.cpp:1030-1045`（`drawFlyer` の説明のコメントと `drawCompetitors`）、`src/ui/ui_app_view.cpp:1460-1470`（「案」の列）、`src/ui/ui_app_view.cpp` の `pickedSupplier` と `suggestFor` の呼び出し（`grep` で探してよい）
- 担当ファイル：`src/core/competitors.cpp`、`src/core/competitors.h`（コメントだけ）、`tests/competitor_tests.cpp`、`src/world/state.cpp`、`src/world/state.h`（コメントだけ）、`tests/supply_tests.cpp`、`src/ui/ui_app_view.cpp`
- やること：
  1. B22：`competitorPrice` の丸めを task.md のとおりに直す（`tens = llround(raw / 10) * 10`。`tens >= 100` なら `tens - 2`、そうでなければ `max(1, llround(raw))`）。`competitors.h` のコメントを合わせる。`tests/competitor_tests.cpp` の値段の表で、「raw 99.4」の期待値を 98 に直し、行を2つ足す：「raw 99.6」は 98（前は 100 だった。逆転の再発防止）、「raw 94.9」は 95。
  2. B23：`drawFlyer` の説明のコメント（「チラシ (detail-ui.md U2.6, …」で始まる数行）を、`drawCompetitors` の上から `void drawFlyer` の直前へ移す。中身は変えない。
  3. B26：`receiveOrders` のロットの原価を、`order->supplierId.empty() ? unitCost(*p) : order->unitCost` にする。`state.h` の `Order` のコメント（unitCost 0 の意味）を合わせる。`tests/supply_tests.cpp` の最後の `receiveOrders` の確かめの後に、原価 0 の発注（仕入れ先 "s01"・原価 0）が届くとロットの原価が 0 になる行を足す。
  4. B28：「案」の列（`if (row.suggest > 0) ImGui::Text("%d", row.suggest);`）を、`suggestFor(row, pickedSupplier(row))` の値で出す形にする（0 以下なら今の「－」のまま）。
- 完成条件：
  - `g++ -std=c++17 -fsyntax-only -Wall -Wextra -Isrc -Isrc/vendor src/core/competitors.cpp src/world/state.cpp` が通る。
  - `g++ -std=c++17 -fsyntax-only -Wall -Wextra -Isrc -Isrc/vendor -Isrc/vendor/imgui src/ui/ui_app_view.cpp` が通る。
  - `scripts/test-linux.sh`（全部）が通る。
- 関係するテスト：`testCompetitorProblems`、`testSupplyInTheWorld`
- やらないこと：上の担当ファイルの外を変えない。task.md の「持ち越すもの」は直さない。
- 進め方：15ターン以内に最初の変更を書き始める。1件ずつ直して構文の確認を通してから次へ進む。ターンが尽きても書いた分は残す。
- 迷ったとき・失敗したとき：推測で埋めず、直そうとせず、内容を報告に書く。
- 文字コード：`src/ui/ui_app_view.cpp` は UTF-8 BOM 付き。BOM を保つ。
