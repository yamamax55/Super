# m1-staff 進捗

- ブランチ：`ccr-fb1175e3-1lw37w`（PR #1 のマージ 5bf6f45 から作り直した）
- 開始時点の既存変更：なし

## 変更ファイル
- データ：`assets/store.json`（従業員の数・レジの時給・1日の上限・初めのレジの人数・処理の分・待ちの上限。ほかの人の時給 9000→6000）、`assets/town.json`（客層の我慢 `baseWaitTolerance`）、`assets/effects.json`（`eff_price_util` の `segmentScale`、`eff_wait_rep`・`eff_wait_tol`・`eff_rep_return`）
- core：`game_data.{h,cpp}`（欄の読み込みと検査、的 `wait_tolerance`）
- model：`queue.{h,cpp}`（新規、GLM の作業員）、`demand.{h,cpp}`（営業の時間を原因 `store.hours[b]` から読む）、`effects.{h,cpp}`（B1）
- world：`state.{h,cpp}`（営業の時間・レジの人数・評判の持ち越し・`minStaffNeeded`）、`day.{h,cpp}`（待ち・待ちすぎ・レジ 0 人・人件費・評判の持ち越し）、`public.h`
- observe：`obs_log.h`・`record.cpp`（待ちの分と待ちすぎた数、`rep.gap` を表示値から）
- sim：`public.h`・`game.cpp`（命令 `setBusinessHours`・`setRegisters`、`TooLarge`、保存の版 4）
- ui：`ui_models.cpp`（`TooLarge` の文）
- 試験：`queue_tests.cpp`（新規、GLM）、`staffing_tests.cpp`（新規）、`model_tests.cpp`（B1 の G）、`sim_tests.cpp`（S に人の配置）、`world_day_tests.cpp`（人件費の式・評判の行）
- 文書：`docs/versions.md`（save 4）、`docs/detail-world-model.md`、`docs/detail-observation-belief.md`

## 完了工程
1. task.md（境界の表と試験の骨組み）
2. GLM の作業員に `model/queue` と `testErlangCBoundaries`（`tasks/m1-queue`）。差分を全部読み、そのまま取り込んだ（手戻りなし）
3. 規則・保存・試験の実装。手元の試験 26 件合格
4. 手元のヘッドレスで釣り合いを確かめた（checks.md）

## 判断と理由
- **アーラン C（OSS-First）**：調べた3件（Octave の queueing の `erlangc.m`（GPL-3）、Rust の poolsim-core の `erlang_c`、Wolfram の `ErlangC` の説明）は、どれも Erlang B の漸化式から C を出す同じ標準の式。ライブラリを入れるほどの量ではない（式は10行）ので、コードは写さず、式から書いた（GPL のコードは写さない）。ユーザーの「おすすめで進めて」をこの選び方の合意とみなした。
- **従業員の持ち方**：案1 名前と時給を持つ従業員を時間帯に割り当てる（設計の元の形）／案2 人数だけ持ち、時間帯ごとの人数を組めるかを検める（採用）／案3 人の時間の合計だけを検める。案3 は「午後と夕方を1人で通せない」ような組めない配置を通してしまう（task.md の境界）。案1 は窓と保存が大きくなり、時給の違いが遊びに効く場面がまだ無い。案2 は小さい総当たり（多くても 9^4 通り）で正しく検められる。
- **待ちの効き方**：案1 平均の待ちが我慢を超えた客層を丸ごと数える（段差が大きい）／案2 M/M/c の待ちの分布 `P(Wq > t)` から待ちすぎた客を引く（採用。滑らかで、待ちの長さに応じて効く）／案3 待ちすぎた客が買わずに帰る（設計の「売れは減らさない」と食い違う）。
- **評判の持ち越しと戻り（新しい設計）**：毎日の丸めで小さな動き（欠品・待ち）が全部消え、評判が 500 から動いていなかった（MVP から。頻度 10 × 深刻度 3 ＝ 30）。案1 係数を大きくして丸めを越える（小さな日は消えたまま、大きな日は飛ぶ）／案2 1点に満たない分を持ち越し、町の並みへ戻る効果を足す（採用）／案3 評判を小数で持つ（表示・保存・試験が広く変わる）。戻りが無いと、評判は下がる一方になる。
- **待ちの効きの強さ**：`eff_wait_rep` の事前を −0.006 から −0.03 に。初めの配置で評判の目安は 450 前後（星3）。

## 未解決
- 遊びの釣り合い：競合が無い今（M3 で入る）、店の取り分が 9 割を超え、評判が下がっても客はほとんど減らない。このため、レジを減らすほうが得になりやすい（120 日で 2 人減らすと 60 万円ほど得）。M3 の競合と、A2 以降の苦情・アンケートで効きを見直す。
- 段の大きさ：コードとデータで 28 ファイル（目安 25 を少し超えた）。品出しと窓は A2 に分けてある。

## 次の一手
- A1 は完了（3a03174、Actions run 46214972505 が緑、レビューの指摘 R1〜R3 を直した）。PR #2 のマージはユーザーの指示を待つ。
- 次は段A2：人の配置の窓（`###staff`、営業の時間とレジの人数、昨日の待ち）と品出しと棚の足りなさ、場面の追加。
