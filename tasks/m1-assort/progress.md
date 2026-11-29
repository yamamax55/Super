# m1-assort：進み具合

- ブランチ：`ccr-fb1175e3-1lw37w`（main `de67622` から。先頭に `ba6c3c8` の M1 の完了の確認の記録）
- 開始時点の既存変更：なし

## 変更ファイル
- データ：`assets/products.json`（カテゴリの `slots`、15品の `startShelved: false`）
- core：`src/core/game_data.{h,cpp}`（`CategoryDef.slots`・`ProductDef.startShelved`、検査）
- world：`src/world/state.{h,cpp}`（`offShelf`・`onShelf`）、`src/world/public.h`（`VisibleStore.offShelf`）、`src/world/day.cpp`（営業の選択の集合と見切りから外す）
- sim：`src/sim/public.h`・`src/sim/game.cpp`（`setShelved`・`NoRoom`、初めの在庫、実験の `Locked`、保存の版 10）、`src/sim/autoplay.{h,cpp}`（棚に無い商品を頼まない）
- ui：`src/ui/ui_models.{h,cpp}`（`ProductRow.shelved`・`OrderRow.shelved`・`shelfUse`・`NoRoom` の文）、`src/ui/ui_app_view.cpp`（商品と値札の窓の枠と「置く」「外す」、発注の窓、チラシの候補、場面 `assort-day2`）
- 試験：`tests/assort_tests.cpp`（新）、`tests/game_data_tests.cpp`・`tests/sim_tests.cpp`（行）
- 文書：`docs/versions.md`・`docs/detail-world-model.md`・`docs/detail-ui.md`・`docs/detail-save-data.md`、`scripts/scenes.txt`

## 完了工程
1. task.md（境界の表・試験の骨組み・代わりの案との比べ）
2. データ・読み込み・検査
3. 世界・命令・保存
4. 画面・場面
5. 手元の試験（35 件合格）、変異の確かめ（2件）、粗利の計測

## 判断と理由
- 外した商品の在庫は裏に残し期限で廃棄（task.md の表の案 A）。特別な処分の規則が要らず、置き直せる。
- 外した印を「外した集合」で持つ。既定（空）で全部が棚にあり、今までの世界の試験が変わらない。
- 枠は売り場でなくカテゴリごと。データに売り場（Department）の階層が無く、要件 F02 も「売り場（カテゴリ）ごと」。
- 初めに外す品は各カテゴリの id が最後の1品（高めの品が多い）。初めの粗利は全部を置くより約8%低いが、一番安い品と入れ替えると全部を置くより高くなる（640 万 対 632 万）。「安い品を外して高い品を置く」がプレイヤーの見つけられる手になる。一番安い品を外す案は、もやし・豆腐・鶏むねが棚に無い店になり不自然なので採らない。
- 発注と値札は棚に無い商品にもできる（置く前に仕入れておける）。設計書の「品揃えに無い商品は `Unknown`」から変えた（detail-ui.md の表は次の文書の更新でまとめて直す → 未解決）。
- `tools/import_products.py` は `secPerUnit` の頃から products.json に追いついていない（`slots`・`startShelved` も出さない）。CI で使っていないので今回は直さない（バグ一覧 B19）。

## 未解決
- detail-ui.md §3.3 の `SetPrice` の「品揃えに無い商品は `Unknown`」の行。
- 商品の効用がみな同じなので、品揃えの選びが値段だけで決まる（M3・M5 で商品ごとの好みを入れるまで）。

## 次の一手
- Actions を緑にし、`assort-day2` の PNG を目視し、独立レビュー（Sonnet）と保存・決定性のレビュー（Opus）。
