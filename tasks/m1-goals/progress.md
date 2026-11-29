# m1-goals 進捗

- ブランチ：`ccr-fb1175e3-1lw37w`（PR #6 のマージ 683d6c7 から作り直した）
- 開始時点の既存変更：なし

## 変更ファイル
- データ：`assets/scenarios.json`（新規。規則の指紋に入る）
- core：`game_data.{h,cpp}`（`ScenarioDef`、読み込みと検査）
- books：`goals.{h,cpp}`（新規、GLM の作業員）
- sim：`public.h`・`game.cpp`（`GameEnd`・`monthResults`・`monthSoFar`、月が締まった朝の判定と知らせ、期限の終わり）
- headless：`headless_cli.cpp`（`end: scenario_end`）
- ui：`ui_models.{h,cpp}`（`goalsModel`）、`ui_app_view.cpp`（帳簿の「目標」のタブ、朝の机の終わりの文、場面 `goals-month`）、`scripts/scenes.txt`
- 試験：`goals_tests.cpp`（新規、GLM）、`scenario_tests.cpp`（新規）
- 文書：`docs/basic-design.md` B09、`docs/detail-ui.md` U2.7、`docs/detail-build-test.md`（ヘッドレスの終わり）

## 判断と理由
- **月の結果と終わりの理由を保存するか**：案1 保存の欄にする（版を上げる）／案2 持たずに、観測の記録と資金から作り直す（採用）。月の結果は締まった月の帳簿の合計の判定なので、記録が同じなら同じ結果になる。終わりの理由も、資金が負なら資金が尽きた、そうでなければ資金と目標の比べ合いで一意に決まる。保存の欄が増えず、読み手の検査も要らない。
- **期限で終えるか**：要件 F17 の「期限までの目標」と、シナリオ (4)「自由な経営（1年）」に合わせ、期限の朝に終える。ヘッドレスは `scenario_end`（終了コード 0）。
- **目標の値**：種1 の4月（粗利 6.44 百万、客数 801/日、廃棄の率 0.68%）を見て、少し背伸びの値にした。期限の資金 12 百万は種1 の1年（15.2 百万）と種3（8.2 百万）の間。
- **GLM**：`books/goals` と `testGoalCheck`。差分を全部読み、手を加えずに取り込んだ。

## 未解決
- シナリオは1つだけ（選ぶ画面は無い）。借入（立て直しの手）は後の段。

## 次の一手
- push して draft の PR を出し、Actions を緑にし、場面 `goals-month` の PNG を目で見る。独立レビュー（Sonnet）。処理の順（月の締め・終わりの判定）を変えたので、保存・決定性のレビュー（Opus）も並行で。
