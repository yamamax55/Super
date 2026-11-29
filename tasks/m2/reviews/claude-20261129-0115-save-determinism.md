# 保存・決定性・情報の壁のレビュー（Opus、観点3）

- 対象：`git diff b36e478 b0e5a97 -- src tests ':!src/vendor' ':!src/platform'`
- 前後：始め b0e5a97・空の差分、終わり 82f923f・空の差分（間は司令塔のコミット。レビュー担当の書き込みではない）
- 下は報告そのまま。

---

## レビュー結果（m2、観点3、対象 `git diff b36e478 b0e5a97 -- src tests ':!src/vendor' ':!src/platform'`）

**作業ツリーの照合**
- 始め：HEAD `b0e5a970f9f7…`、`git diff | sha256sum` = `e3b0c442…b855`（変更なし）
- 終わり：HEAD `82f923fbc7f0…`、diff の sha256 は同じ `e3b0c442…`
- HEAD はレビューの途中で、私以外のコミット `82f923f`「Keep prices set after an experiment, test the causal boundaries」で進みました。私は git の書き込み・編集・ビルド・テストを一切していません。指摘は依頼どおり b0e5a97 の時点の内容に対するものです。82f923f は下の指摘1と「Focus 外」の項を直しているように見えますが、詳しくは確かめていません。

### 指摘

- **[P1] 実験の最後の日の翌朝に手で付けた値札が、営業の始めに黙って基準の値段へ戻される**（状態：確認済み）
  - 対象：`src/sim/game.cpp:94-102`（`applyExperimentPrice` の `else if (day == startDay + days)`）、`:91`（`runningExperiment`）、`:214`（`setPrice` の拒み）、`:414`（`startExperiment` の `basePrice`）
  - 発生条件：実験が終わった日 D = startDay+days の朝。`runningExperiment` はもう null なので `setPrice` は受け付けられる。その後の `advance` で `applyExperimentPrice` が `prices[p] = basePrice` で上書きする。
  - 影響：
    - 「実験が終わりました」（stop の知らせ）を見て値段を変える、ちょうどその朝の操作が消える。
    - その朝の値札の表示と、もし〜なら の「今の値段」は、前の日に割り当てた値段（試す値段のこともある）のまま。
    - 同じ朝に同じ商品で次の実験を始めると、古い試す値段を `basePrice` に取る。
    - 保存→再開と決定性は保たれる（`world.prices` は保存され、割り当ては鍵つきの引き）。
  - 根拠：上の各行。
  - 確認方法：G の試験を足す。実験が終わった朝に `setPrice` して1日進め、`visibleStore().prices` がその値段のままか。直し方は、最後の日の閉店の直後に基準の値段に戻すこと（82f923f の `restoreEndedExperiments` はこの形）。

- **[P1] 手がかりの出方で本物と囮が見分けられ、本物の手がかりが隠れた原因の日ごとの値を漏らす**（状態：確認済み。設計 `docs/detail-observation-belief.md:44` の規則のとおりに実装した結果）
  - 対象：`src/sim/game.cpp:381-394`（`inquire`）、`assets/events.json`（工事は 40〜70 日で固定）
  - 発生条件：因果モードで毎朝聞き込みをする。
  - 影響：
    - 隠れた出来事が続いている日は本物しか出ず、囮は続いていない日にしか出ない（`if (!active.empty()) … else if …`）。
    - 工事の31日の間は同じ本物の文が約6割の日に繰り返し出る。囮は2つの候補から散らばった日に約2割で出る。このため、何日も続けて出る文は本物と分かる。
    - 「工事」の手がかりが出た日は `hidden.construction = 1` が確実で、誤って出ることはない。`obs.hints`（日つきで保存される）が、感度0.6・精度1の、隠れた原因の値の観測になる。
    - 「手がかりなし」の割合も 0.4 と 0.8 で違い、続いているかどうかを漏らす。
    - 本物と囮の組はデータで決まっていて種に依らないので、遊び直すと覚えられる。
    - `obs_log.h:20` の「the log cannot tell which」と食い違う。
  - 根拠：`inquire` の分かれ道。`activeHiddenEffects` に入るのは events.json の効果だけで、囮の候補は `eff_decoy_*` だけ。
  - 確認方法：E の試験の案。長い試合で、手がかりの日と出来事が続いている日の重なり、文ごとの続けて出る長さの分布を、本物と囮で比べる。直し方の案は、囮も events.json の「出来事」（窓か確率、本当の係数 0）として持ち、本物と同じ手順で引くこと。設計の変更が要るので、扱いは司令塔が決めてください。

