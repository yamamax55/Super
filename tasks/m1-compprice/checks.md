# m1-compprice：確認の記録

## 手元（Linux）
| 日時 | 版 | 確認 | 結果 |
|---|---|---|---|
| 2026-11-29 | 未コミット（`work/e2`） | `scripts/test-linux.sh`（全部） | 36 件・22,987 の確かめ、合格 |
| 2026-11-29 | main `aebdf2c` に移した版 | `scripts/test-linux.sh`（全部）・`check_docs.py`・`check_layers.py`・窓の構文 | 36 件・22,998 の確かめ、合格。問題 0 |
| 2026-11-29 | 未コミット | `competitors.json` の名前・方針・メモ・指数を `assets-src/competitors.csv` と照合 | 5店とも一致 |
| 2026-11-29 | 未コミット | `ui_app_view.cpp` の構文（g++ と ImGui のヘッダー） | 通った |

## 作業員の差分
- GLM の作業員が作った5ファイル（新規）。司令塔の手戻りなし。報告の「JSON の構文解析は未実行」は司令塔が確かめた（読み込みの試験が通る）。

## 新しい試験の区分（AGENTS.md §3）
- `testCompetitorProblems`（E：データの検査。値段の丸めの境界の表を同じケースに入れた）。読み込みと検査の集め方は `testDataValidationCollectsAll` の行。

## レビュー指摘と対応（版 `98ce6ed`）
- 独立レビュー（Sonnet、観点1〜4。保存・乱数・処理順・情報の壁に触れないので Opus は使わない）：[`reviews/claude-20261129-0943-sonnet.md`](reviews/claude-20261129-0943-sonnet.md)。前後の版と差分のハッシュは一致。

| 指摘 | 頻度×深刻度＝積 | 扱い |
|---|---|---|
| 100 円の境目で値段が逆転する（raw 99.6 → 100 円、raw 100 → 98 円） | 2×1＝2 | バグ一覧 B22 |
| `drawFlyer` の説明のコメントが `drawCompetitors` の上に残る | 1×1＝1 | バグ一覧 B23 |
