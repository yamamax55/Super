# 直した所に絞った再レビュー（Opus、観点3）

- 対象：`git diff b0e5a97 14cb3e3 -- src tests assets`
- 前後：始め・終わりとも 14cb3e3・空の差分
- 下は報告そのまま。

---

## レビュー結果（m2、観点3、対象 `git diff b0e5a97 14cb3e3 -- src tests assets`、直した所に絞る）

**作業ツリーの照合**
- 始め：HEAD `14cb3e3ad86c…`、`git diff | sha256sum` = `e3b0c442…b855`（変更なし）
- 終わり：HEAD `14cb3e3ad86c…`、diff の sha256 は同じ `e3b0c442…b855`
- ファイルの編集・git の書き込み・ビルド・テストは一切していません。

### 指摘

- **[P1] 売れた数が毎日同じで 0 でない実験は、se が丸めの誤差で 0 にならず、ok=true のまま通る。取り込むと値段の効果の見立てが「確かに 0」に潰れる**（状態：推測。浮動小数の誤差の大きさは実行で確かめていない）
  - 対象：`src/belief/experiment.cpp:118-121`（`if (!(out.se > 0.0))`）、`src/belief/regression.cpp:99-147`（正規方程式＋Cholesky）、`src/belief/beliefs.cpp:49-62`
  - 発生条件：実験の期間に、その商品の売れた数が毎日同じ N>0 になるとき。例えば、毎日同じ数を仕入れ、毎日売り切れる商品。前回の指摘の「毎日在庫の上限で同じ数」がこれに当たります。
  - 影響：
    - y が定数 c=ln(1+N) のとき、正しい解は θ=(c,0,…) で、残差は 0 です。
    - ただし X'y の和と Cholesky の前進・後退代入（l11=√n など無理数の丸め）を通るので、θ_treat は 1e-16 ほどの値になり、rss は ~1e-31、se は ~1e-16 の正の値になると見込みます。すると `!(se>0)` を通り抜け、ok=true になります。
    - 画面には τ≈0、幅 0.0〜0.0%、p は雑音の比で出ます。
    - 取り込むと `estimate.se ≈ 1e-16/|dx|` です。`beliefsFrom` は prec に ~1e32 を足すので、eff_price_util の見立ては平均≈0・sd≈1e-16 になります。その後に正しい実験を取り込んでも、見立ては動きません。adopted は保存されるので、この状態は残りの試合ずっと続きます。
    - 直したのは「全部 0」の場合だけです。全部 0 なら X'y=0 で θ=0 がちょうど出るので、se=0 で止まります。
  - 根拠：上の行。コメントも「nothing sold on any day of the window」だけを想定しています。
  - 確認方法：
    - G の試験を足す。例：毎日 sold=3 の ObsLog で `analyseExperiment` を呼び、ok=false を確かめる。
    - 直し方の案：期間の sold（整数）がどれも同じなら ok=false にする。整数の比較なので、ちょうどで判定できます。または rss を y の偏差平方和と比べて、相対の許容差で判定します。
  - あわせて：M3 は積 8（5 以上）ですが、checks.md の M3 の行に G の試験の名前がありません。`tests/experiment_tests.cpp` にも、se=0 で ok=false になることを見るケースが見当たりません（AGENTS.md §3 の G）。

