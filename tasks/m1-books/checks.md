# m1-books 確認の記録

## 実行した確認
| 日時（UTC） | 版 | コマンド／方法 | 結果 | 備考 |
|---|---|---|---|---|
| 11-29 05:35 | 作業ツリー | `scripts/test-linux.sh`・`check_layers.py`・`ui_app_view.cpp` の構文の確認 | 30 件合格・0 件・通る | 読み手の内訳の検査を外した版で `testSaveRejectsMismatch` の新しい行が落ちることを確かめ、戻した |

## 作業員の差分
- `tasks/m1-ledger`（GLM、glm-5.4）：`src/books/ledger.{h,cpp}`・`tests/ledger_tests.cpp`。差分を全部読み、手を加えずに取り込んだ。報告は `tasks/m1-ledger/reports/glm.md`。

## 試験の数
- 新しいテストケースは1件（`testLedgerTotals`）。保存の拒みは既存のケースに行を足した。

## レビュー指摘と対応
| ID | 内容 | 頻度×深刻度＝積 | 判断 | 対応 |
|---|---|---|---|---|

## 未検証事項
- Windows のビルド・試験・ヘッドレス・場面 `game-month` の PNG（Actions、このあと）。