- **[P1] 囮かどうかが効果の ID の頭（`eff_decoy_`）で決まり、その ID が観測の記録・仮説の図・保存に入る**（状態：確認済み。今その ID で分けて扱うコードは belief/ と ui/ に無い）
  - 対象：`src/world/true_params.cpp:11-13`、`src/sim/game.cpp:392`、`src/observe/obs_log.h:20-21`、`src/sim/game.cpp:137-138`（保存の `hints`）、`src/ui/ui_models.cpp`（`beliefRows` の `effectId`）
  - 発生条件：常に。
  - 影響：
    - 隠れた係数（0 であること）が、公開のデータの ID から誰にでも決められる。belief/ と ui/ も `data.effects` の ID を読める。
    - 保存の観測の部分（`hints`）に `"eff_decoy_parking"` と平文で残る。
    - 情報の壁（B01.1）の作りとして、壁が規則ではなく命名に頼っている。
  - 根拠：上の行。
  - 確認方法：囮の印を world/ だけが読むデータ（events.json の欄など）に移し、ID を中立の名前にする。E の試験で「`hints` と仮説の図の ID の集まりに、本物と囮を分ける印が無い」ことを確かめる。

- **[P1] S の試験 `testCausalSaveResume` が、作り直す値（隠れた出来事・見立て）の再開を確かめていない**（状態：確認済み）
  - 対象：`tests/causal_tests.cpp:56-86`
  - 発生条件：12日目に保存し、27日目まで進めて `stateHash` を比べている。
  - 影響：
    - 工事（40〜70日）は範囲の外。テレビの出来事がその16日に起きる見込みは約4割。`loadGame` が `g->hidden` を作り直し忘れても、合格する見込みが大きい。
    - `stateHash` は `saveBody` だけを混ぜ、作り直す `beliefs`（手がかりと取り込みから作る）は入らない。再開の後の見立ての違いは見えない。`experimentResult` も比べていない。
  - 根拠：`src/sim/game.cpp:206`（`stateHash = hashOf(saveBody)`）、`saveBody` に beliefs の欄が無い。
  - 確認方法：工事の窓の中（例：45日目）で、手がかりと取り込んだ推定を持った状態で保存→再開する。`beliefs(*b).rows`（mean・sd・evidence を bit で）、`experimentResult` のτ・se、71日目を越えた後の `stateHash` を比べる。

- **[P2] 「基本モードが MVP と同じ」を示す試験が無い（目視の PNG だけ）**（状態：確認済み）
  - 対象：完成条件1、`tests/`
  - 読んで確かめたこと：基本モードの振る舞いは同じに保たれています。
    - 足した4つの効果は原因が無いので、`targetSum` の項は 0（±0.0）になり和は変わらない。
    - 本当の係数は ID の鍵なので、ほかの効果の値は変わらない。
    - `beliefsFrom(data,{},{})` は `initialBeliefs` と同じ。
    - `applyExperimentPrice` は何もせず、隠れた原因は空。
    - why.cpp の新しい効果の部分は係数が無く 0 なので出ない。
  - 発生条件：将来、基本モードの世界の出力が変わったとき。
  - 影響：`stateHash` は保存の欄が増え、データの指紋も変わるので、MVP の版とは比べられない。MVP の試験は固定の値を持たないので、基本モードが変わっても合格する。
  - 確認方法：b36e478 と HEAD で `--headless --days 60 --seed S` の daily.csv を、state_hash を除く列で比べる。結果を checks.md に書く。

