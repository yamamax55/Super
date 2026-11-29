# 保存・決定性・情報の壁のレビュー（Opus、観点3）

- 対象：`git diff 5bf6f45...HEAD -- src tests assets`（始め e22bcb9、終わり ccedfda：間は司令塔のレビューの記録だけのコミット）
- 下は報告そのまま。

---

## 始めと終わりの状態

- 始め：`git rev-parse HEAD` = `e22bcb9ae372332a96daa034ff2866ef8135dff9`、`git diff | sha256sum` = `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`（空の差分）
- 終わり：`git rev-parse HEAD` = `ccedfdaf412583875310f2401ca80713aa4cc6e4`、`git diff | sha256sum` = `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`
- **HEAD がレビューの途中で変わりました。私が動かしたものではありません。** 足されたのはコミット `ccedfda Record the independent review of the staffing stage` の1つで、変わったのは `tasks/m1-staff/reviews/claude-20261129-0215-independent.md`（+55行）だけです。`git diff e22bcb9 ccedfdaf -- src tests assets` は空でした。レビューの対象（`5bf6f45...HEAD -- src tests assets`）の中身は、始めと終わりで同じです。私はファイルの編集も、git への書き込みも、ビルドやテストの実行もしていません。

## 指摘

観点3（保存→再開・決定性・情報の壁）に P0 と P1 はありません。P2 が2件あります。

- **[P2] 保存を読むとき、レジの人数に上限の検査が無い。大きな値を書いた保存では `minStaffNeeded` の総当たりが止まらない**（状態：確認済み。コードを読んで確かめた。実行はしていない）
  - 対象：`src/sim/game.cpp:374-378`、`src/world/state.cpp:98-124`
  - 発生条件：保存の `world.registers` を、例えば `[1000000000, 0, 1000000000]` に書き換え、`stateHash` も計算し直した保存を読む（`tests/sim_tests.cpp` の `rewrittenSave` で作れる）。
  - 影響：読み手が検めるのは `reg[b] >= 0` と `staffable` だけです。`count <= staffCount` の検査は `setRegisters` にしかありません（`game.cpp:290`）。`minStaffNeeded` のループは `x01`・`x02` が `min(n0,n1)`・`min(n0,n2)` まで回り、9:00〜21:00 ではおよそ n² 回になるので、読み込みが事実上止まります。人数の和 `x012+…+r2` は `int` で、あふれる恐れもあります。
  - 根拠：`staffable` を呼ぶ前に上限で切っていません。このコードは「書き換えた保存は読み手自身の検査で拒む」方針で、`testSaveRejectsMismatch` がその前提で書かれています。
  - 確認方法：読み手で `reg[b] > data.store.staffCount` を先に拒む。`testSaveRejectsMismatch` の表に1行足す（registers を staffCount+1 に書き換えた保存が拒まれること）。点数の目安は頻度1（手で書き換えた保存だけ）です。

- **[P2] 新しいゲームでは通る始めの配置が、保存を読むときには拒まれることがある（データの検査が読み手の検査より緩い）**（状態：確認済み。今のデータでは起きない）
  - 対象：`src/core/game_data.cpp:339-351`、`src/sim/game.cpp:166-175, 186-190, 376-378`
  - 発生条件：`store.json` が次のどちらかのとき。
    - `openMinute`・`closeMinute` が15分の倍数でない。
    - `startRegisters` が各値は `0..staffCount` に収まっていても、組めない。例：`[8,8,8]` で `staffCount` 8 だと `minStaffNeeded` が 8 を超える。
  - 影響：`newGame` は検めずにその配置で始めます。読み手は `validHours`（15分刻み）と `staffable` で検めるので、作った保存が読めなくなり、保存→再開（S）が壊れます。
  - 根拠：`collectProblems` が検めるのは、開店・閉店の範囲と `startRegisters` の `0..staffCount` だけで、刻みと組めるかどうかを見ていません。今のデータ（540・1260・`[2,3,2]`、最少で5人）では起きません。
  - 確認方法：`collectProblems` に、15分の倍数であることと `minStaffNeeded(startRegisters, 始めの時間帯の長さ, maxHoursPerDay) <= staffCount` を足すか、データの検査の試験（E）に1行足す。データを変えない限り起きないので、頻度は1です。

### 問題が無いと確かめた点

