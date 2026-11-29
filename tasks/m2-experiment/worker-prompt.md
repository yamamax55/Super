# 作業：値段の実験の割り当てと解析（src/belief/experiment.cpp）

- 背景：Super の因果モード（`tasks/m2/task.md`）。1つの商品の値段を、くじか交互で日ごとに「試す値段」と「今の値段」に分け、観測の記録だけから効き目を出す。本当の係数は読まない（情報の壁）。
- 読むもの：`src/belief/experiment.h`（全部。コメントが仕様）、`src/belief/regression.h`・`src/belief/beliefs.h`・`src/observe/obs_log.h`・`src/core/rng.h`、`docs/detail-observation-belief.md` §6.1〜6.3、`tasks/m2/task.md` の境界の表。
- 担当ファイル：`src/belief/experiment.cpp`・`tests/experiment_tests.cpp`（新規）。
- やること：
  1. isTreatmentDay・validatePlan：見出しのとおり（validatePlan の文は英語でよい）。
  2. analyseExperiment：窓の中の日（startDay ≤ d < startDay+days）のうち、log.days と log.causes と、その商品の ProductDay がある日（ProductDay が無い日は売れた数 0）を集める。y = ln(1 + 売れた数の合計)、T = isTreatmentDay、原因は DayCauses の値（無ければ 0）。X = [1, T, 原因…]。`ols` で解き、T の列の係数を tau、se を se。ok は ols の ok かつ T が外されていないこと。effectPercent = (exp(tau)−1)×100、幅は tau ± 1.96 se を同じ変換で。pValue = twoSidedP(tau/se)（se が 0 なら 0）。注意の文（UTF-8、ファイルは BOM 付き）：群ごとの原因の平均の差 ÷ 全体の標準偏差（0 なら見ない）が 0.25 を超えた原因ごとに「処置の日に<原因の名前>が偏っています」（名前：雨の日・気温・週末・給料日）、群のどちらかが 10 日未満なら「日数が少なく、幅が広くなっています」、Alternate なら「くじで分けると、見えない原因の偏りを防げます」。estimate は id=plan.id、effectId="eff_price_util"、Δx = ln(testPrice/basePrice)、b = tau/Δx、se = se/|Δx|。
  3. 試験 `testExperimentFindsPriceEffect`：本物のデータで、`sim/public.h` の因果モードのゲーム（`newGame(data, 3, GameMode::Causal)`）を作り、0日目に日配の売れる商品（例：u_049 など chilled の商品で、在庫が切れないよう毎朝 `autoMorning(game, false, 3)`）で、試す値段 = 基準の値段 × 1.5、28日、くじ、原因は雨と週末の実験を始め、30日進める。`experimentResult` が ok、tau < 0（値上げで売れが減る）、95% の幅（lowPercent〜highPercent）の中に、本当の効き目の見込み（値段の比 1.5 のとき、eff_price_util の prior の平均 −2.5 で ln(1.5) × −2.5 ≈ −1.0 の対数の差、つまり約 −63%）が入るか、少なくとも highPercent < 0。くじの代わりに交互にすると注意の文が出る。日数 6 と 57 は validatePlan で問題が出る、k+5 未満（原因4つで 10 日）も問題が出る。
- 確認：`scripts/test-linux.sh` 合格（全部の試験）。`python3 scripts/check_layers.py` が 0 件。
- 共通の決まり：C++17、名前空間 `sm`。標準ライブラリだけ。見出しは変えない（足りなければ報告）。乱数は `core/rng.h` の鍵つきの引きだけ。
- やらないこと：担当外のファイルを変えない。コミットしない。
- 進め方：15ターン以内に書き始める。ターンが尽きても書いた分は残す。迷ったら推測で埋めず報告に書く。
