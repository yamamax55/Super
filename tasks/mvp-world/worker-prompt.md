# 作業：在庫のロットと発注の入荷（src/world/state.cpp）

- 背景：Super の MVP。在庫はロットの列、古い順に減る（`docs/detail-world-model.md` §5.1）。
- 読むもの：`src/world/state.h`・`src/core/game_data.h`（全部）、`docs/detail-world-model.md` §5.1。
- 担当ファイル：`src/world/state.cpp`・`tests/world_state_tests.cpp`（新規）。
- やること：
  1. state.cpp：見出しのとおり。receiveOrders は arriveDay == w.day の発注を orderNo の順にロットにして orders から消す（unitCost は unitCost(product)、expiryDay は shelfLifeDays 0 なら INT_MAX、でなければ day + shelfLifeDays）。lots は productId、receivedDay の順を保つ（安定な挿入）。discardExpired は expiryDay < w.day のロットを消し、商品ごとに合計を productId の順で返す。takeUnits は古いロットから取り、空のロットは消す。unitCost は round(basePrice × costRate)（std::llround）。
  2. 試験 `testLotsExpiryAndFifo`：期限ちょうどの日は残り、翌日の朝に廃棄。古いロットから減る（2つのロットで原価が違うときの costOut）。期限なし（0）は廃棄しない。在庫 0 で takeUnits が 0。届く日の違う2つの発注で、今日の分だけ入荷。GameData は試験の中で手で作る。
- 完成条件：`scripts/test-linux.sh` 合格。

- 共通の決まり：C++17、名前空間 `sm`。標準ライブラリと `src/vendor/json.hpp`（`#include "vendor/json.hpp"`）だけを使う。Windows の見出しを include しない。ソースが ASCII だけなら BOM は要らない（日本語の文字列を書くファイルは UTF-8 BOM 付き）。見出し（`.h`）は司令塔が書いた形を変えない（足りないものがあれば報告に書き、変えない）。
- 試験：doctest。`tests/<名前>_tests.cpp` に `#include "vendor/doctest/doctest.h"` と `TEST_CASE("名前")`。書くのは下の名前の試験だけ（AGENTS.md §3 の6種）。資産のファイルを読むときは `#include "test_paths.h"` の `sm::test::assetsDir()`。
- 確認：`scripts/test-linux.sh` が合格すること（-Werror。全部の試験が通る）。1件ずつ書いて `scripts/test-linux.sh <名前>` で回してから次へ進む。
- やらないこと：担当外のファイルを変えない。コミットしない。
- 進め方：15ターン以内に書き始める。ターンが尽きても書いた分は残す。迷ったら推測で埋めず報告に書く。
