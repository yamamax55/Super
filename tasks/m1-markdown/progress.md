# m1-markdown 進捗

- ブランチ：`ccr-fb1175e3-1lw37w`（PR #3 のマージ 170104b から作り直した）
- 開始時点の既存変更：なし

## 変更ファイル
- データ：`assets/effects.json`（`eff_markdown_scale`）
- core：`game_data.cpp`（的 `markdown_scale`）
- world：`state.h`（`markdown`）、`day.{h,cpp}`（`sellMarkdown`、`ProductSale::markdownSold`）、`public.h`
- observe：`obs_log.h`・`record.cpp`（`markdownSold`）
- sim：`public.h`・`game.cpp`（`setMarkdown`、保存の版 6）
- ui：`ui_models.{h,cpp}`（`markdownSoldLastDay`）、`ui_app_view.cpp`（商品と値札の窓の見切りの欄、場面 `markdown-week`）、`scripts/scenes.txt`
- 試験：`markdown_tests.cpp`（新規）、`sim_tests.cpp`（S に見切り）
- 文書：`docs/versions.md`（save 6）、`docs/detail-world-model.md` §5.4、`docs/detail-ui.md` U2.3

## 完了工程
1. task.md（境界の表）
2. 規則・保存・窓・場面。手元の試験 28 件合格
3. 手元の計測（checks.md）

## 判断と理由
- **見切りの率の置き場所**：案1 商品ごと／案2 カテゴリごと（採用。設計の B06 の「カテゴリごと。商品ごとに直せる」の前半だけ。商品ごとに直すのは要る場面が出てから）。
- **`markdownScale` の持ち方**：案1 データの固定値／案2 隠れた係数として効果の表に置く（採用。設計 §5.4 のとおり。真の係数は効果の ID の鍵で引くので、ほかの係数は変わらない）。的 `markdown_scale` は `targetSum` から呼ばれず、`sellMarkdown` だけが読む。
- **GLM に回さなかった理由**：規則の本体が `day.cpp` の閉店の流れの中にあり、切り出すと分ける手間のほうが大きい（30 行ほど）。

## 未解決
- 自動の手は見切りをしない（基本の比べ合いを変えないため）。見切りを使うと 60 日で資金が 90 万円ほど増えるので、遊び手が使う前提の釣り合いは M1 の完了判定で見直す。

## 次の一手
- push して draft の PR を出し、Actions を緑にし、場面 `markdown-week` の PNG を目で見る。レビュー（独立・保存と決定性）を並行で行う。
