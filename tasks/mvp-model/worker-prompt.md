# 作業：効果の表の評価と需要の式（src/model）

- 背景：Super の MVP。式は状態を持たない層 `model/` に置き、本当の係数（world）と見立ての係数（belief）で同じ式を呼ぶ（`docs/detail-world-model.md` §1・§3・§4）。
- 読むもの：`src/model/effects.h`・`src/model/demand.h`・`src/core/game_data.h`（全部）、`docs/detail-world-model.md` の §3.1〜3.3 と §4.1〜4.3。
- 担当ファイル：`src/model/effects.cpp`・`src/model/demand.cpp`・`tests/model_tests.cpp`（新規）。
- やること：
  1. effects.cpp：見出しのとおり。targetSum は data.effects を順に（id 順に並んでいる前提）見て、target が一致し effectInScope が真のものを足す。sourceKey の "[p]"・"[c]" の置き換え。
  2. demand.cpp：見出しのとおり。expectedVisits の visit の効果は segment と band の scope で、store_attraction の効果は segment の scope で足す。households は district の households[segment]（無ければ 0）。category の効果の scope は segment・category。productShares は category に属する商品（data.products を id 順）のうち inStock が真のものだけで softmax（u0 を含む）。utility = baseUtility + targetSum(utility, segment, category, productId)。分母は id 昇順に足す。
  3. 試験 `testEffectForms`：4つの形の値の表（linear・log・saturate・threshold のちょうど line の値）、scope の "*" と空、sourceKey の置き換え。
  4. 試験 `testProductSharesStockout`：在庫のある3商品の和 + 買わない = 1、1つを欠品にするとその商品が 0 で残りの和が増える、全部欠品なら全部 0、時間帯の長さ 0（開店 12:00）で expectedVisits が 0。GameData は試験の中で手で作る。
- 完成条件：`scripts/test-linux.sh` 合格。

- 共通の決まり：C++17、名前空間 `sm`。標準ライブラリと `src/vendor/json.hpp`（`#include "vendor/json.hpp"`）だけを使う。Windows の見出しを include しない。ソースが ASCII だけなら BOM は要らない（日本語の文字列を書くファイルは UTF-8 BOM 付き）。見出し（`.h`）は司令塔が書いた形を変えない（足りないものがあれば報告に書き、変えない）。
- 試験：doctest。`tests/<名前>_tests.cpp` に `#include "vendor/doctest/doctest.h"` と `TEST_CASE("名前")`。書くのは下の名前の試験だけ（AGENTS.md §3 の6種）。資産のファイルを読むときは `#include "test_paths.h"` の `sm::test::assetsDir()`。
- 確認：`scripts/test-linux.sh` が合格すること（-Werror。全部の試験が通る）。1件ずつ書いて `scripts/test-linux.sh <名前>` で回してから次へ進む。
- やらないこと：担当外のファイルを変えない。コミットしない。
- 進め方：15ターン以内に書き始める。ターンが尽きても書いた分は残す。迷ったら推測で埋めず報告に書く。
