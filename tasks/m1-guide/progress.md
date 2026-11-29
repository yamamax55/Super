# m1-guide 進捗

- ブランチ：`ccr-fb1175e3-1lw37w`（PR #7 のマージ f6f2e32 から作り直した）
- 開始時点の既存変更：なし

## 変更ファイル
- データ：`assets/scenarios.json`（`guidance` の札5枚）
- core：`game_data.{h,cpp}`（`GuideStep`、読み込みと検査）
- sim：`public.h`・`game.cpp`（札の進み、`guide`・`acknowledgeGuide`・`closeGuide`、命令が通ったときの印、保存の版 9）
- ui：`ui_app_view.cpp`（朝の机の札、`desk-day1` の場面の検査）
- 試験：`guide_tests.cpp`（新規）
- 文書：`docs/versions.md`（save 9）、`docs/detail-ui.md` U5

## 判断と理由
- **進みの置き場所**：案1 画面の状態（設計 U5.1 の `GuidanceProgress`）／案2 sim が持ち、命令が通ったところで印を付ける（採用）。U-09 の決定（保存に入れる）に合わせるには sim が持つほうが素直で、印の付け方を窓ごとに書かずに済み、ロジックの試験で確かめられる。
- **机の見せ方**：済みでない一番上の札だけ本文とボタンを出す。5枚全部の本文を出すと机の知らせが押し出されるため。
- **GLM に回さなかった理由**：命令の中の4か所と保存に少しずつ触れる変更で、切り出すと手間のほうが大きい。

## 次の一手
- push して draft の PR を出し、Actions を緑にし、場面 `desk-day1` の PNG を目で見る。独立レビュー（Sonnet）。保存の欄を足したので保存・決定性のレビュー（Opus）も並行で。マージした後、M1 の完了判定（完成条件・バグ一覧の見直し・ヘッドレス）。
