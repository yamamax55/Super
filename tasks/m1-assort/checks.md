# m1-assort：確認の記録

## 手元（Linux）
| 日時 | 版 | 確認 | 結果 |
|---|---|---|---|
| 2026-11-29 | 未コミット | `scripts/test-linux.sh`（全部） | 35 件・22,948 の確かめ、合格 |
| 2026-11-29 | 未コミット | 変異：営業の棚の絞りを外す → `testOffShelfNotSold` が落ちる | 3 か所で落ちた（戻した） |
| 2026-11-29 | 未コミット | 変異：読み手の枠の検査を緩める → `testSaveRejectsMismatch` が落ちる | `shelf-over.json` で落ちた（戻した） |
| 2026-11-29 | 未コミット | `check_docs.py`・`check_layers.py`・`ui_app_view.cpp` の構文 | 問題 0 |
| 2026-11-29 | 未コミット | 粗利の計測（30 日・おまかせ発注・種 1〜10 の平均） | 初めの品揃え 5,807,438／全部置く 6,317,351／一番安い品と入れ替え 6,397,675（月の粗利）。客数は変わらない（806 人／日） |

## 新しい試験の区分（AGENTS.md §3）
- `testShelvedBoundaries`（R）、`testOffShelfNotSold`（R）。S は既存の `testSaveResumeSameAsContinuous` に、E は `testDataValidationCollectsAll`、保存の拒みは `testSaveRejectsMismatch` に行を足した。
