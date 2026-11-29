# 作業：最小二乗の回帰（src/belief/regression.cpp）

- 背景：Super の因果モード（tasks/m2/task.md）の実験の解析に使う。説明の量は多くても 6 列。
- 読むもの：`src/belief/regression.h`（全部。コメントが仕様）、`docs/detail-observation-belief.md` §6.2。
- 担当ファイル：`src/belief/regression.cpp`・`tests/regression_tests.cpp`（新規）。
- やること：
  1. ols：正規方程式 XᵀX θ = Xᵀy をコレスキー分解で解く。分解の途中で、ある列の対角の値が 1e-10 × （XᵀX の対角の最大値）以下になったら、その列を共線として外し（dropped を真、coef・se は 0）、残りの列で最初から解き直す。外す列は、従属した組の中で列の順の最後のもの（コレスキーで最初に小さくなった列がそれに当たる）。n − k < 5 なら ok=false。sigma2 = RSS/(n−k)、se_j = sqrt(sigma2 × (XᵀX)⁻¹_jj)（残した列の逆行列から）。足す順は列と行の順に決める。
  2. twoSidedP：2 × (1 − Φ(|z|))。Φ は std::erfc を使う（0.5 × erfc(−z/√2)）。
  3. 試験 `testRegressionKnownAnswer`：(a) 揺れの無い y = 1 + 2·x1 − 3·x2（20 行）で係数をぴったり（1e-9）取り戻し、se が 0 に近い。(b) x3 = 2·x1 の列を足すと x3 が dropped になり、残りの係数は同じ。(c) 6 行・2 列（n−k=4）で ok=false、7 行で ok=true。(d) twoSidedP(0)=1、twoSidedP(1.959964)≈0.05。
- 完成条件：`scripts/test-linux.sh` 合格。

- 共通の決まり：C++17、名前空間 `sm`。標準ライブラリと `src/vendor/json.hpp` だけ。Windows の見出しを include しない。見出し（`.h`）は司令塔が書いた形を変えない（足りなければ報告に書く）。和は ID の昇順、乱数は `core/rng.h` の鍵つきの引きだけ。日本語の文字列を書くファイルは UTF-8 BOM 付き。
- 試験：doctest。`tests/<名前>_tests.cpp`。書くのは下の名前の試験だけ（AGENTS.md §3 の6種）。本物のデータは `#include "test_paths.h"` の `sm::test::assetsDir()` を `loadGameData` に渡して読む。
- 確認：`scripts/test-linux.sh` が合格すること（-Werror、全部の試験）。1件ずつ書いて `scripts/test-linux.sh <名前>` で回す。`python3 scripts/check_layers.py` が 0 件。
- やらないこと：担当外のファイルを変えない。コミットしない。
- 進め方：15ターン以内に書き始める。ターンが尽きても書いた分は残す。迷ったら推測で埋めず報告に書く。
