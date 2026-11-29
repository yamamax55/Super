# 独立レビュー（Sonnet、観点1・2・4）

- 対象：`git diff b36e478 b0e5a97 -- src tests assets scripts .github`
- 前後の `git rev-parse HEAD`：b0e5a97（変化なし）、`git diff | sha256sum`：空の差分の値（変化なし）
- 下は報告そのまま。

---

### 指摘

- **[P1] 実験が終わった翌朝に手で付けた値札が、advance の頭で基準の値段に戻される**(状態:確認済み)
  - 対象:`src/sim/game.cpp` の `applyExperimentPrice`(`else if (g.world.day == e.startDay + e.days) g.world.prices[...] = e.basePrice;`)、`setPrice`、`startExperiment`
  - 発生条件:
    - (a) 実験の最終日の翌朝(`day == startDay + days`)は `runningExperiment` が null になり、`setPrice` は通る。そこで値札を付け替えて `advance` すると、`applyExperimentPrice` が営業の前にそれを `basePrice` で上書きする。
    - (b) 同じ翌朝に同じ商品で次の実験を始めると、`plan.basePrice` は `world.prices` から取る。これが前の実験の「試す値段」の日の値札になりうる。直後の `applyExperimentPrice` は前の実験の `basePrice` に戻してから新しい実験の値を設定するので、2つ目の終了後も誤った値札が残る。
  - 影響:売上・粗利を決める値札が、命令を受け付けた(accepted)のに黙って変わる。実験後に値段を直すのは自然な操作なので頻度は高い。
  - 根拠:`setPrice` の拒否条件は `runningExperiment` だけ。基準への復帰は「最終日の翌日の advance の頭」で行われ、その前の朝の操作と順序が逆になっている。
  - 確認方法:復帰を最終日の営業の後に移す。G の試験を足す。実験終了の翌朝に `setPrice` して `advance` し、値札がその値のままであること。同じ朝に同じ商品で2つ目を始めたときの `basePrice` が元の値であること。
  - 点数:頻度5 × 深刻度5 = 25 で、この回で直す。

- **[P1] 境界の表のうちコマンド層の境界に試験が無い**(状態:確認済み、観点4。R)
  - 対象:`tests/causal_tests.cpp`、`tests/experiment_tests.cpp`
  - 発生条件:次の項目は task.md の境界の表にあるが、Locked や拒否になることを確かめる試験が見つからなかった(grep の結果)。
    - 聞き込みの同じ日の2回目が `Locked`。
    - 終わっていない実験の `adoptEstimate` が `Locked`。
    - 同じ実験の2回目の取り込みが `Locked`。
    - 試す値段が基準の0.3倍未満・3倍超で `BadValue`、ちょうど0.3倍と3倍は通る。
    - 現在の値札と同じ試す値段は `BadValue`。実験中の別の商品の `setPrice` は通る。
    - `testCausalSaveResume` は `adoptEstimate("exp1")` を呼ぶだけで、結果を見ていない。
  - 影響:結果を決める規則の境界が無検証になる。上の価格戻りの不具合も、同じ層に試験が無いために通っている。
  - 確認方法:1つの `TEST_CASE` の中の表でまとめる(§3 の足す数の目安に合わせる)。
  - 点数:頻度3 × 深刻度3 = 9 で、直す。

- **[P2] 売れた数が全日0の実験が「偶然では1万回に1回より少ない」と出て、取り込みも受け付けられるのに効かない**(状態:確認済み。読んだ範囲では実行していない)
  - 対象:`src/belief/experiment.cpp:128`(`out.pValue = out.se > 0.0 ? twoSidedP(...) : 0.0;`)、`src/sim/game.cpp` の `adoptEstimate`、`src/belief/beliefs.cpp:45`(`se > 0` を要求)
  - 発生条件:棚に置かない・欠品が続くなどで、窓の中で商品が1個も売れない。全日 `ln(1+0)=0` で残差が0になり、`se = 0` と `tau = 0` が出る。
  - 影響:結果の窓に「差0.0%、幅0.0%〜0.0%、1万回に1回より少ない」と出る。「取り込む」は受け付けられて `adopted` に積まれるが、`beliefsFrom` が `se=0` を捨てるので何も変わらない。UI は「取り込み済み」になる。
  - 確認方法:`tau == 0 && se == 0` は `pValue = 1` にする。または `se <= 0` の結果を `ok=false` にして `adoptEstimate` を `Locked` にする。
  - 点数:頻度2 × 深刻度4 = 8 で、直す。

