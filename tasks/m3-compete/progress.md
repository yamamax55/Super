# m3-compete：進み具合

- ブランチ：`ccr-fb1175e3-1lw37w`（main `bc76a1a` から。M3 の計画の PR #12 と同じブランチ）
- 開始時点の既存変更：なし

## 変更ファイル
- データ：`assets/competitors.json`（`districtKm`・`baseAttraction`）、`assets/town.json`（客層の `distCoef`）、`assets/effects.json`（`eff_comp_price_attr`）
- core：`src/core/competitor_def.h`・`src/core/competitors.{h,cpp}`（`competitorStartWeight`・`homeWeight`・`competitorShareProblems`）、`src/core/game_data.{h,cpp}`（読み込み・的 `comp_attraction`・検査）
- model：`src/model/effects.{h,cpp}`（`[k]` の置き換え）、`src/model/demand.{h,cpp}`（来店の割合の式）
- world：`src/world/day.cpp`（原因 `comp.price_move[k]` = 0）
- 試験：`tests/compete_tests.cpp`（新）、`tests/game_data_tests.cpp`（行）
- 文書：`docs/detail-world-model.md`・`docs/detail-save-data.md`

## 完了工程
1. task.md（境界の表・試験の骨組み・作りの選び）
2. データ・式・検査・原因
3. 手元の試験（37 件合格）・変異の確かめ・M1 との一致の計測

## 判断と理由
- 競合の効き目を「初めからの値段の動き」で表し、「家で済ませる」の重みを初めの値で合わせる（task.md の表の案 A）。初めの割合が隠れた係数に依らず、段A だけでは世界の結果が変わらない。
- 原因は ln（指数の比）にし、効果の形は linear にした。初めは log の形で書いたが、記録に原因が無いとき（手で作った記録・古い記録）に値 0 が ln(1e-6) になり、競合が極端に強くなる。原因の側で対数を取れば、無い原因は「動きなし」になる。
- 競合の距離と基準の重みは、自店の初めの割合が「外の店」の 14〜67% を5店が占める程度になるよう決めた（客層と地区で違う。若い単身・駅前が一番多い）。仮の値。

## 未解決
- なし（段B で値段を動かし、「なぜ」に競合の分を出す）

## 次の一手
- Actions、独立レビュー、マージ。その後に段B（競合の AI）。
