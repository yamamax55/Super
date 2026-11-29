# 独立レビュー（Sonnet、観点1・2・4）

- 対象：`git diff 59579a5...HEAD`（1ead517）
- 前後の版・差分の値は一致（報告の先頭）
- 下は報告そのまま。

---

## 独立レビュー m1-staff-ui（観点1・2・4。観点3は対象外）

- 始め：`git rev-parse HEAD` = `1ead517d10175ca2d94473f5c02eb3aa229fffab`、`git diff | sha256sum` = `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`（空の差分）
- 終わり：どちらも同じ値で、`git status --short` も空。ファイルは変更していません。
- ビルドとテストは実行していません（レビュー規則）。

### 指摘

- **[P2] 保存の読み込みで、新しく足した検査の行が `testSaveRejectsMismatch` にない**（状態：確認済み）
  - 対象：`src/sim/game.cpp:396-405`（`loadGame` の `counted` と `staffable`）、`tests/sim_tests.cpp:229-236`
  - 発生条件：保存の `stockers` が負、`registers + stockers` が `staffCount` を超える、`shelfGapPrev` が未知のカテゴリか 0 以下・1 超の値を含む、のいずれか。
  - 影響：この版で足した拒否の分岐が試験で守られていません。分岐が壊れても落ちません。前の段（m1-staff）の P2 では、同じ種類の検査に行を足して閉じています（`huge-registers.json`）。
  - 根拠：`tests/` で `stockers` と `shelfGapPrev` を grep すると、`sim_tests.cpp` の S と `staffing_tests.cpp` の正常系しか出ません。拒否の行はありません。
  - 確認方法：`bad[]` に次の行を足します。
    - `j["world"]["stockers"] = {-1,0,0}`
    - `{6,0,0}`（レジと合わせて `staffCount` 超）
    - `j["world"]["shelfGapPrev"] = {{"no_such_cat",0.5}}`
    - `{{"<実在のカテゴリ>",1.5}}`
  - 点数：頻度 1 × 深刻度 4 ＝ 4。AGENTS.md §6 の規則では積が 5 未満なので `tasks/bug-list.md` 行き。ただし E の試験の欠けを P1 以上とする規則を字義どおりに読めば P1 で、その場合は上の 4 行を足せば閉じます。
  - 補足：同じ箇所で `registers[b] + stockers[b]` は int の足し算で、両方が `INT_MAX` 近くだとオーバーフローします。保存を手で書き換えた場合だけで、頻度は 1 です。直さなくてよいと思います。

- **[P2] 新しい検査 `secPerUnit < 0` と `startStockers` の形・負数・合計に、データ検証の試験の行がない**（状態：確認済み）
  - 対象：`src/core/game_data.cpp:337-341`（`secPerUnit` の検査）、`:359-364`（`startRegisters + startStockers` の検査）、`tests/game_data_tests.cpp:32-41`
  - 発生条件：`secPerUnit` が負、`startStockers` が負か長さ違い、`startRegisters + startStockers` が `staffCount` を超える。
  - 影響：既存の試験は `startStockers` を 0 にして、文言を直しただけです。足した検査は一度も通りません。
  - 根拠：`tests/game_data_tests.cpp:37` で `startStockers` を 0 に固定しています。`secPerUnit` の負数を入れる行はありません。
  - 確認方法：`testDataValidationCollectsAll` の `shifted` の SUBCASE に、`categories[0].secPerUnit = -1` と、`startRegisters[0] = staffCount - 1` かつ `startStockers[0] = 2` の行を足し、問題の一覧に出ることを見ます。
  - 点数：頻度 1 × 深刻度 3 ＝ 3。バグ一覧行き。

