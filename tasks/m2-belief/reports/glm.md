## 報告：見立ての更新と「もし〜なら」（src/belief）

`scripts/test-linux.sh` は合格しました（17 件中 17 件、3390 の確認すべて）。`python3 scripts/check_layers.py` だけは実行できていません（承認が必要と出て止まった）。MSVC のビルド・試験はここでは動かしていません。

### 1. 変更したファイル

- `src/belief/beliefs.cpp` — `beliefsFrom`（`src/belief/beliefs.cpp:25`）と `certaintyLabel`（`:69`）を足しました。`initialBeliefs`・`believedCoefs` はそのままです。
  - 先頭のコメントは「MVP: the priors only, no updates yet」だと実態と合わなくなるので書き換えました。
  - 日本語の文字列（3つのラベル）があるので UTF-8 BOM を付けました。
- `src/belief/expectation.cpp`（新規） — `expectedProductUnits`。`why.cpp` の `expectedUnits` と同じ式、同じ足し方です。
- `src/belief/whatif.cpp`（新規） — `whatIfPrice`（`src/belief/whatif.cpp:30`）。
- `tests/whatif_tests.cpp`（新規） — `testBeliefUpdateOrderFree`（`tests/whatif_tests.cpp:121`）と `testWhatIfDeterministic`。

見出し（`.h`）は変えていません。`tests/run.ps1` は `tests/*.cpp` を全部拾うので登録は不要です。

### 2. 実行した確認と結果

| コマンド | 結果 |
|---|---|
| `scripts/test-linux.sh testBeliefUpdateOrderFree` | 合格（1 件、51 の確認） |
| `scripts/test-linux.sh testWhatIfDeterministic` | 合格（1 件、32 の確認） |
| `scripts/test-linux.sh` | 合格（17 件中 17 件、3390 中 3390） |
| `python3 scripts/check_layers.py` | **未実行**（承認が必要） |
| `git status --short` | 変更 1、新規 3（上の 4 ファイルだけ） |
| `git diff` | `beliefs.cpp` だけ。1 行目に BOM がある |

- **check_layers.py の代わり**: 規則を読み比べただけです。新しい 3 ファイルの include は `belief/`・`core/rng.h`・`model/`・`observe/obs_log.h` と標準ライブラリだけなので、違反 0 件のはずです。
- **順に依らないことの確認**: 依頼にあった「A・B を [A,B] と [B,A] で」だけでは、よくある値（0.25・0.5・1・2）は和がちょうどになるので、並べ替えを消しても試験は通りません。そこで、和の順で答えが 3e-8 違う値の組も試験に入れました。
- **試験の効き確認**: 一時的に `beliefs.cpp` の並べ替えを無効にしたところ、その確認だけが失敗しました（51 中 1 失敗）。そのあとファイルを元に戻し、全部の試験を通し直しました。
- **BOM**: `git diff` の 1 行目で確認しました。ほかの 3 ファイルは ASCII だけです（日本語なし）。

### 3. 未解決のこと・判断に迷ったこと

**依頼に足した動作**

- **推定の並べ順**: id が同じ推定が複数あるときは、effectId、次に se で順を決めました。id だけだと入力の順に残るためです。
- **sd 0 の行**: 動かさないだけでなく、`evidence` の数も 0 のままにしました。取り込みは起きていないと扱っています。
- **`expectedProductUnits`**: 存在しない商品には 0.0 を返します。見出しに書き方がありません。

**依頼にないので入れていない備え**

- **b が NaN・無限の推定**: 無視しません。se ≤ 0（NaN を含む）だけを無視します。b が NaN の推定を渡すと行の mean が NaN になります。取り込む側（`adoptEstimate`）で有限な値を保証する必要があります。
- **basePrice が 0 以下**: 保護なしです。データ検証 (`src/core/game_data.cpp:311`) で拒まれるためです。

**依頼が書いていない確認を試験に足しました**

- `testWhatIfDeterministic` に、同じ値段なら units が同じで marginDiff が 0 であること（設計書 §7 の「比べる2つの施策で同じ係数の組を使う」）を入れました。
- 同じ試験に、sd を全部 0 にした見立てでは幅が閉じて `expectedProductUnits × 7` に一致することを入れました。`expectedProductUnits` 自体の確認はこれだけです。
- 同じ試験に、`log.causes` の最後の日が読まれることを入れました。

**設計書・見出しと実装の食い違い（直していません）**

- `src/belief/beliefs.h:2` のコメント「MVP: the priors only, no updates yet」が古くなりました。
- 設計書 §5 は「在庫は見込みの中でも減らす」「廃棄・欠品の見込み」を読み込みの欄に挙げています。依頼と見出しは「在庫ありとみなす」で、売れた数・売上・粗利だけです。
- 設計書 §3 の `stance`（`NotEffective` は係数 0）と `evidence` の一覧は、見出しでは `int evidence`（数）になっています。`NotEffective` は実装していません。

**未検証**

- 100ms 以内という目標（設計書 §5）は測っていません。計れるコマンドが許されていないためです。
- `whatIfPrice` は `log.causes.back()` を読みます。`ObsLog` の「day order」という注記を前提にしています。
- `certaintyLabel` の試験は書いていません（依頼の一覧にありません）。
- この環境の Edit ツールは、先頭の BOM を含む文字列を照合できませんでした。`beliefs.cpp` を部分編集したあとは、BOM が残っているか見てください。
