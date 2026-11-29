# m1-sweep 確認の記録

## 実行した確認
| 日時（UTC） | 版 | コマンド／方法 | 結果 | 備考 |
|---|---|---|---|---|
| 11-29 07:10 | 作業ツリー（R1・R2 の後） | `scripts/test-linux.sh` | 33 件合格 | — |
| 11-29 06:45 | 作業ツリー | `scripts/test-linux.sh`・`check_layers.py`・`ui_app_view.cpp` の構文の確認 | 33 件合格・0 件・通る | B15・B16 の直しを外した版で `testSaveRejectsMismatch`・`testGoalCheck` の新しい行が落ちることを確かめ、戻した |

## 作業員の差分
- `tasks/m1-sweep`（GLM、glm-5.4）：15 ファイル。差分を全部読み、手を加えずに取り込んだ。報告は `tasks/m1-sweep/reports/glm.md`（作業員も B2・B8・B10・B15・B16 で直しを外して落ちることを確かめたと報告）。

## 試験の数
- 新しいテストケースは無い（既存のケースに行を足した）。

## レビュー指摘と対応
| ID | 内容 | 頻度×深刻度＝積 | 判断 | 対応 |
|---|---|---|---|---|
| R1 | B15 の読み手の検査に、正しい保存を通る側の試験が無い（独立 P1） | 2×4＝8 | 直す（試験だけ） | 資金が尽きた終わりの保存は `testSaveRejectsMismatch` の頭で既に読んでいる。期限で終わった保存の保存→再開（hash と終わりの理由）を `testScenarioEnd` に、逆向き（資金が負で終わりの印が無い）の拒みを `testSaveRejectsMismatch` に足した |
| R2 | B10 の今週のチラシ（`flyerNow`）の側の試験が無い（独立 P2） | 2×3＝6 | 直す（試験だけ） | `testCausalCommandBoundaries` に、チラシの週の月曜に同じ商品の実験が `Locked` の行。`flyerNow` の検査を外した版で落ちることを確かめ、戻した |

## 独立レビュー
| 日時（UTC） | 版 | 対象 | 結果 |
|---|---|---|---|
| 11-29 07:05 | 1e75073 | `git diff 9b6460e...HEAD -- src tests scripts`、修正箇所に絞る（Sonnet） | P1 1件・P2 1件（どちらも試験の不足。直しの誤りは無し）。`reviews/claude-20261129-0705-independent.md`。前後の版は一致 |

## 未検証事項
- Windows のビルド・試験・ヘッドレス・場面（Actions、このあと）。
