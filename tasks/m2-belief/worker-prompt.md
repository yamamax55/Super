# 作業：見立ての更新と「もし〜なら」（src/belief）

- 背景：Super の因果モード（tasks/m2/task.md）。見立ては、事前の分布と、取り込んだ推定から正規分布どうしの更新で作る。「もし〜なら」は見立ての係数を 32 組引いて幅を出す。本当の係数は読まない（情報の壁）。
- 読むもの：`src/belief/beliefs.h`・`src/belief/expectation.h`・`src/belief/whatif.h`・`src/belief/why.cpp`（期待値の式の作り方の手本。`expectedUnits` の関数）・`src/model/demand.h`・`src/core/rng.h`・`src/observe/obs_log.h`（全部）、`docs/detail-observation-belief.md` §3・§5。
- 担当ファイル：`src/belief/beliefs.cpp`（beliefsFrom・certaintyLabel を足す。initialBeliefs と believedCoefs は今のまま）、`src/belief/expectation.cpp`・`src/belief/whatif.cpp`・`tests/whatif_tests.cpp`（新規）。
- やること：
  1. beliefsFrom：initialBeliefs の行に、revealedEffects の効果（data.effects にあり、observable が偽のもの）をその prior で足し、effectId の順に並べる。evidence を effectId ごとに、精度の和で更新する（mean = (mean/sd² + Σ b/se²) / prec、sd = 1/√prec、evidence に数を入れる）。sd が 0 の行（prior が sd 0）は更新しない。和は evidence の id の順で足す（順に依らない）。
  2. certaintyLabel：見出しのとおり（UTF-8 の文字列定数。ファイルは BOM 付き）。
  3. expectedProductUnits：why.cpp の expectedUnits と同じ式（客層の id 順、地区・時間帯の expectedVisits、categoryRate、productShares（そのカテゴリの全商品を在庫ありとみなす）、unitsPerBuyer）。
  4. whatIfPrice：log.causes の最後の日の原因を写し、"price.ratio[<productId>]" を currentPrice/basePrice と newPrice/basePrice に置き換えた2つの表を作る。k = 0..31 で、各効果（beliefs の行）の係数を mean + sd × z（z = normal(beliefSeed, "whatif", "<effectId>/<k>", 0)。normal は core/rng.h）にした Coefs を作り、expectedProductUnits × 7 を今と新しい値段で出す。売上 = 単位 × 値段、粗利 = 単位 × (値段 − round(basePrice × costRate))。32 本を並べ替えて 10%（4番目）・50%（16番目）・90%（29番目、0 始まりの添字 3・15・28）。marginDiff は組ごとの差を並べ替える。
  5. 試験 `testBeliefUpdateOrderFree`（tests/whatif_tests.cpp に置く）：推定 A・B を [A,B] と [B,A] で渡して同じ mean・sd（1e-12）、1つも渡さなければ prior のまま、se ≤ 0 は無視、revealed の隠れた効果が行に加わり observable な効果を二重に足さない。GameData は手で作る。
  6. 試験 `testWhatIfDeterministic`：本物のデータと、手で作った ObsLog（1日分の原因の表）で、同じ入力から同じ結果、値上げで unitsNew.p50 < unitsNow.p50、p10 ≤ p50 ≤ p90、beliefSeed を変えると幅が変わりうる（同じでなくてよい。ここは確かめない）、ObsLog が空なら available=false。
- 完成条件：`scripts/test-linux.sh` 合格。

- 共通の決まり：C++17、名前空間 `sm`。標準ライブラリと `src/vendor/json.hpp` だけ。Windows の見出しを include しない。見出し（`.h`）は司令塔が書いた形を変えない（足りなければ報告に書く）。和は ID の昇順、乱数は `core/rng.h` の鍵つきの引きだけ。日本語の文字列を書くファイルは UTF-8 BOM 付き。
- 試験：doctest。`tests/<名前>_tests.cpp`。書くのは下の名前の試験だけ（AGENTS.md §3 の6種）。本物のデータは `#include "test_paths.h"` の `sm::test::assetsDir()` を `loadGameData` に渡して読む。
- 確認：`scripts/test-linux.sh` が合格すること（-Werror、全部の試験）。1件ずつ書いて `scripts/test-linux.sh <名前>` で回す。`python3 scripts/check_layers.py` が 0 件。
- やらないこと：担当外のファイルを変えない。コミットしない。
- 進め方：15ターン以内に書き始める。ターンが尽きても書いた分は残す。迷ったら推測で埋めず報告に書く。
