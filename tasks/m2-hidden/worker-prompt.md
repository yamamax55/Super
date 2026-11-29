# 作業：隠れた出来事とそのデータ（src/world/hidden.cpp・assets）

- 背景：Super の因果モード（tasks/m2/task.md）。隠れた原因は真の世界の中だけで効き、観測には出ない（情報の壁、AGENTS.md §1）。値は種と日から作り直す。
- 読むもの：`src/world/hidden.h`（全部。コメントが仕様）、`src/world/true_params.cpp`・`src/core/rng.h`・`src/observe/record.cpp`・`assets/effects.json`・`assets/products.json`（日配 chilled の商品の id）、`docs/detail-world-model.md` §3.4 と §8 の表の最後の3行。
- 担当ファイル：`src/world/hidden.cpp`（新規）、`assets/events.json`（新規）、`assets/effects.json`（行を足す）、`src/world/true_params.cpp`（囮の効果の本当の係数を 0 に）、`src/observe/record.cpp`（`hidden.` で始まる原因を記録から除く）、`tests/hidden_tests.cpp`（新規）。
- やること：
  1. hidden.cpp：見出しのとおり。loadHiddenEvents は events.json の各行の欄（id・source・effectId・from・to・chance・duration・products）を読み、id の順に並べる。検査：id の重なり、source が "hidden." で始まらない、from/to と chance が両方ある・両方無い、chance が 0〜1 の外、duration < 1、[p] の source で products が空。問題は problems に足す。hiddenCausesOf は、固定の窓は day が窓の中なら値 1。確率の出来事は d = day−duration+1 .. day の各日で uniform(seed,"hidden",id,d) < chance なら始まりとし、一番遅い始まりの日の商品（[p] の source のとき）で値 1。activeHiddenEffects は値 1 の出来事の effectId（重なりを除き id 順）。
  2. events.json：`{"events":[{"id":"hid_construction","source":"hidden.construction","effectId":"eff_construction_visit","from":40,"to":70},{"id":"hid_tv","source":"hidden.tv[p]","effectId":"eff_tv_util","chance":0.03,"duration":3,"products":[日配 chilled の商品の id を全部]}]}`。
  3. effects.json に4行足す（id の順で並ぶ位置に）：eff_construction_visit（target visit_rate、source hidden.construction、form linear、prior −0.25・0.08、observable false、label「近くで工事をしていると客が減る」）、eff_tv_util（utility、scopeCategories ["chilled"]、source "hidden.tv[p]"、linear、prior 0.8・0.3、observable false、label「テレビで紹介された品が売れる」）、eff_decoy_parking（visit_rate、source hidden.decoy_parking、linear、prior −0.2・0.1、observable false、label「近くの駐車場が閉まると客が減る」）、eff_decoy_school（category_rate、scopeCategories ["snack"]、source hidden.decoy_school、linear、prior 0.3・0.1、observable false、label「学校の行事の日は菓子が売れる」）。
  4. true_params.cpp：id が "eff_decoy_" で始まる効果の本当の係数は 0（囮は何にも効かない）。
  5. record.cpp：DayCauses に写すとき、名前が "hidden." で始まる原因を除く（評判を表示値にしている所の近くで）。
  6. 試験 `testHiddenEventsDeterministic`（tests/hidden_tests.cpp）：本物の events.json を読み問題 0 件、固定の窓の境目（39・40・70・71 日）、同じ種・同じ日なら同じ値、確率の出来事の値の日数がおおよそ chance × duration × 日数（365 日で、0.03×3×365≈33 の前後 15〜60 日）、壊した行（chance と from の両方）で問題が出る、囮の効果の本当の係数が 0（makeTrueParams）。
- 完成条件：`scripts/test-linux.sh` 合格（ほかの試験も全部）。

- 共通の決まり：C++17、名前空間 `sm`。標準ライブラリと `src/vendor/json.hpp` だけ。Windows の見出しを include しない。見出し（`.h`）は司令塔が書いた形を変えない（足りなければ報告に書く）。和は ID の昇順、乱数は `core/rng.h` の鍵つきの引きだけ。日本語の文字列を書くファイルは UTF-8 BOM 付き。
- 試験：doctest。`tests/<名前>_tests.cpp`。書くのは下の名前の試験だけ（AGENTS.md §3 の6種）。本物のデータは `#include "test_paths.h"` の `sm::test::assetsDir()` を `loadGameData` に渡して読む。
- 確認：`scripts/test-linux.sh` が合格すること（-Werror、全部の試験）。1件ずつ書いて `scripts/test-linux.sh <名前>` で回す。`python3 scripts/check_layers.py` が 0 件。
- やらないこと：担当外のファイルを変えない。コミットしない。
- 進め方：15ターン以内に書き始める。ターンが尽きても書いた分は残す。迷ったら推測で埋めず報告に書く。
