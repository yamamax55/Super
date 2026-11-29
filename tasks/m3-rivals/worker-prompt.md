# 作業：競合の店の週の判断（純関数）とその試験、データの欄（新しいファイルと、決めた欄の追加だけ）

- 背景：スーパーの経営シミュレーション Super（C++17）。近くの競合の店が、毎週月曜の朝に「値段の指数」と「今週の特売のカテゴリ」を、店ごとの方針で決める。あなたは、その判断の純関数と試験、店の定義の欄の追加、データの欄の追加を書く。世界への組み込み・読み込み（JSON の解析）・保存は司令塔が後で書く。
- 読むもの（ここに無いものは探し回らない）：
  - `tasks/m3-rivals/task.md`（全部。特に「方針」の表と「境界の表」。これが仕様）
  - `src/core/competitor_def.h`（全部）・`src/core/competitors.h`（全部。`sellsCategory`）
  - `src/core/rng.h`（全部。`draw`・`uniform`）
  - `assets/competitors.json`（全部）
  - `tests/goals_tests.cpp:1-60`（試験の書き方）
- 担当ファイル：
  - 新しく作る：`src/world/rivals.h`、`src/world/rivals.cpp`、`tests/rival_tests.cpp`
  - 欄を足す：`src/core/competitor_def.h`（下の3つの欄だけ）、`assets/competitors.json`（下の欄と6店目）
- やること：
  1. `src/core/competitor_def.h` の `CompetitorDef` に欄を足す（既存の欄は変えない）：
     ```cpp
     std::string policy = "steady";   // follow | weekly_sale | discount | premium | react | steady (tasks/m3-rivals)
     int minIndex = 1000;             // the lowest price index it goes to, per mille
     int openDay = 0;                 // the day it opens (0: open from the start)
     ```
  2. `src/world/rivals.h`（`#pragma once`。`#include "core/game_data.h"` と標準ライブラリだけ。`namespace sm`）：
     ```cpp
     // A competitor's state (tasks/m3-rivals): its price index per mille and this week's sale category ("" none).
     struct RivalState { int indexPermille = 1000; std::string saleCategory; };
     // What the competitors see of our store on a Monday morning: our price image (the mean of our price tags over the base
     // prices) and the categories of the products on our flyer this week (id order, each once).
     struct RivalInputs { double ourPriceImage = 1.0; std::vector<std::string> ourFlyerCategories; };
     // round(priceIndex x 1000).
     int startIndexPermille(const CompetitorDef& competitor);
     // Open on the day: day >= openDay.
     bool rivalOpen(const CompetitorDef& competitor, int day);
     // The competitor's state for the week from this Monday (docs: tasks/m3-rivals/task.md, the policy table). Pure: the only
     // random values are draw/uniform(seed, "rival", competitor.id, day) and (seed, "rival2", competitor.id, day). A competitor
     // not open on the day keeps its state. The sale category is always one the competitor sells (sellsCategory) from the
     // given categories (the game's categories, id order), or "".
     RivalState decideRival(const CompetitorDef& competitor, const RivalState& now, const RivalInputs& inputs,
                            const std::vector<CategoryDef>& categories, std::uint64_t seed, int day);
     ```
     - 方針は `task.md` の表のとおり。数は千分率の整数で扱う：follow は「自店の値段の印象 ≤ 今の指数/1000 − 0.01 なら −10（`minIndex` まで）、≥ 今の指数/1000 + 0.05 なら +5（初めの指数まで）」。discount は `uniform(…"rival"…) < 0.5` なら −10、そうでなければ +10（`minIndex`〜初めの指数に切る）、特売は `uniform(…"rival2"…) < 0.5` のとき。premium の特売は `uniform(…"rival2"…) < 0.1`。react は自店のチラシに扱うカテゴリがあれば、その中の id の一番小さいもの、無ければ `uniform(…"rival2"…) < 0.5` のとき引きで。weekly_sale は毎週。引きでカテゴリを選ぶときは、扱うカテゴリを id の順に並べ、`draw(seed, "rival2", competitor.id, day) % 数` 番目。特売をしない週は `saleCategory` を "" にする。
     - 浮動小数の比べは、上の不等式どおり（`<=`・`>=`）。
  3. `src/world/rivals.cpp`：上の関数。
  4. `assets/competitors.json`：各店に `"policy"`・`"minIndex"`・`"openDay"` を足す（c01 weekly_sale 950 0、c02 discount 800 0、c03 follow 820 0、c04 premium 1150 0、c05 react 850 0）。6店目を足す：`{"id": "c06", "name": "まいにちバスケット", "strategy": "駅前の小さな店。品数は少ないが近い", "note": "150 日目に開店する（M3 の出店のシナリオ）", "distanceKm": 0.4, "districtKm": {"danchi": 1.5, "east": 0.7, "north": 2.5, "station": 0.2}, "baseAttraction": -3.8, "priceIndex": 1.0, "categories": ["beverage", "bread", "chilled", "dairy", "deli", "frozen", "noodle", "snack"], "categoryIndex": {}, "policy": "steady", "minIndex": 1000, "openDay": 150}`。字下げと並びは今のファイルに合わせる。
  5. `tests/rival_tests.cpp`：`TEST_CASE("testRivalDecisions")` を1つだけ。`task.md` の境界の表の行を、表の形で確かめる（試験の中で `CompetitorDef` と `CategoryDef` を作る。ファイルは読まない）。follow の下げる・止まる・戻す・戻さない（ちょうど 0.01・0.05 の境目を含む）、discount の範囲の切り、react のチラシへの反応と id の小さい方、weekly_sale の特売が扱うカテゴリだけ、開店の前は状態が変わらない、同じ引数で同じ結果（決定性）。
- 完成条件：
  - `g++ -std=c++17 -fsyntax-only -Wall -Wextra -Isrc -Itests -Isrc/vendor src/world/rivals.cpp tests/rival_tests.cpp` が通る。
  - `scripts/test-linux.sh testRivalDecisions` が通る（新しいファイルは自動で拾われる）。
  - `python3 -c "import json;json.load(open('assets/competitors.json'))"` が通る。
  - 注意：`assets/competitors.json` に欄を足しても、今の読み込みは知らない欄を無視するので、ほかの試験は通るはず。`scripts/test-linux.sh`（全部）も回し、落ちたら直さずに報告に書く（6店目が今の検査に当たる場合など）。
- 関係するテスト：`testRivalDecisions`
- preview：なし
- やらないこと：`src/core/game_data.*`・`src/core/competitors.*`・`src/world/day.*`・`src/world/state.*`・`src/sim/`・`src/ui/`・`docs/`・ほかの試験を変えない。JSON の読み込みは書かない。
- 進め方：15ターン以内に最初のファイルを書き始める。1ファイルずつ保存して構文の確認を通してから次へ進む。ターンが尽きても書いた分は残す。
- 迷ったとき・失敗したとき：推測で埋めず、直そうとせず、内容を報告に書く。
- 文字コード：日本語を含む .cpp/.h は UTF-8 BOM 付きで保存する（ソースに日本語を書かないなら BOM は要らない）。
