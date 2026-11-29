# GLM の作業員の最後の報告（m3-sweep、glm-5.4、52 ターン）

4件（B22・B23・B26・B28）を依頼のとおり直しました。担当の7ファイル以外は変わっておらず、コミットはしていません。

## 1. 変更したファイル

- **B22** `src/core/competitors.cpp:29-33`・`src/core/competitors.h:14-18`・`tests/competitor_tests.cpp:110-111,126-128`
  - 境目を丸めた後の10円の値で決める形にしました。
  - 表は「raw 99.4」を 98 に直し、「raw 99.6」→ 98、「raw 94.9」→ 95 を足しました。
- **B23** `src/ui/ui_app_view.cpp:1094-1095`
  - `drawFlyer` の説明のコメント2行を `drawCompetitors` の上から `void drawFlyer` の直前へ移しました。差分の削除行と追加行は同じ文字列です。
- **B26** `src/world/state.cpp:44-46`・`src/world/state.h:20-22`・`tests/supply_tests.cpp:310-315`
  - ロットの原価を `order->supplierId.empty() ? unitCost(*p) : order->unitCost` にしました。
  - 仕入れ先 "s01"・原価 0 の発注が届くとロットの原価が 0 になる行を足しました。
- **B28** `src/ui/ui_app_view.cpp:1467-1470`
  - 「案」の列を `suggestFor(row, pickedSupplier(row))` の値で出し、0 以下は「－」のままにしました。

## 2. 実行した確認と結果

| コマンド | 結果 |
|---|---|
| `g++ -std=c++17 -fsyntax-only -Wall -Wextra -Isrc -Isrc/vendor src/core/competitors.cpp src/world/state.cpp` | 合格（出力なし） |
| `g++ -std=c++17 -fsyntax-only -Wall -Wextra -Isrc -Isrc/vendor -Isrc/vendor/imgui src/ui/ui_app_view.cpp` | 合格（出力なし） |
| `scripts/test-linux.sh`（全部） | 44 ケース合格・0 失敗、29772 assertions 合格・0 失敗 |
| `scripts/test-linux.sh testCompetitorProblems` | 1 ケース合格、38 assertions |
| `scripts/test-linux.sh testSupplyInTheWorld` | 1 ケース合格、34 assertions |
| `python3 scripts/check_docs.py` | 0 問題 |
| `git status --short` | 変更は担当の7ファイルだけ |

- BOM はバイトを見る手段が無いため直接は確かめていません。`ui_app_view.cpp` の1行目は差分に無いので、HEAD と同じままです。7ファイルとも CR はありません。
- MSVC のビルド・Actions・PNG の目視はここでは確認していません。

## 3. 未解決のこと・判断に迷ったこと

- **`tasks/m3-sweep/task.md` がこの作業場所に無い**：`tasks/m3-sweep/` 自体が存在しません（未コミットのようです）。本体の checkout の `/home/user/Super/tasks/m3-sweep/task.md` を読むだけしました。表は依頼の4件と一致し、「持ち越すもの」（B3・B9・B19〜B21・B24・B27）には触れていません。
- **B22 の影響範囲が bug の範囲より広い**：決まった規則により、raw 95.0〜99.4 も前は 95〜99 円だったのが 98 円になります。実データでこの範囲に当たる商品があると、競合の窓の PNG の値段が変わります。`competitorPriceAt` は `competitorPrice` を呼ぶだけなので、週ごとの値下げにも同じ直しが効きます。
- **B26 のコメントの文言**：「仕入れ先の無い発注は試験で手で作るもの」とは書きませんでした。依頼の範囲内では確かめられなかったためです。
- **B26 の試験**：要請の行だけ足しました。逆の分岐（仕入れ先なし・原価 0 → 標準の原価）は `testSupplyInTheWorld` にはありません。
- **B26 の未確認点**：他の層で「ロットの原価 0 なら標準の原価」とみなす箇所があるかは、読む範囲の外なので調べていません。