- **[P1] 強めた S の試験は、再開のときの `zeroDecoys` の抜けを確実には捕まえない。手がかりと取り込みがあることも確かめていない**（状態：確認済み。種 13 で実際に何が起きるかは実行していない）
  - 対象：`tests/causal_tests.cpp:65-112`（`testCausalSaveResume`）、`src/sim/game.cpp:360-364`
  - 発生条件：0 日目から始め、30 日進めます。exp1 は 30〜39 日、exp2 は 41〜54 日です。45 日目の朝に保存し、80 日目まで比べます。
  - 影響：
    - 隠れた出来事の作り直し（工事 40〜70 日）と exp2 の値段の戻し（55 日目）は、80 日目までの stateHash で確実に捕まります。ここは良いです。
    - 囮の係数の作り直しは確実ではありません。`loadGame` の `zeroDecoys` が抜けると、再開した側だけ囮の効果の係数が prior の引きのまま残ります（駐車場 ≈ -0.2、学校 ≈ +0.3）。駐車場の窓（120〜150 日）は試験の範囲の外です。学校は確率 0.03・3 日の出来事なので、45〜80 日に起きるかは種しだいで、見込みはおよそ 7 割です。起きなければ試験は合格します。
    - `adoptEstimate(*g, "exp1")` の結果を確かめていません（`:80`）。手がかりがあることも REQUIRE していません。種 13 で exp1 の ok が偽だったり、手がかりが 0 件だったりすると、`sameBeliefs` は手がかりと取り込みから作り直す道を通らずに合格します。コメントは「with a hint, a finished and adopted experiment」と書いていますが、試験はそれを保証していません。
  - 根拠：`src/world/hidden.cpp:172-190`（`activeSource`）、`assets/events.json`、上の試験の行。
  - 確認方法：
    - `REQUIRE(adoptEstimate(*g,"exp1").accepted)` と `REQUIRE(!observations(*g).hints.empty())` を足す。
    - 囮の係数の作り直しを確実に見るには、駐車場の窓の中か直前で保存する別の比較を足す。例：118 日目に保存し、151 日目まで stateHash を比べる。表の1行で足りるなら、今のケースの中にまとめてかまいません。
    - 確かめ方：一時的に `loadGame` の `zeroDecoys` を消し、試験が落ちるかを見る。

- **[P2] events.json の行の `effectId` と効果の表の照合が無い。囮の行が本物の効果を指すと、`zeroDecoys` が本物の係数を黙って 0 にする**（状態：確認済み。今のデータでは起きない）
  - 対象：`src/world/hidden.cpp:96-120`（`checkEvent`）、`:208-211`（`zeroDecoys`）
  - 発生条件：データの書き誤り。囮の行の effectId が、本物の出来事の効果か、存在しない ID を指すとき。もう一つは、行の source と効果の source が食い違うとき。
  - 影響：
    - 本物の隠れた効果が消える。または、囮に印を付けたのに係数が残る。どちらも検査で弾かれません。
    - 存在しない ID のときは、`truth.coefs` に余分な鍵が足されるだけで済みます。
  - 確認方法：E の試験の案。`causalDataProblems` に次の検査を足します。effectId が effects.json にあること、effect の source と event の source が同じであること、同じ effectId に decoy と非 decoy の行が混ざらないこと。

### 観点3の結論（Focus の4点）

**(1) 囮を events.json の出来事にした作り**
- 本物と囮の対は次のとおりで、形がそろっています。
  - 窓が決まった出来事：工事 40〜70 日と、駐車場 120〜150 日。どちらも 31 日です。
  - 確率の出来事：テレビと学校。どちらも 0.03・3 日です。
- 聞き込みは `activeHiddenEffects` から同じ手順で引きます。鍵は `hint`/""/d と `hint`/"pick"/d で、出る日・割合（0.6）・「手がかりなし」の割合は、本物と囮で同じです。
- 効果の ID（`eff_parking_visit`・`eff_school_cat`）、source（`hidden.parking`・`hidden.school`）、`observable:false`、label、prior の形は、どれも本物と同じ形です。
- 囮の印は `HiddenEventDef::decoy` にあります。これを読むのは world/hidden.cpp と sim/game.cpp だけです。`world/hidden.h` を include するのは game.cpp とテストだけで、belief/ と ui/ からは届きません。
- 保存の `hints` は中立な ID だけを持ちます。仮説の図の `beliefRows` の `fromHint` も `!observable` なので、本物と囮で同じです。
- `stateHash` と daily.csv に、隠れた値と本当の係数は入りません。record.cpp は `hidden.*` を捨てます。
- 囮の原因（`hidden.school` など）は営業の原因の表に入りますが、係数が 0 なので、和は ±0 で変わりません。
- `rulesFingerprint` には events.json が入ります（`src/core/game_data.cpp:374-376`）。decoy の印を書き換えた保存は読めません。
- 基本モード：
  - events.json を読まず、`zeroDecoys` も呼びません。
  - 名前を変えた2つの効果は prior の引き（ID の鍵）で 0 でない値になります。しかし原因が無いので、項は ±0 で、ほかの係数は ID の鍵なので変わりません。
  - 効果の並びが変わっても、足すのは 0 なので結果は同じです。checks.md の M10（365 日を MVP と比べて同じ）とも合います。
