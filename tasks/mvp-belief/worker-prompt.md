# 作業：観測の記録と「なぜ？」（src/observe・src/belief）

- 背景：Super の MVP。観測は店長に分かることだけ（本当の係数・期待値・客層ごとの来店は書かない）。「なぜ？」は見立ての係数（初めは prior）で、観測した原因の前日からの変化を、効果ごとの寄与に分ける（順に入れ替える分け方）。
- 読むもの：`src/observe/obs_log.h`・`src/observe/record.h`・`src/belief/beliefs.h`・`src/belief/why.h`・`src/world/day.h`・`src/model/effects.h`・`src/model/demand.h`（全部）、`docs/detail-observation-belief.md` の §1〜§4。
- 担当ファイル：`src/observe/obs_log.cpp`・`src/observe/record.cpp`・`src/belief/beliefs.cpp`・`src/belief/why.cpp`・`tests/belief_tests.cpp`（新規）。
- やること：
  1. obs_log.cpp：summary・causesOf（day で探す）。
  2. record.cpp：recordDay は DaySummary（rain・maxTemp・weekend・payday は result.causes から、customers、revenue、grossMargin = revenue − cost、waste、costs = labor+utilities+rent、cashEnd = afterClose.cash）、ProductDay（result.sales の商品ごと。discarded は result.discards から）、DayCauses（result.causes そのまま）を足す。
  3. beliefs.cpp：initialBeliefs は observable の効果だけ、mean=priorMean、sd=priorSd。believedCoefs は mean の表。
  4. why.cpp：explainCustomers：day と day−1 の DaySummary と DayCauses が無ければ available=false。値は customers の合計。見立ての係数で、客層×地区×時間帯の expectedVisits の合計を「原因の表 x」から作る関数 f(x) を用意し、x を day−1 の原因から始めて、visit_rate と store_attraction の効果（id 順）ごとに、その効果の原因（sourceKey）の値だけを day の値に替え、そのたびの ln f の差をその効果の寄与にする。logOther = ln(now/previous) − Σ寄与。0 の寄与は外す。label は効果の label。explainProductUnits も同じ形で、値はその商品の sold の合計、f(x) は Σ_s Σ_b（客層の来店の見込み × categoryRate × share × unitsPerBuyer）（在庫は両方の日とも「ある」とみなす）。対象の効果は visit_rate・store_attraction・category_rate（その商品のカテゴリ）・utility（その商品）。
  5. 試験 `testWhyResidualSums`：GameData を手で作り（客層1・地区1・カテゴリ1・商品2・効果2：雨の visit と price の utility）、ObsLog に2日分を手で入れて、Σ寄与 + logOther = ln(now/previous) がぴったり（1e-9）、原因が同じ日どうしなら寄与が 0 で全部が「その他」、前の日が無ければ available=false。
- 完成条件：`scripts/test-linux.sh` 合格。

- 共通の決まり：C++17、名前空間 `sm`。標準ライブラリと `src/vendor/json.hpp` だけ。Windows の見出しを include しない。見出し（`.h`）は司令塔が書いた形を変えない（足りないものは報告に書く）。和は ID の昇順、乱数は `core/rng.h` の鍵つきの引きだけ（`docs/detail-world-model.md` §3.5 の鍵の表）。
- 試験：doctest。`tests/<名前>_tests.cpp`。書くのは下の名前の試験だけ。本物のデータは `#include "test_paths.h"` の `sm::test::assetsDir()` を `loadGameData` に渡して読む。
- 確認：`scripts/test-linux.sh` が合格すること（-Werror、全部の試験）。1件ずつ書いて `scripts/test-linux.sh <名前>` で回す。
- やらないこと：担当外のファイルを変えない。コミットしない。
- 進め方：15ターン以内に書き始める。ターンが尽きても書いた分は残す。迷ったら推測で埋めず報告に書く。
