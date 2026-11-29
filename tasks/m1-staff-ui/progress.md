# m1-staff-ui 進捗

- ブランチ：`ccr-fb1175e3-1lw37w`（PR #2 のマージ 59579a5 から作り直した）
- 開始時点の既存変更：なし

## 変更ファイル
- データ：`assets/products.json`（カテゴリの `secPerUnit`）、`assets/store.json`（`startStockers`、従業員 10 人、ほかの人の時給 6000→4500）、`assets/effects.json`（`eff_gap_util`）
- core：`game_data.{h,cpp}`（欄の読み込み、初めの配置をレジ＋品出しで検める、`secPerUnit` の検査）
- model：`stocking.{h,cpp}`（新規、GLM の作業員）
- world：`state.h`（品出しの人数、前の日の棚の足りなさ）、`day.cpp`（売れからカテゴリ×時間帯の need、足りなさ、品出しの人件費、原因 `shelf.gap[c]`・`store.stockers[b]`）、`public.h`
- sim：`public.h`・`game.cpp`（`setStockers`、レジ＋品出しで組めるか、保存の版 5）
- ui：`ui_models.{h,cpp}`（`staffModel`）、`ui_app_view.cpp`（人の配置の窓、朝の机のボタン、場面 `staff-day2`）、`scripts/scenes.txt`
- 試験：`stocking_tests.cpp`（新規、GLM）、`staffing_tests.cpp`（品出しの行、従業員 10 人）、`sim_tests.cpp`（S に品出し）、`game_data_tests.cpp`（文言）
- 文書：`docs/versions.md`（save 5）、`docs/detail-world-model.md` §5.2、`docs/detail-ui.md` U2.5

## 完了工程
1. task.md と GLM の依頼文（`tasks/m1-stock`）
2. GLM が `model/stocking` と `testShelfGapBoundaries` を書いた。差分を全部読み、手を加えずに取り込んだ
3. 規則・保存・窓・場面。手元の試験 27 件合格
4. `secPerUnit` の釣り合いを手元で測って決めた（checks.md）

## 判断と理由
- **品出しの持ち方**：案1 品出しを人数でなく「品出しの時間」で持つ／案2 レジと同じく時間帯ごとの人数（採用。窓と命令と検査がレジと同じ形で済む）。
- **足りなさの配り方**：詳細設計の「カテゴリの売れの比で配る」を、時間帯ごとの足りなさをカテゴリの need の比で重みづけて平均する形にした（時間帯をまたいで売れたカテゴリも1つの値になる）。
- **`secPerUnit` の大きさ**：元の値（6〜14 秒）では品出し1人ずつでも足りなさ 0 で、役の意味が無かった。1.5 倍（9〜21 秒）で、初めの配置の足りなさは平均 0.005、品出し 0 人で売上が 44% 減る。2 倍では初めの配置でも足りなさが出た。
- **窓の操作**：「−」「＋」でその場で命令を送る（決定のボタンを置かない）。断られたら理由を窓に出す。

## 未解決
- 遊びの釣り合い（A1 と同じ）：品出しを減らすほうが、60 日で 35 万円ほど得になる（売上の減りが粗利の 3 割弱にしか効かず、賃金のほうが大きい）。競合と評判への効き（空の棚が評判に効くか）を M3 で見直す。

## 次の一手
- A2 は完了（eaa6bd1、Actions run 46217930399 が緑、`staff-day2` の PNG を目視、レビューの R1 を直し、R2・R3 はバグ一覧 B6・B7）。PR #3 のマージはユーザーの指示を待つ。
- 次は段B：チラシと見切り（詳細設計 §5.4・§5.5）。
