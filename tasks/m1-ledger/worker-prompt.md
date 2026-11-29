# 作業：帳簿の集計の部品 `src/books/ledger.{h,cpp}` と試験 `testLedgerTotals` を書く

- 背景：スーパーの経営シミュレーション（C++17）。観測の記録（日ごとの売上・粗利・費用など）から、範囲の合計と暦の月ごとの合計を出す純粋な関数を作る。画面はこれを並べるだけで、自分では足さない。
- 読むもの：`src/observe/obs_log.h`（`DaySummary` と `ObsLog`）、`src/core/calendar.h`（`Calendar`・`Date`・`dateOfDay`）、`src/model/queue.h`（書き方の手本）、`tests/queue_tests.cpp:1-30`（試験の書き方）。ほかは探し回らない。
- 担当ファイル：`src/books/ledger.h`（新規）、`src/books/ledger.cpp`（新規）、`tests/ledger_tests.cpp`（新規）。この3つだけ。`src/books/` は今は空のフォルダ（無ければ作る）。
- やること：
  1. `src/books/ledger.h` を下のとおりに作る（宣言とコメントは変えない）。
     ```cpp
     #pragma once
     // The books (docs/basic-design.md B09, tasks/m1-books): totals of the day summaries of the log, by a range of days and by
     // calendar month. Pure functions of the ObsLog and the calendar: the screens list these and never add up themselves.
     #include <vector>
     #include "core/calendar.h"
     #include "observe/obs_log.h"

     namespace sm {

     struct LedgerTotals {
         int days = 0;                 // the days on record in the range
         long long customers = 0;      // the bands' customers added up
         Yen revenue = 0, grossMargin = 0, waste = 0, labor = 0, utilities = 0, rent = 0, flyer = 0;
         Yen costOfGoods() const { return revenue - grossMargin; }
         Yen expenses() const { return waste + labor + utilities + rent + flyer; }
         Yen operatingProfit() const { return grossMargin - expenses(); }
     };
     // The totals of the day summaries with fromDay <= day <= toDay. No day on record in the range (or toDay < fromDay): all 0.
     LedgerTotals ledgerTotals(const ObsLog& log, int fromDay, int toDay);

     struct MonthLedger {
         int year = 0, month = 0;      // the calendar month
         int firstDay = 0, lastDay = 0;  // its first and last game day (game day 0 is cal.start; the first month starts at day 0)
         bool complete = false;        // the log has a summary of lastDay
         LedgerTotals totals;
     };
     // One entry per calendar month with at least one day summary on record, in time order.
     std::vector<MonthLedger> monthLedgers(const Calendar& cal, const ObsLog& log);

     }  // namespace sm
     ```
  2. `src/books/ledger.cpp`：`ledgerTotals` は `log.days`（日の順）を前から見て、範囲の日の欄を足す（客数は `customers[0..2]` の和）。`monthLedgers` は、記録の最初の日から最後の日まで、`dateOfDay` で日の年月を見て月を切る。月の `firstDay` は「その月で最初のゲームの日」（0 日目が月の途中なら 0）、`lastDay` は「その月の最後の日」（翌日の `dateOfDay` の月が変わる日）。記録の無い月は出さない。`complete` は `lastDay` の日の行があるか。合計は `ledgerTotals(log, firstDay, lastDay)`。
  3. `tests/ledger_tests.cpp`：`TEST_CASE("testLedgerTotals")` を1つだけ。`#include "books/ledger.h"`。`ObsLog` を手で作る（`DaySummary` の `day`・`customers`・`revenue`・`grossMargin`・`waste`・`labor`・`utilities`・`rent`・`flyer` に分かりやすい値。たとえば day d の売上 = 1000 + d）。暦は `Calendar cal;`（既定の開始は 2027-04-01。4月は 30 日なので 0〜29 日目が4月、30 日目が5月1日）。表で確かめる：
     - 空の記録：`ledgerTotals` は全部 0、`monthLedgers` は空。
     - 範囲：端の日を含む（3〜5 日目は3日分）。`toDay < fromDay` は全部 0。記録の無い範囲（100〜110 日目）は全部 0。
     - 派生の値：`costOfGoods`・`expenses`・`operatingProfit` が式どおり。
     - 月：0〜34 日目の記録で、4月（0〜29、complete）と5月（30〜34 日目は記録あり、lastDay は 60、complete でない）の2つ。4月の `totals.days == 30`。
     - 記録が 0〜29 日目だけなら月は1つで complete。28 日目までなら complete でない。
     - 記録に穴（10〜12 日目が無い）があっても、4月の `days` は記録のある日数。
- 完成条件：`g++ -std=c++17 -fsyntax-only -Isrc -Itests src/books/ledger.cpp tests/ledger_tests.cpp` が通り、`scripts/test-linux.sh testLedgerTotals` が合格する。
- 関係するテスト：`testLedgerTotals`
- preview：なし
- やらないこと：ほかのファイルを変えない。テストを2つ以上足さない。コミットしない。
- 迷ったとき・失敗したとき：推測で埋めず、直そうとせず、内容を報告に書く。
