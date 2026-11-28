# detailed-design：詳細設計書を固める

- 作成：2026-11-28
- 依頼元：ユーザーの指示「これで良い。詳細設計書を固めて」（商品・競合の案は了承）

## 目的
基本設計 v0.3 の B01〜B17 を、M0〜M2 を実装できる粒度の詳細設計書にする。

## 完成条件
- [x] `docs/detail-world-model.md`（B02・B04・B05・B06・B09・B10 の M1 の分）— 確認：境界の表と S・D・P・R の試験の骨組みがある
- [x] `docs/detail-observation-belief.md`（B07・B08、情報の壁の守り方）— 確認：同上と E の試験
- [x] `docs/detail-save-data.md`（B03・B11・B13）— 確認：保存の欄の一覧、データの形と検査
- [x] `docs/detail-ui.md`（B12）— GLM の下書きを司令塔が確かめる
- [x] `docs/detail-build-test.md`（B14・B15・B16、M0 の手順）— GLM の下書きを司令塔が確かめる
- [x] 5冊と基本設計の照合の指摘を採否して直す（GLM の枠が尽きたため Sonnet で。`reports/claude-crosscheck-20261128.md`）
- [x] 文書の検査が通る — 確認：`python3 scripts/check_docs.py` と Actions

## 対象外
実装。M3 以降の詳細（方針だけ）。Gemini の相談（ユーザーの指示で今は行わない）。
