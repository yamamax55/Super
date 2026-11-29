# m1-goals 確認の記録

## 実行した確認
| 日時（UTC） | 版 | コマンド／方法 | 結果 | 備考 |
|---|---|---|---|---|
| 11-29 06:10 | 作業ツリー | `scripts/test-linux.sh`・`check_layers.py`・`ui_app_view.cpp` の構文の確認 | 32 件合格・0 件・通る | — |
| 11-29 06:12 | 作業ツリー | 手元のヘッドレス（基本 種1・3 で 365 日、因果 種2 で 400 日） | 365 日は completed（期限は 366 日目の閉店の後。2028 年はうるう年）。400 日は 366 日で `scenario_end`、終了コード 0 | — |

## 作業員の差分
- `tasks/m1-goalcheck`（GLM、glm-5.4）：`src/books/goals.{h,cpp}`・`tests/goals_tests.cpp`。差分を全部読み、手を加えずに取り込んだ。報告は `tasks/m1-goalcheck/reports/glm.md`。

## 試験の数
- 新しいテストケースは2件（`testGoalCheck`・`testScenarioEnd`）。

## レビュー指摘と対応
| ID | 内容 | 頻度×深刻度＝積 | 判断 | 対応 |
|---|---|---|---|---|

## 未検証事項
- Windows のビルド・試験・ヘッドレス・場面 `goals-month` の PNG（Actions、このあと）。