- **保存→再開**：新しい欄はどれも、書く側と読む側で揃っています。
  - 世界の欄：`reputationCarry`・`openMinute`・`closeMinute`・`registers`（`game.cpp:114-116`・`367-378`）。
  - 観測の日の行：`waitMinutes`・`waitedTooLong`（`game.cpp:125-126`・`399`）。
  - `stateHash` は `saveBody` 全体の hash なので、`reputationCarry` を含みます。
  - 小数は nlohmann の最短で元に戻る表記で書かれ、読み直した値を書き直しても同じ字になります。読むときの hash の照合はそのまま通ります。
  - `testSaveResumeSameAsContinuous` は、初めと違う営業の時間とレジの人数で保存し、20日目の時点で `reputationCarry` が 0 でない状態を保存→再開し、続けて10日回した後の hash が同じことを確かめています。
  - 保存の版は 4 に上げ、`docs/versions.md` に予約の行があります。
- **決定性**：
  - 待ちすぎの引きは `poissonDraw(expected, seed, "wait", "<segment>//<band>", day)` で鍵がつき、ほかの引き（`visit`・`sale`・`weather`）と目的の名前が重なりません。レジ0人の時間帯は引かずに全員を数えるので、引く順には依りません。
  - 足す順は客層の ID の順で、整数の和です。
  - `reputationCarry` は `trunc` と引き算だけで決まり、評判が 0 か 1000 で切られても持ち越しは (−1, 1) に収まります。
  - B1 の `priceSens` はデータの固定値で、真の世界と見立てが同じ `targetSum` を通ります。
  - 真の係数は `normal(seed, "coef", e.id, 0)` で効果の ID ごとに引くので、効果を3つ足しても、既存の効果の真の係数は変わりません。
  - 営業の時間は、`dayCauses` の `store.hours[b]` と `runBusinessAndClose` の `worldBandHours` で同じ値を使っています。
- **情報の壁**：
  - 我慢の真の係数（`eff_wait_tol`）と `baseWaitTolerance` が使われるのは `world/day.cpp` の中だけです。
  - 観測に入るのは結果だけです。日ごとの平均の待ちは、観測できるレジを通った客の数とレジの人数だけで決まります。ほかは待ちすぎた数、`wait.over_rate`、`store.hours[b]`・`store.registers[b]`（店長が決める値）です。
  - `rep.gap` は `record.cpp:57-61` で星の値から計算し直されるので、内側の評判（0〜1000）は漏れません。
  - `hidden.*` は消されたままです。
  - `VisibleStore` に足したのは、店の配置とデータの定数だけです。
  - `world/state.cpp` から `model/demand.h` を読むのは層の規則で許されています。`belief/` と `ui/` から `world/` の内部を読む箇所は増えていません。
  - 記録に残る点（指摘ではない）：`waitedTooLong ÷ wait.over_rate` から、その日の来た客（`kRegisterShare` を掛ける前）がちょうど分かります。レジ0人の時間帯では、その時間帯の来た客の数が分かります。前から観測できた `customers` ≒ 0.9 × 来た客 と比べて、新しく分かる隠れた係数はありません。task.md の「来た客は全員待ちすぎ（取りこぼし）」を観測に出す設計どおりです。

## 完成条件ごとの所見（観点3に関わるものだけ）

- 初めの配置と違う人数・時間で保存→再開して同じ（S）：満たしている。`testSaveResumeSameAsContinuous` に営業の時間とレジの人数を変える行があり、評判の持ち越しも hash で見られています。手元と Actions での実行結果は確かめていません。
- 決定性の制約（`draw(seed,"wait",客層/時間帯,day)`、客層の ID の順）：満たしている（`day.cpp:149-156`）。
- 情報の壁の制約（我慢の真の係数は world/ の中だけ、観測は結果だけ）：満たしている。
- そのほかの完成条件（観点1・2・4）：この担当の範囲の外なので、判断していません。

## 未検証事項

- テスト・ビルド・ヘッドレス・preview は実行していません（読むだけの担当のため）。上の P2 の止まり方も、コードを読んで確かめただけです。
- MSVC と glibc で `std::exp` が同じ値を返すかは見ていません。決定性は同じ環境の中で見ています。
- `belief/why.cpp`・`whatif.cpp` の説明と見積もりの式に、営業の時間とレジ0人がどう効くかは観点2の範囲なので、深くは読んでいません。壁に関わる include と入力だけを確かめました。
- `docs/basic-design.md` B01.1 の本文は読んでいません。壁の規則は AGENTS.md §1 と `scripts/check_layers.py` の規則で照らしました。
