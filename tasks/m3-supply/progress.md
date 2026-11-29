# m3-supply：進み具合

- ブランチ：作業は `work/d`（ローカルの `m3-supply-d`、段C の版 `f633eb1` の上）。main（`3717959`）に移して PR を出す。

## 変更ファイル
- GLM の作業員（`work/glm/m3-supply`、報告は `reports/glm-worker.md`）：`src/core/supply.{h,cpp}`・`assets/supply.json`・`tests/supply_tests.cpp`
- 司令塔：`src/core/game_data.{h,cpp}`（仕入れ先の倍率・2つ目の仕入れ先・supply.json の読み込みと検査）、`assets/products.json`（s05・s06・altSupplier）、`src/world/state.{h,cpp}`（発注の仕入れ先と原価、ロットの原価）、`src/world/public.h`（`OrderView`）、`src/sim/public.h`・`src/sim/game.cpp`（発注の命令・`NoSupply`・保存の版 12・読み手の検査・知らせ）、`src/sim/autoplay.{h,cpp}`（安い仕入れ先・欠品の切り替え）、`src/ui/ui_models.{h,cpp}`（`SupplierChoice`）、`src/ui/ui_app_view.cpp`（発注の窓・場面 `supply-day61`）、試験（`supply_tests.cpp` の `testSupplyInTheWorld`・`sim_tests.cpp`・`game_data_tests.cpp`）、文書

## 判断と理由
- 作業員の `supply.h` が `core/game_data.h` を読んでいたので、`game_data.h` からも読むと互いに読み合いになる。`supply.h` に `Yen` の別名だけを置いた（司令塔の手直し）。データの鍵を `supplierId` から `supplier` に直した（商品の表に合わせる）。
- 2つ目の仕入れ先の倍率：初めは 0.95・0.93（安いが遅い）にしたが、おまかせ発注がいつも2つ目を選び、1年の資金が 1270 万 → 2210 万円に増えすぎた。1.05・1.04（ふだんは少し高い控え）に直した。値上げ（1.15）や欠品のときに切り替える価値が出る。
- おまかせ発注は、その日の原価が安いほうの仕入れ先（欠品でない方）を選ぶ。主な仕入れ先の値上げの間だけ控えに替わる。
- 出来事は表の予定どおり（task.md の案 A）。

## 未解決
- 値札のゆらぎの方針（ヘッドレスと同じ）では、種 2・5 が 214 日目に資金切れ（欠品の間に問屋へまとめて頼んだ後、月末の家賃が重なる）。値札を動かさない方針では種 1〜3 とも1年もつ。段E で釣り合いを見る。

## 次の一手
- main に移して PR、Actions、`supply-day61` の目視、独立レビュー（Sonnet）と保存のレビュー（Opus）。
