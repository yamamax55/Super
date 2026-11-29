# 独立レビュー（Sonnet、観点1・2・4）

- 対象：`git diff 683d6c7...HEAD`（ff5237c）
- 前後の版・差分の値は一致（報告の先頭）
- 下は報告そのまま。

---

## 実行前後の確認
- 始め：HEAD `ff5237cb11c7bcdbc701f2615013f5ec203f2578`、`git diff | sha256sum` = `e3b0c442...b855`（作業ツリーの差分が空のハッシュ）
- 終わり：同じ（変更なし）。ファイルは変更していません。

### 指摘
- **[P2] シナリオ設定の検証（collectProblems の新規行）に E の試験が無い**（状態：確認済み）
  - 対象：`src/core/game_data.cpp:397-403`（months<1、目標が負など）
  - 発生条件：`scenarios.json` に months 0 や負の目標を書く。
  - 影響：検証行が効くことを守る試験が無い。ただし現状のデータは正しく、積は 5 未満と見る。
  - 根拠：`tests/` に scenario の検証を呼ぶケースが無い。`testScenarioEnd` は正常なデータだけ読む。
  - 確認方法：既存のデータ検証の表に「months=0」「goalWasteRatePct 負」を足す。足さずバグ一覧でもよい。
- **[P2] 導入コメントの崩れ**（状態：確認済み）
  - 対象：`src/ui/ui_app_view.cpp:1803-1804`（`booksMonthFirst_` と `booksGoalsFirst_` の行）。`booksMonthFirst_` のコメントが 2 行目の末尾に残っている。
  - 振る舞いには影響しないため、体裁。直さずバグ一覧でもよい。

上記以外の P0・P1 は見つかりませんでした。

### 見た範囲と確かめたこと
- **`closeMonth` の呼び出し順**：`recordDay` の後に呼ぶので、月末日の summary が記録済みで `complete` になる。`dateOfDay(world.day).day != 1` は、日の締めの後に world.day が進んでいる前提。`testScenarioEnd` (a) の「30 日目の朝に 4 月が締まる」と整合する。
- **資金が尽きた日と期限が同じ日**：`gameOver` が先に立つので、期限の判定は `return` で飛ばされる。`gameEnd` も `cash<0` を `CashOut` にする。境界の表どおり。
- **期限の月数**：`monthResults` は記録の完了月を数える。`ObsLog` に刈り込みは無く、開始日は 4/1 なので初月が欠けない。365 日の運転は期限の前に終わり、366 日目の閉店後に `scenario_end`（checks.md の手元の実行と一致）。
- **ヘッドレス**：`scenario_end` は Won・Lost のどちらでも終了コード 0。違反の判定（負の在庫、`gameOver` でない負の資金）は変わらない。
- **`checkGoals` の境界**：ちょうど目標で達成、売上 0 の廃棄率、days 0 が仕様どおり。`testGoalCheck` が表で覆っている。
- **`testScenarioEnd`**：1 回だけの通知、勝ち・負け（資金ちょうどと 1 円不足）、期限後に日が進まないこと、資金切れの優先を覆っている。
- **保存・再開**：`gameOver` は既存の保存に含まれる。終わりの理由は `gameEnd` が資金と目標から作るので、保存を変えない判断と矛盾しない。決定性・情報の壁は担当外のため深く見ていません。

### 完成条件ごとの所見
- 判定の境界（R）：満たしている。`testGoalCheck` が境界を網羅。
- 月の結果が 1 回だけ付き、期限で勝ち・負けが決まる（R・P）：満たしている。`testScenarioEnd` の (a)(b)(c)。
- 保存→再開（S）：判断不可。`testSaveResumeSameAsContinuous` を読んでおらず実行もしていない。実装上は記録から作り直すので成立する見込み。
- 目標のタブ：判断不可。場面 `goals-month` の PNG は未確認。コードは存在し、場面検査（2 か月が締まったか）も入っている。
- Windows のビルド・試験・ヘッドレス：判断不可。Actions の結果待ち。

### 未検証事項
- ビルド・テストは実行していません（レビューの制約）。Windows のビルド・試験・preview の結果と PNG の目視は未確認。
- `testSaveResumeSameAsContinuous` が新規コードの経路を通るかは読んでいません。
- 情報の壁・決定性の詳細は別担当のため確認していません。