- 文書は古いままです（コードの問題ではない）。
  - `docs/detail-world-model.md:272` に、まだ `eff_decoy_*` と `hidden.decoy_*` の行があります。
  - `docs/detail-observation-belief.md:34` の `hints` の行も、`eff_decoy_*` と書いています。§2.2 の :44 は直っています。

**(2) `restoreEndedExperiments`**
- `runBusinessAndClose` が `w.day = day + 1` にした後に呼ばれます（`src/world/day.cpp:200`）。このため `world.day == startDay+days` は、最終日の閉店の直後に当たります。
- 翌朝の `setPrice` は残ります。同じ朝に始める次の実験の `basePrice` は、戻した値段か、手で付けた値段を取ります。
- `recordDay` は値札を読みません（`summary.cashEnd` だけ）。戻した後に記録しても、最終日の記録は変わりません。
- 資金が尽きた日：
  - 最終日に尽きた場合も、戻してから break します。保存は値段を戻した状態で、`today.day == world.day-1` の検査も通ります。
  - 途中で尽きた場合は実験が終わらず、命令は Locked です。前と同じです。
- 実験の途中の保存：`world.prices`（前の日に割り当てた値段）と `experiments` が保存されます。戻すのは advance の中だけなので、再開で同じになります。
- 同じ日に終わる実験は2つ以上ありえません（同時に1つ・7日以上）。
- 問題は見つかりませんでした。

**(3) se=0 で ok=false**
- 全部 0 の場合は正しく止まります。ok=false の扱いは、`adoptEstimate` が Locked、画面が「結果を出せませんでした。」です。
- ただし、毎日同じ数で 0 でない場合は止まりません（上の P1）。

**(4) 強めた S の試験**
- 次の誤りは捕まえられます：隠れた出来事の作り直し、実験の欄、値段の戻し、hints・adopted・inquiredDay の欄（stateHash を作り直して比べるため）、見立ての作り直しの欠け（行の数が変わる）。
- 次の誤りは捕まえられるとは限りません：`zeroDecoys` の抜け、手がかりと取り込みから作り直す道（上の P1）。

### 完成条件ごとの所見（観点3の範囲）
- 基本モードが MVP と同じ：コードを読む限り満たしている。checks.md の M10 の比較とも合う（実行は確かめていない）。
- testHiddenNeverObserved（E）：手がかりが、続いている出来事の効果だけから出ることの行を足してある。本物と囮が同じ規則で引かれることは、コードで満たしている。
- testCausalSaveResume（S）：一部不足（上の P1）。
- testCausalCommandBoundaries（G、M1）：最終日の翌朝の手の値札と、次の実験の basePrice を確かめていて、直しを捕まえられる。
- M3 の G の試験：不足（上の P1 に含めた）。
- Windows・Actions：判断不可。

### 未検証事項
- ビルド・テスト・ヘッドレス・preview・check_layers は実行していない（依頼のとおり）。
- y が定数のときに Cholesky の解が丸めの誤差を持つかは、計算の流れから見込んだだけで、実行で確かめていない。
- 種 13 の試合で、45 日目までに手がかりが出るか、exp1 の ok が真か、45〜80 日に学校の出来事が起きるかは確かめていない。
- ui_app_view.cpp は、題名の画面のモードの切り替えと、実験の結果の表示の部分だけ読んだ。
- docs の更新は、decoy の語を grep した範囲だけ見た。
