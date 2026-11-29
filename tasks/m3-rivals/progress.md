# m3-rivals：進み具合

- ブランチ：`ccr-fb1175e3-1lw37w`（main `b9714af` から）。PR #13（下書き）
- 開始時点の既存変更：なし

## 変更ファイル（B1）
- GLM の作業員（`work/glm/m3-rivals`、報告は `reports/glm-worker.md`）：`src/world/rivals.{h,cpp}`、`tests/rival_tests.cpp`、`src/core/competitor_def.h`（3つの欄）、`assets/competitors.json`（欄と c06）
- 司令塔：`src/world/state.h`・`src/world/day.{h,cpp}`（月曜の判断・原因）、`src/world/public.h`（`RivalView`）、`src/core/competitors.{h,cpp}`（開店の前の店・検査）、`src/core/game_data.cpp`（読み込み）、`src/model/demand.cpp`（開いているか）、`src/belief/why.cpp`（競合の効果を分ける）、`src/sim/game.cpp`（初めの状態・保存の版 11・読み手の検査・知らせ・見える状態）、`assets/effects.json`（2行）、試験（`compete_tests.cpp`・`sim_tests.cpp`・`game_data_tests.cpp`）、文書

## 完了工程
1. task.md（方針の表・境界の表・試験の骨組み）
2. GLM の作業員2本（段B の部品と段C のデータ）。1回目はセッションの環境の入れ替わりで途中で止まり（EXIT の印なし）、書きかけのまま同じ依頼で起動し直した（GLM が外したのではない）
3. 組み込み・試験（39 件合格）・変異4件・1年の計測

## 判断と理由
- 「追いかける」の境目の比べを千分率の整数にした（作業員の報告：double では 0.9 + 0.05 が 0.95 より大きくなり、900 の店がちょうど 0.95 で戻らない）。司令塔の手直し。
- 開いているかを原因 `comp.open[k]` にした。見込み（belief）も同じ原因を読むので、開店の前後で同じ式になる。記録に無いときは「初めから開いている店だけ開いている」と読む。
- 競合の特売の効き方（事前の値）は小さめ（`eff_comp_sale_attr` 0.3、`eff_comp_sale_cat` −0.10）。1年の計測で、自店の客数の減りは段B の前と比べて 1% ほど（下の checks）。
- おまかせ発注と値札のゆらぎの方針（ヘッドレスと同じ）では、種によって 91〜244 日目に資金が尽きるが、段B の前（main）でも同じ種で同じように尽きる。釣り合いは段E で見る。

## 未解決
- 段B2：競合の窓に今の指数・今週の特売・開店の予定を出す。「なぜ？」の競合の分の見え方（PNG）。
- 開店の日の客の減りは「なぜ？」では「その他」に入る（`comp.open` は効果ではない）。B2 で見せ方を決める。

## 次の一手
- B1 を push して Actions、独立レビュー（Sonnet）と保存・決定性のレビュー（Opus）。
