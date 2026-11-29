# 作業：品出しの足りなさの部品 `src/model/stocking.{h,cpp}` と試験 `testShelfGapBoundaries` を書く

- 背景：スーパーの経営シミュレーション（C++17）。時間帯ごとに、売れた数に見合うだけ品出しの人がいないと、その売り場の棚が空きがちになる。その割合を売り場（カテゴリ）ごとに 0〜1 で出す純粋な関数を作る。
- 読むもの：`src/model/queue.h`（書き方の手本）、`tests/queue_tests.cpp:1-30`（試験の書き方）。ほかは探し回らない。
- 担当ファイル：`src/model/stocking.h`（新規）、`src/model/stocking.cpp`（新規）、`tests/stocking_tests.cpp`（新規）。この3つだけ。
- やること：
  1. `src/model/stocking.h` を下のとおりに作る（宣言とコメントは変えない）。
     ```cpp
     #pragma once
     // The shelf's gap (docs/detail-world-model.md section 5.2): how much of each category the stocking staff could not keep up with.
     #include <array>
     #include <map>
     #include <string>

     namespace sm {

     // need[c][b] = soldByCategory[c][b] x secPerUnit[c] (seconds; a category without secPerUnit needs nothing);
     // cap[b] = stockers[b] x hours[b] x 3600. The band's shortfall r[b] = max(0, 1 - cap[b] / need[b]) with need[b] the sum of
     // need[c][b] over the categories, and 0 when need[b] is 0. gap[c] = sum over b of need[c][b] r[b], divided by the sum over b
     // of need[c][b]; 0 when the category needs nothing. One entry per category of soldByCategory, in id order (the map's).
     std::map<std::string, double> shelfGaps(const std::map<std::string, std::array<int, 3>>& soldByCategory,
                                             const std::map<std::string, double>& secPerUnit, const std::array<int, 3>& stockers,
                                             const std::array<double, 3>& hours);

     }  // namespace sm
     ```
  2. `src/model/stocking.cpp`：上の式のとおりに書く。足す順はカテゴリの ID の順（map の順）と時間帯の 0・1・2 の順。負の人数・負の時間は 0 とみなす。
  3. `tests/stocking_tests.cpp`：`TEST_CASE("testShelfGapBoundaries")` を1つだけ。`#include "model/stocking.h"` と `<cmath>`。許容差 1e-12 で表にして確かめる：
     - 売れ 0：全カテゴリ 0（品出し 0 人でも）。
     - 品出し 0 人で売れがある時間帯だけ：そのカテゴリは 1。
     - ちょうど：1 カテゴリ、`secPerUnit` 10、午後（時間 5）に 1800 個売れ、品出し 1 人 → need 18000、cap 18000 → 0。
     - 半分：同じで 3600 個 → need 36000、cap 18000 → 0.5。
     - 配り方：2 カテゴリ a（`secPerUnit` 10）と b（20）。朝（時間 3）に a が 1080 個、午後（時間 5）に b が 900 個。品出しは朝 0 人・午後 1 人。朝の r = 1、午後の need = 18000、cap = 18000 で r = 0。a は 1、b は 0。
     - 2 つの時間帯にまたがる 1 カテゴリ：朝に 1080 個（need 10800、品出し 0 → r 1）、午後に 1080 個（need 10800、cap 18000 → r 0）→ gap = (10800×1 + 10800×0) / 21600 = 0.5。
     - `secPerUnit` の無いカテゴリは 0。結果のキーは `soldByCategory` のキーと同じ。
     - 時間 0 の時間帯に売れ（データ上ありえないが）：cap 0 なので r = 1 として数える（式どおり）。
- 完成条件：`g++ -std=c++17 -fsyntax-only -Isrc -Itests src/model/stocking.cpp tests/stocking_tests.cpp` が通り、`scripts/test-linux.sh testShelfGapBoundaries` が合格する。
- 関係するテスト：`testShelfGapBoundaries`
- preview：なし
- やらないこと：ほかのファイルを変えない。テストを2つ以上足さない。コミットしない。
- 迷ったとき・失敗したとき：推測で埋めず、直そうとせず、内容を報告に書く。