実装そのものの欠陥は見つかりませんでした。次を読んで確かめています。
- `model/stocking.cpp` の式は task.md の境界の表どおりです。売れ 0 なら 0、品出し 0 で売れがあれば 1、cap = need で 0、負の入力は 0 として扱います。足す順はカテゴリの ID 順（map の順）で、時間帯の順に固定されています。
- `day.cpp` は、前日の `shelfGapPrev` を今日の原因 `shelf.gap[c]` に入れ、営業後に今日の `stockers` で次の日の分を作り直します。キーがない日は `targetSum` が 0 として扱うので、欠けた原因は 0 になります。
- 人件費は `registers + stockers` の人時で数えています。`staffModel` の `laborToday` は `day.cpp` の式と同じです。
- `staffable` は、時間帯ごとのレジ＋品出しが `staffCount` を超えないかを先に見てから、`minStaffNeeded` の探索に入ります。`setRole`・`setBusinessHours`・`loadGame` の3か所が同じ関数を使っています。
- 保存の版は 5 に上がり、`docs/versions.md` に行があります。`saveBody` に `stockers` と `shelfGapPrev` が入っているので `stateHash` にも入り、S の試験が実効的です。
- 窓の列挙の並び替え（`Staff` を `Experiments` の前に挿入）は、`kCausalWindowCount = 3` が末尾3つ（実験・もし〜なら・仮説の図）を指すままなので破綻しません。`desk-day1` では `Staff` を閉じ、`staff-day2` では `Products`・`Orders` と並べて開きます。`kRects` は `Books` と同じ位置ですが、`staff-day2` では `Books` が閉じているので重なりません。
- 新しい `.cpp`・`.h` の登録は不要です（`tests/run.ps1` と `test-linux.sh` はディレクトリを列挙します）。

### 完成条件ごとの所見
- 棚の足りなさの境界（R）`testShelfGapBoundaries`：満たしている。11 行で、0、ちょうど、半分、時間帯をまたぐ配分、`secPerUnit` なし、負の入力を見ています。
- 品出しの命令と、レジ＋品出しで組めるかの境界（R）`testStaffingRules`：満たしている。`BadValue`、`TooLarge`、ちょうど 10 人、レジ＋品出しの同時の場合に加え、(c) の品出し 0 人で全カテゴリの足りなさが 1.0 になることまで確かめています。
- 品出しの人数を変えて保存→再開（S）`testSaveResumeSameAsContinuous`：満たしている。`setStockers(1,1)` を入れ、`stateHash` 一致と `stockers[1] == 1` を見ています。
- 窓が開き、時刻と人数を変えられ、昨日の待ちが出る：判断不可。コードは実装済みで、`staff-day2` の検査（2日目であること、`hasYesterday`）もあります。PNG の目視と `.ui.json` の検査は Actions 待ちです（checks.md の未検証事項にも書かれています）。
- Windows のビルド・試験・ヘッドレス 365 日×種 20：判断不可。Actions 待ちです。
- 初めの配置で棚の足りなさがほぼ 0、品出しを 0 にすると売上が下がる：満たしている。checks.md に手元の計測があります（足りなさの平均 0.005、品出し 0 人で売上 748k → 417k）。
- 範囲の記述との差：窓は、営業の時間、時間帯×役の人数、従業員の数、人件費の見込み、昨日の待ちと待ちすぎた客、昨日の足りなさ、断りの理由、朝の机のボタンの全部が実装されています。
- 段の大きさ：28 ファイルで、tasks の記録を除くと約 20 ファイルです。

### 未検証事項
- MSVC でのビルド、`tests/run.ps1`、ヘッドレス 365 日×種 20、`staff-day2` の PNG と `.ui.json` の重なり検査（すべて Actions 待ち）。
- 窓の見た目。15 カテゴリすべてに足りなさが出ると、一覧が窓の高さ（画面の約 41%）を超えてスクロールになる可能性があります。目視で確認してください。
- `ui_app_view.cpp` の既存部分は、差分に関係する範囲しか読んでいません。
- 情報の壁・決定性の設計は担当外のため見ていません。`eff_gap_util` の真の係数の引き方も見ていません。
