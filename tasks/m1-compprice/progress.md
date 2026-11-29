# m1-compprice：進み具合

- ブランチ：作業は `work/e2`（ローカルのブランチ `e2-compprice`、m1-assort の版 `6025f15` から）。m1-assort のマージの後に `ccr-fb1175e3-1lw37w` へ移す。
- 開始時点の既存変更：なし

## 変更ファイル
- GLM の作業員（`work/glm/m1-compprice`、報告は `reports/glm-worker.md`）：`assets/competitors.json`・`src/core/competitor_def.h`・`src/core/competitors.{h,cpp}`・`tests/competitor_tests.cpp`
- 司令塔：`src/core/game_data.{h,cpp}`（読み込み・指紋・検査）、`src/ui/ui_models.{h,cpp}`（`competitorTable`）、`src/ui/ui_app_view.cpp`（窓 `###competitors`・朝の机のボタン・場面 `competitors-day1`）、`tests/game_data_tests.cpp`（行）、`scripts/scenes.txt`、文書（`detail-world-model.md` §7・`detail-ui.md`・`detail-save-data.md`）

## 完了工程
1. task.md・worker-prompt.md
2. GLM の作業員（21 ターン、終了コード 0）。司令塔が差分の5ファイルを全部読み、名前・方針・メモ・指数を CSV と機械で照合した（一致）
3. 読み込み・窓・場面・文書
4. 手元の試験（36 件合格）

## 判断と理由
競合を真の世界にどう入れるか（代わりの案との比べ）：

| 案 | 良い点 | 悪い点 |
|---|---|---|
| A 値段の表だけ。世界に入れない（採る） | 情報の壁・保存・決定性に触れない。小さい。プレイヤーは値決めの物差しを得る | 競合の値段が来店に効かない（M1 は固定なので、効いても定数） |
| B 来店の「外の店」を5店と残りに分け、距離と指数で取り合う（詳細設計 §7 の元の案） | 地区ごと・客層ごとに取り合いが変わる | 表が固定なので、プレイヤーの手で変わるものが無い。来店の式・「なぜ」・見込みを変え、釣り合いを取り直す手間が大きい |
| C B に加え、商品ごとに競合との値段の差を効用に入れる | 「隣より高い品は売れない」が表せる | 競合の値段が固定だと、自店の値段の比と区別できない（同じ原因の言い換えになる） |

- A を採る。B・C は M3 で競合の値段が動くときに意味を持つ。詳細設計 §7 に書いた。
- 表を見るのに費用を取らない（観測の購入と見た日の記録は M3）。M1 は表が変わらないので、一度買えば済み、手間だけが増える。
- 競合の窓は発注・チラシと同じ場所（商品と値札の下）に置き、上の値札と並べて見られるようにした。

## 未解決
- なし

## 次の一手
- m1-assort（PR #10）のマージの後、`ccr-fb1175e3-1lw37w` に移して PR を出す。Actions・`competitors-day1` の PNG の目視・独立レビュー（Sonnet。保存・決定性・情報の壁には触れないので Opus は使わない）。
