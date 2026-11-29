# 作業：レジの待ち（アーラン C）の部品 `src/model/queue.{h,cpp}` と試験 `testErlangCBoundaries` を書く

- 背景：スーパーの経営シミュレーション（C++17）。時間帯ごとのレジの待ちを M/M/c 待ち行列（アーラン C）で出す。式は標準のもの（Erlang B の漸化式から C を出す。Octave の queueing の `erlangc.m` と同じ関係 `C = B / (1 − ρ(1 − B))`）。コードは写さず、下の式から書く。
- 読むもの：`src/model/demand.h:1-30`（書き方の手本：名前空間 `sm`、英語の短いコメント）、`tests/model_tests.cpp:1-20`（試験の書き方：doctest、`#include "vendor/doctest/doctest.h"`）。ほかは探し回らない。
- 担当ファイル：`src/model/queue.h`（新規）、`src/model/queue.cpp`（新規）、`tests/queue_tests.cpp`（新規）。この3つだけ。
- やること：
  1. `src/model/queue.h` を下のとおりに作る（宣言とコメントは変えない）。
     ```cpp
     #pragma once
     // The wait at the registers (docs/detail-world-model.md section 5.3): an M/M/c queue per band (Erlang C).
     namespace sm {

     // Erlang C: the probability that an arrival has to wait in an M/M/c queue with c servers and offered load a = lambda/mu
     // (erlangs). Computed from the Erlang B recursion B(0) = 1, B(k) = a B(k-1) / (k + a B(k-1)), then C = B / (1 - rho (1 - B))
     // with rho = a / c. 1 when c <= 0 or a >= c; 0 when a <= 0.
     double erlangC(int c, double a);

     // One band's queue. overflow: no register, or a >= c (the line grows without end): the wait is maxWaitMin.
     struct BandWait {
         double meanMinutes = 0.0;     // the mean wait in the line, at most maxWaitMin
         double waitProb = 0.0;        // Erlang C: the share of arrivals who wait at all
         double decayPerMinute = 0.0;  // c mu - lambda: P(Wq > t) = waitProb exp(-decay t)
         bool overflow = false;
     };
     // arrivals people pass the registers in minutes of business; registers servers, each serving one in serviceMin minutes.
     // No arrivals or no minutes: no wait (all 0, not overflow).
     BandWait bandWait(int arrivals, double minutes, int registers, double serviceMin, double maxWaitMin);
     // The share of arrivals who wait longer than t minutes: 1 when overflow (t >= 0), 0 without arrivals, else
     // waitProb exp(-decay t) (t < 0 is taken as 0).
     double waitBeyond(const BandWait& wait, double t);

     }  // namespace sm
     ```
  2. `src/model/queue.cpp`：`#include "model/queue.h"` と `<algorithm>`・`<cmath>`。規則：
     - `bandWait`：`arrivals <= 0` か `minutes <= 0` なら `BandWait{}`。`registers <= 0` なら `overflow = true`、`meanMinutes = maxWaitMin`、`waitProb = 1`。それ以外は `lambda = arrivals / minutes`、`mu = 1 / serviceMin`、`a = lambda / mu`。`a >= registers` なら上と同じ overflow。そうでなければ `waitProb = erlangC(registers, a)`、`decayPerMinute = registers * mu - lambda`、`meanMinutes = min(waitProb / decayPerMinute, maxWaitMin)`。
     - `waitBeyond`：overflow なら 1、`waitProb <= 0` なら 0、それ以外は `waitProb * exp(-decayPerMinute * max(t, 0.0))`。
  3. `tests/queue_tests.cpp`：`TEST_CASE("testErlangCBoundaries")` を1つだけ。`#include "model/queue.h"` と `<cmath>`。表で確かめる（許容差は 1e-12、`std::fabs` で）：
     - `erlangC(2, 1.0) == 1/3`、`erlangC(1, 0.5) == 0.5`（M/M/1 では C = ρ）、`erlangC(0, 1.0) == 1`、`erlangC(3, 3.0) == 1`、`erlangC(2, 0.0) == 0`。
     - `erlangC(20, 15.0)` が 0 より大きく 1 より小さい（大きな c でも桁あふれしない）。
     - `bandWait(60, 60.0, 2, 1.0, 30.0)`：overflow でない、`waitProb == 1/3`、`decayPerMinute == 1`、`meanMinutes == 1/3`。`waitBeyond(その結果, 1.0) == exp(-1)/3`、`waitBeyond(その結果, -5.0) == 1/3`。
     - `bandWait(120, 60.0, 2, 1.0, 30.0)`（a = 2 = c）：overflow、`meanMinutes == 30`、`waitBeyond(…, 100.0) == 1`。
     - `bandWait(10, 60.0, 0, 1.2, 30.0)`：overflow、`meanMinutes == 30`。
     - `bandWait(0, 60.0, 0, 1.2, 30.0)` と `bandWait(50, 0.0, 2, 1.2, 30.0)`：overflow でなく `meanMinutes == 0`、`waitBeyond(…, 0.0) == 0`。
     - 上限で切る：`bandWait(99, 100.0, 1, 1.0, 30.0)`（a = 0.99、平均の待ちは 99 分）→ overflow でなく `meanMinutes == 30`。
- 完成条件：`g++ -std=c++17 -fsyntax-only -Isrc -Itests src/model/queue.cpp tests/queue_tests.cpp` が通り、`scripts/test-linux.sh testErlangCBoundaries` が合格する。
- 関係するテスト：`testErlangCBoundaries`
- preview：なし
- やらないこと：ほかのファイルを変えない（`demand`・`world`・`tests/run.ps1` など）。テストを2つ以上足さない。コミットしない。
- 迷ったとき・失敗したとき：推測で埋めず、直そうとせず、内容を報告に書く。
