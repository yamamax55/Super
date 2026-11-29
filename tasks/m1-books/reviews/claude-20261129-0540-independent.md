# 独立レビュー（Sonnet、観点1・2・4）

- 対象：`git diff 1fc002e...HEAD`（882306d）
- 前後の版・差分の値は一致（報告の先頭）
- 下は報告そのまま。

---

## 実行前後の確認
- 開始時：`git rev-parse HEAD` = 882306d52649caad14fe67b068d0d88c2536e919、`git diff | sha256sum` = e3b0c442…b855（空の差分）
- 終了時：同じ値（HEAD と diff のハッシュは一致。ファイルは変更していない）
- 対象：`git diff 1fc002e...HEAD`。観点1・2・4を見た。観点3は別担当。

### 指摘

- **[P2] 週報の境界（7日未満・ちょうど14日・前の週なし）を確かめる試験がない**（状態：確認済み）
  - 対象：`src/ui/ui_models.cpp` の `weekTable`（新規の部分）、`tests/` に該当ケースなし
  - 発生条件：記録が7日未満、ちょうど14日、15日以上、記録が飛び飛び（欠けた日がある）のとき。
  - 影響：`task.md` の境界の表の「週報」行（7日に満たなければある日だけ、前の週が無ければ前の列は空、14日あれば両方7日）が、どの試験にも載っていない。`testLedgerTotals` は `ledgerTotals` と `monthLedgers` だけを見ている。`weekTable` は窓に出る数字を決めるので、R の境界に当たる。範囲の端 `last-6`・`last-13`・`last-7` を1つずれて書いても検出できない。
  - 根拠：`weekTable` は `ledgerTotals(obs, last-6, last)` と `ledgerTotals(obs, last-13, last-7)` を呼び、`before.days > 0` で2列目を足す。コードを読んだ限り境界は正しい。`tests/*.cpp` に `weekTable`・`monthTable` を呼ぶものはない（grep 済み）。
  - 確認方法：`ledgerTotals` と同じ `logOf` で、7日・14日・3日の記録から `weekTable` を作り、列の数と各列の `days` 行を確かめる。`ui_models.cpp` が Linux の試験に入るかは未確認。入らなければ、週の範囲の決め方を `books/ledger` の関数に出してそちらで試験する。
  - 点数の目安：頻度2×深刻度3＝6。ただし将来の変更に対する備えなので、直すか `bug-list` に載せるかは司令塔が決める。

- **[P2] 月の損益の列の名が月だけで年がなく、13か月目から重複する**（状態：推測）
  - 対象：`src/ui/ui_models.cpp` `monthTable`（`std::to_string(m.month) + "月"`）
  - 発生条件：ゲームが12か月を超えて続いたとき。ヘッドレスは 365 日回し、5月1日が30日目なので、4月始まりで365日を超えると「4月」の列が2つ並びうる。
  - 影響：どちらの年の4月か区別できない。数字は合っていて、見分けだけの問題。
  - 根拠：`MonthLedger` は `year` を持つが、列の名に使っていない。ゲームの最大日数は未確認なので推測とした。
  - 確認方法：400日の記録で `monthTable` の `columns` を見る。
  - 点数の目安：頻度2×深刻度2＝4（5未満なので `bug-list` 行き）。

指摘はこの2件だけ。P0・P1 は見つからなかった。

### 確認した範囲と、問題なしと判断した点
- `ledgerTotals`：両端を含み、`toDay<fromDay` と記録なしは全部0になる。`customers` は `long long` に足している。
- `monthLedgers`：月の末日までのループは、月が変わる日で止まる。開始日が月の途中でも、記録のない月は出ない。`complete` は `log.summary(lastDay)` で決まる。`testLedgerTotals` の期待値（30435・5160・29406・27402・10045・10955・16120・5090）を手で足して照合し、合っていた。
- 読み手の検査（`game.cpp`）：版7の保存は版の検査で拒まれる。内訳の和が `costs` と合わない保存を拒む。`testSaveRejectsMismatch` の `cost-parts.json` は `days[0][13]`（人件費）をずらす。事前に `advance` で1日分の記録を作ってあるので `days[0]` が存在する。checks.md に、読み手の検査を外すとこの行が落ちる確認が書いてある。
- `record.cpp` は `costs = labor+utilities+rent+flyer` で、内訳との和は常に一致する。保存の書き側と読み側の欄の順（13〜16）は同じ。
- 情報の壁：帳簿は `ObsLog` の欄だけから作っている。`books/ledger.h` が include するのは `core/calendar.h` と `observe/obs_log.h` だけ。
- 窓：`BeginTabBar`・`BeginTabItem` の `End` は、早期 return の経路も含めて対になっている。`booksMonthFirst_` は一度使うと下ろす。場面の検査（`game-month` で「4月」が先頭の列かを見る）を足してある。
- 登録：`scripts/test-linux.sh` は `src/books/*.cpp` と `tests/*.cpp` を glob で拾う。`ledger_tests.cpp` も拾われる。`tests/run.ps1` と `build-app.ps1` の登録は未確認。
- 試験の数：新しいケースは1件（`testLedgerTotals`）で、段の上限3件以内。

### 完成条件ごとの所見
- 範囲の合計・月の区切り（R）：満たしている。`testLedgerTotals` が端・空・欠けた日・月をまたぐ・月の途中から始まる場合を網羅している。
- 費用の内訳を持ったままの保存→再開、和が合わない保存を拒む（S・E）：満たしている。版8と読み手の検査がある。`testSaveRejectsMismatch` に1行足してある。`testSaveResumeSameAsContinuous` が緑かは、checks.md の「30件合格」の記載による。
- 帳簿の窓のタブ：判断不可。`game-month` の PNG の目視は未実施（checks.md も未検証と記載）。コード上は、月の損益のタブを開く仕組みと、場面の検査がある。
- Windows のビルド・試験・ヘッドレス 365日×種20：判断不可（Actions、未実施）。

### 未検証事項
- ビルドと試験の実行（レビュー担当は実行しない決まり）。`g++` の構文、`test-linux.sh` の30件合格、Windows の結果は、checks.md の記載を信じるしかない。
- `tests/run.ps1`・`build-app.ps1` の登録方法（glob かどうか）。
- 帳簿のタブの描画（タブ分けで日報の推移の図が使える高さ。`avail.y` を TabBar の前に取っているため、図の高さがタブ1行分ほど大きく見積もられる可能性）。PNG の目視で確かめること。
- ゲームの最大日数（P2 の2件目の前提）。
- 観点3（決定性・情報の壁の作り）は担当外のため見ていない。
