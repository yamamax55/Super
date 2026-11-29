# 独立レビュー（Sonnet、観点1・2・4）

- 対象：`git diff 5bf6f45...HEAD`（e22bcb9）
- 前後の版・差分の値は一致（報告の先頭）
- 下は報告そのまま。

---

## 独立レビュー m1-staff（観点1・2・4。観点3は対象外）

- 始め・終わりとも `git rev-parse HEAD` = e22bcb9ae372332a96daa034ff2866ef8135dff9、`git diff | sha256sum` = e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855（空の差分の値で、一致。ファイルは変更していない）。
- 対象：`git diff 5bf6f45...HEAD` の src・tests・assets・docs と tasks/m1-staff の task.md・progress.md・checks.md を全部読んだ。ビルドと試験は実行していない。

### 指摘

- **[P1] S1（評判の持ち越しと町の並みへの戻り）に G の試験が無い**（状態：確認済み）
  - 対象：`src/world/day.cpp`（評判の `reputationCarry` の行）、`assets/effects.json` の `eff_rep_return`、`tests/`
  - 発生条件：S1 は checks.md で頻度×深刻度＝30（積5以上）。AGENTS §3・§6 は、積5以上の不具合に再発防止の G を1ケース求める。
  - 影響：持ち越しを外す、または `trunc` を `round` に戻すと、評判が毎日の丸めで動かない不具合が静かに戻る。差分で変わった既存の1行は `world_day_tests.cpp` の `emptyState.reputation == fullState.reputation` だけで、持ち越しも戻りも見ていない。
  - 根拠：`grep reputationCarry|rep.gap|eff_rep_return tests` が 0 件。新規の `testStaffingRules`（(c) の `wait.over_rate` の確認）は評判の動きを見ていない。保存の S は `reputationCarry` を `stateHash` 経由で含むので、保存→再開では守られている。
  - 確認方法：`world_day_tests` の既存ケースに行を足す（新しいケースは足さない）。例：1日の動きが 1点未満（`1000×delta` が 0.4 など）の状態を2〜3日回し、評判が変わること。`move = carry + 1000×delta`・`trunc`・`carry = move − step` の境界（負の側、切り詰め 0 と 1000）も同じ表に入れる。直す前の版で落ちることを確かめる。

- **[P2] 読み込みの検査が、人数の上限を調べる前に `staffable`（4重ループ）を呼ぶ**（状態：確認済み。コードを読んだ。実行はしていない）
  - 対象：`src/sim/game.cpp` の `loadGame` の `registers` の検査（約 375〜379 行）、`src/world/state.cpp` の `minStaffNeeded`
  - 発生条件：保存の `registers` に非常に大きな値（例 2000000000）が入っている（手編集・破損）。`setRegisters` は `count > staffCount` を先に弾くが、`loadGame` はそれをしない。
  - 影響：`minStaffNeeded` の x012〜x12 の4重ループが `min(n)` 回まで回り、読み込みが実質止まる。`registers[b] > staffCount` を先に弾けば防げる。頻度は低い（積約 5 の境）。振る舞いの不足に当たるので P2。
  - 確認方法：`loadGame` の人の配置の検査に `reg[b] > data.store.staffCount` を足す（1行）。試験は E か P の既存ケースに「大きな人数の保存を拒む」行を足す程度でよい。

- **[P2] データ検査が、開店・閉店の妥当性と初めのレジの配置が組めるかを見ていない**（状態：確認済み）
  - 対象：`src/core/game_data.cpp` の `collectProblems`
  - 発生条件：`store.json` の `openMinute`・`closeMinute` が 15 分刻みでない・範囲外、または `startRegisters` が `staffCount` と `maxHoursPerDay` では組めない（各時間帯 ≤ staffCount でも、例：`[8,8,8]`）。
  - 影響：`newGame` は通るが、その世界の保存は `loadGame` の `validHours`・`staffable` で拒まれる。遊んで保存した後に読めない保存になる。現在の `assets` は組める（[2,3,2] は5人で足りる）。差し替えデータでだけ起きる。
  - 確認方法：`collectProblems` に `validHours` と同じ範囲の検査と `minStaffNeeded ≤ staffCount` を足し、E のデータ検証の既存ケースに1行足す。

