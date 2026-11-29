# 作業：月の目標の判定の部品 `src/books/goals.{h,cpp}` と試験 `testGoalCheck` を書く

- 背景：スーパーの経営シミュレーション（C++17）。締まった月の帳簿の合計（`LedgerTotals`）から、月の目標の3つ（粗利・1日の平均の客数・廃棄の率）を達成したかを判定する純粋な関数を作る。
- 読むもの：`src/books/ledger.h`（`LedgerTotals`）、`tests/ledger_tests.cpp:1-40`（試験の書き方）。ほかは探し回らない。
- 担当ファイル：`src/books/goals.h`（新規）、`src/books/goals.cpp`（新規）、`tests/goals_tests.cpp`（新規）。この3つだけ。
- やること：
  1. `src/books/goals.h` を下のとおりに作る（宣言とコメントは変えない）。
     ```cpp
     #pragma once
     // The monthly goals (docs/requirements.md F17, tasks/m1-goals): whether a closed month's totals reached the scenario's goals.
     #include "books/ledger.h"

     namespace sm {

     struct MonthGoals {
         Yen grossMargin = 0;            // at least this gross margin in the month
         double customersPerDay = 0.0;   // at least this mean of customers a day (over the days on record)
         double wasteRatePct = 0.0;      // at most this waste, as a percent of the revenue
     };
     struct GoalCheck {
         bool grossMargin = false, customers = false, waste = false;
         double customersPerDay = 0.0;   // the month's mean of customers a day
         double wasteRatePct = 0.0;      // the month's waste as a percent of its revenue
         int met() const { return (grossMargin ? 1 : 0) + (customers ? 1 : 0) + (waste ? 1 : 0); }
     };
     // The three goals are judged one by one: gross margin >= goal, customers a day >= goal, waste rate <= goal (exactly the goal
     // counts as reached). customers a day = customers / days. waste rate = waste / revenue x 100; with no revenue it is 0 when
     // there is no waste and 100 otherwise. A month with no day on record (days 0): nothing is reached and both rates are 0.
     GoalCheck checkGoals(const MonthGoals& goals, const LedgerTotals& month);

     }  // namespace sm
     ```
  2. `src/books/goals.cpp`：上のコメントのとおり。`#include "books/goals.h"` だけで書ける。
  3. `tests/goals_tests.cpp`：`TEST_CASE("testGoalCheck")` を1つだけ。`#include "books/goals.h"`。目標は `{6500000, 800.0, 1.0}`。`LedgerTotals` を手で作り、表で確かめる：
     - ちょうど：粗利 6,500,000・客数 30 日で 24,000（800/日）・売上 10,000,000 で廃棄 100,000（1.0%）→ 3つとも達成、`met() == 3`、`customersPerDay == 800`、`wasteRatePct == 1.0`。
     - 1つずつ足りない：粗利 6,499,999 → 粗利だけ未達。客数 23,999 → 客数だけ未達。廃棄 100,001 → 廃棄だけ未達（率は 1.00001）。
     - 売上 0：廃棄 0 なら率 0 で廃棄は達成、廃棄 1 なら率 100 で未達。
     - 日数 0：`met() == 0`、率は両方 0。
- 完成条件：`g++ -std=c++17 -fsyntax-only -Isrc -Itests src/books/goals.cpp tests/goals_tests.cpp` が通り、`scripts/test-linux.sh testGoalCheck` が合格する。
- 関係するテスト：`testGoalCheck`
- preview：なし
- やらないこと：ほかのファイルを変えない。テストを2つ以上足さない。コミットしない。
- 迷ったとき・失敗したとき：推測で埋めず、直そうとせず、内容を報告に書く。