- **[P2] 因果モードで `events.json` が壊れていても、問題が捨てられて隠れた出来事が黙って0件になる**(状態:確認済み)
  - 対象:`src/sim/game.cpp` の `newGame`・`loadGame`(`std::vector<std::string> problems; g->hidden = loadHiddenEvents(...)`)
  - 発生条件:因果モードを選んだとき、`events.json` が壊れている。
  - 影響:`readEvents` は壊れた JSON なら空配列を返し、規則違反の行は残す。どちらも `problems` に入るが誰も見ない。聞き込みが空振りするだけで、原因が分からない。`rulesFingerprint` は `events.json` を含むので、保存の整合には影響しない。
  - 確認方法:`loadGameData` 側で `events.json` を検査して `DataResult.problems` に積む。この経路には E の試験が無い。
  - 点数:頻度2 × 深刻度3 = 6 で、直す。

### 完成条件ごとの所見

- 基本モードが MVP と同じ:判断不可。`Basic` では `hidden`・ヒント・実験が空で、`runBusinessAndClose` に空の隠れた原因を渡すだけなので、コード上は同じ見込み。`effects.json` に4効果を足したが、`effectValue` は欠けた原因と係数を0として扱い、`TrueParams` も効果 id ごとの鍵つき1回引きで既存の効果は動かない。`game-month` の PNG が MVP と一致するかは、Actions の成果物を見ていないので判断できない。
- 回帰の既知の答え・共線・`n−k<5`(R):満たしている。`ols` は共線列を列順の後ろから外して解き直し、外した後の k で `rows − m < 5` を判定する。`regression_tests.cpp` に既知の答えと共線の試験がある。
- 推定の取り込みが順に依らない(R):満たしている。`beliefsFrom` が id 順にソートしてから足す。`testBeliefUpdateOrderFree` がある。
- もし〜なら が決定的(D):満たしている。鍵つき1回引きで、順序に依らない。`testWhatIfDeterministic` がある。
- 隠れた出来事が観測・画面に出ない(E):満たしている。`record.cpp` が `hidden.` を除く。`testHiddenNeverObserved` が75日回して、ヒントで明かされた非観測の効果だけが仮説に入ることを確かめる。
- 因果モードの保存→再開(S):満たしている。`testCausalSaveResume` が実験の途中・聞き込み・取り込みを含め、stateHash の一致と15日の続きを見る。読み込み時に保存の実験を `validatePlan` で検査する。
- くじの実験で値段の効きの向きが当たり、幅が本当の値を含む(R):満たしている。`testExperimentFindsPriceEffect` に基本モードでの真の値の被覆がある。
- 実験の日数・同時に1つ・実験中の値札の `Locked`:満たしている。`validatePlan` が7〜56と `k+5` を見て、`runningExperiment` が2つ目と手での `setPrice` を `Locked` にする。ただし上の P1 の穴がある。
- 聞き込み1日1回・取り込み1回・未完の `Locked`:実装は満たしている(`inquiredDay`・`adopted` の重複拒否・`experimentFinished`)。試験は不足している(P1 の2つ目)。
- 基本モードで因果の命令が `Locked`:満たしている。`inquire`・`startExperiment`・`adoptEstimate` はモードが `Causal` でなければ拒否する。`testHiddenNeverObserved` が `inquire` と `startExperiment` を確かめる(`adoptEstimate` は未確認)。
- Windows のビルド・試験・ヘッドレス・場面と PNG の目視:判断不可。CI を見ていない。`tasks/m2/` には `task.md` しか無く(`progress.md`・`checks.md` は見つからなかった)、実行済みの結果との照合はできなかった。`.github/workflows/check.yml` は seed 偶数で `--mode causal` を回す形になっている。

### 未検証事項

- ビルド・試験・ヘッドレス・preview は実行していない(指示により禁止)。上の指摘は静的に読んだだけ。
- `src/ui/ui_app_view.cpp` の全文は読んでいない。差分の呼び出し部分と `drawWhatIf` を見た。
- もし〜なら の「幅」(10/50/90%の添字 3/15/28)は設計書の記述を読み切れていない。ボックス＝ミュラーではなく `normal(...)` を使っているが、belief 側だけで決定的であることは確かめた。
- `docs/detail-ui.md` の U2.10〜U2.12 との照合、`tests/hidden_tests.cpp`・`tests/whatif_tests.cpp` の全文は読んでいない。
- 観点3(保存・決定性・情報の壁)は指示により対象外。

レビュー前後の `git rev-parse HEAD` は `b0e5a970f9f7bad0fa2f560d70d942e5f67bf0d8`。`git diff | sha256sum` は空の差分の値(`e3b0c442…`)で、ファイルは一切変更していない。