- **[P2] 因果モードが events.json の問題を捨てる**（状態：確認済み。82f923f で `causalDataProblems` が足されている）
  - 対象：`src/sim/game.cpp:173-175`、`:356-358`
  - 影響：events.json の行が壊れていても、因果モードは隠れた出来事が無いまま黙って動く。指紋には入る。

### Focus 外（気づいた点、P1、確認済み）
- `belief/experiment.cpp`：期間の売れた数が毎日同じ（全部 0、または毎日在庫の上限で同じ数）だと、rss=0 で se=0 になる。すると `pValue = 0` で「1万回に1回より少ない」と出て、差は 0.0%。取り込みは受け付けて「取り込み済み」になるが、`beliefsFrom` は se≤0 を捨てる。82f923f で se≤0 は ok=false にされている。

### 観点3の結論（上の指摘のほか）
- (a) 保存の版3の欄：mode・inquiredDay・hints・experiments（読み込みで `validatePlan` と商品の有無を見る）・adopted の書きと読みは対になっている。
  - double は nlohmann の最短の表し方で戻るので、ハッシュも合う。
  - 実験の途中の値札は `world.prices` に保存され、割り当ては鍵つきの引きなので、再開で同じになる。
  - 資金が尽きた日の保存の検査（`today.day == world.day-1`）は前と同じ。尽きて途中で止まった実験は終わらない扱いで、命令は Locked。
  - hints・adopted の ID は読み込みで検査していない。stateHash で書き換えは防げる。
- (b) 決定性：
  - 隠れた出来事の鍵は (`hidden`, id, d) と (`hidden2`, id, 開始の日)。聞き込みは (`hint`, "", d) と (`hint`, "pick", d) で、設計の表の「候補の番号」とは鍵の名前が違う。くじは (beliefSeed, `exp`, id+"/d", d)、もし〜なら は (beliefSeed, `whatif`/`whatif2`, effectId/k, 0)。どれも引く順に依らない。
  - 見立ての更新は推定を ID の順に並べてから足す。回帰は行の順、もし〜なら の期待値は ID の順と地区の順で足す。いずれも決まった順。
  - `hidden2` は §3.5 の鍵の表に無い（文書だけの話）。
- (c) 情報の壁：
  - `record.cpp` は `hidden.*` を捨てる。DayResult が sim の外へ出る道は無い。
  - 実験の解析・もし〜なら・`beliefsFrom` は ObsLog と Beliefs だけを読み、本当の係数・世界の種に触れない（世界の種ではなく beliefSeed を使う）。
  - check_layers の規則に外れる include は見つからなかった（スクリプトは実行していない）。
  - 壁に関する問題は上の P1 の2件（出方と ID）。

### 完成条件ごとの所見（観点3の範囲）
- 基本モードが MVP と同じ：コードを読む限り満たしている。試験の根拠は弱い（P2）。PNG の一致は確かめていない。
- testRegressionKnownAnswer・testBeliefUpdateOrderFree・testWhatIfDeterministic・testExperimentFindsPriceEffect：判断不可（観点3の外で、実行していない）。並べる順に依らないことはコードで確かめた。
- testHiddenNeverObserved（E）：観測の原因に `hidden.*` が出ないことは満たしている。本物と囮が見分けられることは試験の対象外（P1）。
- testCausalSaveResume（S）：不足（P1）。
- Windows・Actions：判断不可。

### その他
- task.md の制約「保存の版は 3（docs/versions.md）」に対して、`docs/versions.md` に save 3 の行がありません（b0e5a97 の時点も今の作業ツリーも）。

### 未検証事項
- ビルド・テスト・check_layers.py・ヘッドレス・preview は実行していない（依頼のとおり）。
- ui_app_view.cpp は、モードの切り替え・場面・もし〜なら の呼び出しの部分だけ読んだ。全体は読んでいない。
- 82f923f の中身が正しいかは確かめていない。
- MVP と HEAD の基本モードの実際の出力の一致は、実行で確かめていない。
- tests/whatif_tests.cpp・experiment_tests.cpp・regression_tests.cpp の中身は、ケースの名前だけ見た。