### 完成条件ごとの所見（task.md）
- アーラン C の既知の値・ρ≥1・c=0・時間 0（R）：満たしている。`testErlangCBoundaries` に c=2・a=1（1/3）、M/M/1、c=0、a=c、a=0、`bandWait` の端（overflow・到着 0・時間 0・上限での切り）がある。式は `erlangC` のコードと一致すると手で確かめた。
- 命令と規則の境界・人件費の額・レジ 0 人は売れ 0（R）：満たしている。`testStaffingRules` が `minStaffNeeded` の境界（ちょうど 8 時間、1 時間超過、時間 0 の帯、開店 0:00）、命令の BadValue・TooLarge・受理、レジ 0 人の売れ 0 と `wait.over_rate`＝1 を確かめている。人件費の式は `world_day_tests` の `testSaleBoundaries` が見ている。
- B1：`priceSens` の効き（G）：満たしている。`testEffectForms` に、`segmentScale` あり（1.5倍）、客層が一覧に無い（倍率なし）、ほかの的、の行がある。
- 初めの配置と違う人数・時間で保存→再開して同じ（S）：満たしている。`testSaveResumeSameAsContinuous` に `setBusinessHours`・`setRegisters` を足し、`stateHash` 一致と再開後 10 日の一致を見ている。
- Windows のビルド・試験・ヘッドレス・場面（Actions）：判断不可。checks.md も「このあと」としている。新規 `.cpp` は `tests/run.ps1` が `*.cpp` を glob するので登録漏れは無い。
- 初めの配置での1年の損益が MVP から大きく離れない：記録上は満たしている（種1 16.04M 対 MVP 15.02M など。checks.md の手元の実行。再実行はしていない）。
- 追加の所見（P1 の件）：S1 の修正（評判の持ち越し・`eff_rep_return`）は task.md の範囲外の追加。G が無いため、上の P1 を直すまで完了としない。

### 確認した範囲（問題なし）
- 命令の順序と検査：`setRegisters` は `count > staffCount` を先に判定し、`staffable` へ進む。`setBusinessHours` は試しの状態で検査する。
- `validHours` と詳細設計 §5.2 の範囲（開店 0〜720、閉店 1020〜1440）が一致。開店 0:00 は朝 12 時間になり、レジがあれば TooLarge。
- `day.cpp` の客数・待ち・待ちすぎの流れ：レジ 0 人は購入をせず在庫が減らない。`wait.over_rate` は評判の動きと同じ日に使われる。`poissonDraw` の鍵は `"wait"`・客層・時間帯・日で、客層 ID 順に足す。
- 人件費：開店時間が短い日の人件費は、レジの人の時間を含めて世界の時間で計算される。
- 保存：`reputationCarry`・開店・閉店・`registers` と日の行の待ちの欄が保存・読み込み・`stateHash` に入っている。

### 未検証事項
- 実行（ビルド・`scripts/test-linux.sh`・ヘッドレス・Actions）は一切していない。
- 観点3（情報の壁・決定性・`belief/` への影響。`rep.gap` を表示値から作る点、`wait_tolerance` の的を `belief` が拾うかを含む）は範囲外なので見ていない。
- 遊びの釣り合い（progress.md の未解決：競合が無い間はレジを減らすほうが得になりやすい）は、設計判断として読んだだけで、数値は再確認していない。
- `minStaffNeeded` の総当たりが、人が帯をまたいで受け持つ組み合わせの最小値を取りこぼさないか、設計の想定（帯の丸ごと受け持ち）に沿って読んだ。形式的な証明はしていない。
