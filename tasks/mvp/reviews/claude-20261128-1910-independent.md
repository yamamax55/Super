# 独立レビュー（Sonnet、観点1・2・4）

- 対象：`git diff 7387e93 HEAD -- src tests scripts assets ':!src/vendor'`（HEAD = e981293）
- 起動：2026-11-28 19:08 UTC。前後の `git rev-parse HEAD`・`git diff | sha256sum` は一致（e981293、空の差分）。
- 下は報告そのまま。

---

### 指摘

- **[P1] 取引先の最小の数・納期がデータ検査を通らず、0 で割る**（状態：確認済み。コードを読んだだけで、実行はしていません）
  - 対象：`src/core/game_data.cpp:299-335`（`collectProblems`）、`src/sim/game.cpp` の `placeOrder`（`qty % s->minQty`）、`src/sim/autoplay.cpp`（`/ s->minQty`）
  - 発生条件：`assets/products.json` の取引先に `minQty` が 0 以下、または `leadDays` が負の行がある。
  - 影響：`minQty == 0` だと発注とおまかせ発注が整数の 0 除算で落ちます。`leadDays < 0` だと `arriveDay < day` になり、`receiveOrders` が `arriveDay == day` だけを見るため、その発注は払った代金ごと永久に入荷しません。
  - 根拠：`collectProblems` は商品の `basePrice`・`costRate`・`shelfLifeDays`、効果の `target`・`form`・`priorSd` しか見ていません。取引先の `minQty`・`leadDays` と店の `openMinute`・`closeMinute`・`minPriceRatio`・`maxPriceRatio`・`startCash` も未検査です。
  - 確認方法：`testDataValidationCollectsAll` の壊したデータに「`minQty` 0」「`leadDays` -1」を足し、`validateGameData` が列挙することを確かめます（E）。
  - 点数：2×9＝18

- **[P1] 「はじめる」で始めた新しい game が、読めない保存を上書きする**（状態：確認済み。コードを読んだだけです）
  - 対象：`src/ui/ui_app_view.cpp` の `drawTitle`（はじめる）、`advanceGame`、`save()`
  - 発生条件：`auto.json` が壊れている、または版・データの指紋が違うために読めない状態で、「はじめる」を押して 1 日進める。
  - 影響：`advanceGame` が `save()` で `auto.json` を無条件に置き換えます。AGENTS.md §3 の「読めない保存は上書きしない」と、`detail-save-data.md:115` の「上書きしない」に反します。`save()` 直前のコメントには「読めない保存は置き換えない」とありますが、実際の経路では守られていません。版を上げるたびに起きます。
  - 根拠：`startGame(newGame(...))` と `save()` のどちらにも、既存ファイルが読めたかの確認がありません。`hasAutoSave_` は存在を見るだけです。
  - 確認方法：壊した `auto.json` を置いて「はじめる」から 1 日進めたとき、ファイルが変わらないことを確かめます。直し方は、読めなかった保存では自動保存を止めるか、退避して別名で書くかのどちらかです。決めるのは司令塔です。
  - 点数：4×4＝16

- **[P2] 発注と値札の境界の試験が足りない（R）**（状態：確認済み）
  - 対象：`tests/sim_tests.cpp:85-103`（`testOrderValidation`）
  - 発生条件：次のうちどれも試験に無い。
    - 発注額がちょうど資金のときは通り、1 円超えると `NoMoney` になること。
    - `leadDays == 0` の自店（`inhouse`）が、その場で棚に載ること。
    - `minPriceRatio` ちょうど（0.3 倍）が通り、それ未満が `BadValue` になること。
    - `gameOver` の後の命令が `Locked` になること。
  - 影響：資金・在庫の規則の境界が、回帰を検知できません。
  - 確認方法：`testOrderValidation` の表に行を足します。ケースは増やしません。

### 補足（点数が 5 未満、または仕様どおり）
- `recordDay` は、前夜に廃棄した商品が当日の売上行に無いと、`ProductDay::discarded` に載せません（`src/observe/record.cpp`）。日の `waste` には入ります。MVP の画面は商品別の廃棄を見ないので、頻度 3×深刻度 1＝3 で、バグ一覧に載せる程度です。
- `priceSens` が式に入っていない件は、checks.md の M4 と同じで既知です。

### 完成条件ごとの所見
- 本体が警告 0 でビルドできる：判断不可。checks.md に、第 2 波の取り込み後の Windows 実行結果がありません。
- ロジックの試験が合格：部分的に確認済み。checks.md に 11-28 18:55 の `scripts/test-linux.sh` の 13 件合格があります（HEAD の版は未記録）。Windows 側の `tests/run.ps1` は未確認です。
- D・S：`testAdvanceSameSeedSameHash` と `testSaveResumeSameAsContinuous` があります。保存の破損は拒否して元のファイルを変えないことまで見ています。ゲーム終了後の保存→再開は試験にありません。
- 情報の壁：満たしている見込みです。`scripts/check_layers.py` の規則があり、`testBeliefIgnoresTrueParams` もあります。観点 3 は範囲外のため、深くは見ていません。
- ヘッドレス 365 日×種 20：workflow に組まれています（`policy=keep`）。コード上、終了コード 0 のはずですが、Actions での実行結果は未確認です（checks.md は手元の g++ で種 1〜5 まで）。
- 画面（title・desk-day1・game-month）：場面と `checkScene` の検査は実装されています。PNG の目視は未実施です。

### 未検証事項
- 何も実行していません（ビルド・テスト・Actions の結果の確認なし）。
- `docs/` 4 冊の規則の細部との照合は、`day.cpp`・`state.cpp`・`game.cpp` の主な経路に限りました。`why.cpp` は構造だけ見ています。
- `ui_app_view.cpp` の描画部分（約 330 行目以降）は、命令を送る箇所の確認が中心です。
- 毎日 `saveGame` が全履歴を書き直す件は、365 日のとき数 MB になりそうですが、実測していません（推測）。
- `app_main.cpp` は、`--headless` と `--capture-ui` の分岐とその終了コードだけ見ました。
