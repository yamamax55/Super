# m1-books 進捗

- ブランチ：`ccr-fb1175e3-1lw37w`（PR #5 のマージ 1fc002e から作り直した）
- 開始時点の既存変更：なし

## 変更ファイル
- observe：`obs_log.h`・`record.cpp`（日の行に費用の内訳）
- sim：`game.cpp`（保存の版 8、読み手で内訳の和を検める）
- books：`ledger.{h,cpp}`（新規、GLM の作業員）
- ui：`ui_models.{h,cpp}`（`weekTable`・`monthTable`）、`ui_app_view.cpp`（帳簿の窓のタブ、場面 `game-month` で月の損益を開く）
- 試験：`ledger_tests.cpp`（新規、GLM）、`sim_tests.cpp`（内訳の和が合わない保存を拒む行）
- 文書：`docs/versions.md`（save 8）、`docs/detail-ui.md` U2.7

## 判断と理由
- **月の損益の列**：案1 今月だけ／案2 記録のある月をすべて列にする（採用。月をまたいで比べられる。1年で12列なので窓は横に流す）。
- **費用の内訳の持ち方**：案1 日の行に内訳の欄を足す（採用。帳簿は観測の記録だけから作る：情報の壁）／案2 帳簿が真の世界の結果を読む（壁を越える）。
- **タブの順**：週報・月の損益・日報（設計の順は日報が先）。日報のタブに推移の図があり、描く手順が一番長いので最後に置いた。見る順として不都合があれば入れ替える。
- **GLM**：`books/ledger` と `testLedgerTotals` を回した。差分を全部読み、手を加えずに取り込んだ。

## 未解決
- 月の目標と勝ち負け（段C2）。

## 次の一手
- push して draft の PR を出し、Actions を緑にし、場面 `game-month` の PNG（月の損益のタブ）を目で見る。独立レビュー（Sonnet）。保存の欄を足したので保存・決定性のレビュー（Opus）も並行で。
