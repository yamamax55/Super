# 作業：決定的な乱数と暦（src/core）

- 背景：Super（スーパーの経営シミュレーション）の MVP。乱数は鍵つきの1回引きだけを使う（`docs/detail-world-model.md` §3.5）。
- 読むもの：`src/core/rng.h`・`src/core/calendar.h`（全部。宣言とコメントが仕様）、`docs/detail-world-model.md` の §2.1 と §3.5。
- 担当ファイル：`src/core/rng.cpp`・`src/core/calendar.cpp`・`tests/rng_tests.cpp`・`tests/calendar_tests.cpp`（すべて新規）。
- やること：
  1. rng.cpp：見出しのコメントどおりに実装する。draw は FNV-1a 64 で seed（8バイト、小さい桁から）・purpose・区切りの 0 バイト・key・区切りの 0 バイト・day（4バイト、小さい桁から）の順に混ぜ、splitmix64 で仕上げた上位32ビット。poissonDraw の逆関数法は λ<30 で、累積を足していき u を超えた最初の k（上限 200）。deriveSeed は draw(worldSeed, purpose, "", 0) を上位、draw(worldSeed, purpose, "lo", 0) を下位にした64ビット。
  2. calendar.cpp：見出しのとおり。dateText の曜日は「月火水木金土日」。
  3. 試験 `testDrawIndependentOfOrder`：同じ引数は前後にほかの引きをしても同じ値、key が1字違えば違う値、uniform が (0,1) の中、poissonDraw の平均が λ=3 と λ=50 で 10000 回の平均 ±5% に入る（引数の day を 0..9999 と変えて）、λ≤0 で 0。
  4. 試験 `testCalendarPayday`：2027-04-01 を day 0 として、曜日・月をまたぐ日付、給料日の 25 日が土日なら前の金曜に動き、その日と翌日が真、それ以外が偽。
- 完成条件：`scripts/test-linux.sh` 合格。

- 共通の決まり：C++17、名前空間 `sm`。標準ライブラリと `src/vendor/json.hpp`（`#include "vendor/json.hpp"`）だけを使う。Windows の見出しを include しない。ソースが ASCII だけなら BOM は要らない（日本語の文字列を書くファイルは UTF-8 BOM 付き）。見出し（`.h`）は司令塔が書いた形を変えない（足りないものがあれば報告に書き、変えない）。
- 試験：doctest。`tests/<名前>_tests.cpp` に `#include "vendor/doctest/doctest.h"` と `TEST_CASE("名前")`。書くのは下の名前の試験だけ（AGENTS.md §3 の6種）。資産のファイルを読むときは `#include "test_paths.h"` の `sm::test::assetsDir()`。
- 確認：`scripts/test-linux.sh` が合格すること（-Werror。全部の試験が通る）。1件ずつ書いて `scripts/test-linux.sh <名前>` で回してから次へ進む。
- やらないこと：担当外のファイルを変えない。コミットしない。
- 進め方：15ターン以内に書き始める。ターンが尽きても書いた分は残す。迷ったら推測で埋めず報告に書く。
