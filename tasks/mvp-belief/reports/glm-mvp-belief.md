## 1. 変更したファイル

全部が新規です。追跡済みファイルの変更はありません（`git diff` は空）。

- `src/observe/obs_log.cpp`：`summary`・`causesOf`（day で線形探索）
- `src/observe/record.cpp`：`recordDay`
- `src/belief/beliefs.cpp`：`initialBeliefs`・`believedCoefs`
- `src/belief/why.cpp`：`explainCustomers`・`explainProductUnits`
- `tests/belief_tests.cpp`：`testWhyResidualSums` だけ

## 2. 実行した確認と結果

**完成条件の `scripts/test-linux.sh` はこの作業場所では通りません。** コンパイル（-Werror）は全部通りますが、リンクが失敗します。`src/sim/game.cpp` が参照する次の4関数の定義がこの作業場所に無いためです（最終状態で `scripts/test-linux.sh` を実行、終了コード 1）。

- `startMorning`・`runBusinessAndClose`・`weatherOfDay`（`src/world/day.cpp`）
- `makeTrueParams`（`src/world/true_params.cpp`）

自分の分を動かすため、`tests/belief_tests.cpp` の末尾に上記4関数の架空の定義（`std::abort()` するだけ）を一時的に足してリンクを通し、実行しました。**一時的な部分は全部外してあります**（担当外のファイルは一度も作っていません）。

| 実行したもの | 結果 |
|---|---|
| `scripts/test-linux.sh testWhyResidualSums`（架空の定義つき） | 合格：1件、assertion 48 |
| `scripts/test-linux.sh tempRecordAndBeliefsSanity`（一時的な試験。`recordDay`・`summary`・`causesOf`・`initialBeliefs`・`believedCoefs`） | 合格：1件、assertion 37 |
| `scripts/test-linux.sh tempRealDataWhy`（一時的な試験。本物のデータで「なぜ？」を実行し、寄与を印刷） | 落ちずに完了 |
| `scripts/test-linux.sh`（最終状態・全体） | 失敗：上記のリンクエラーのみ |
| `git status --short` | 新規5ファイルのみ |
| `python3 scripts/check_docs.py` | 0 problem |

`testWhyResidualSums` は依頼の3点に加えて、次も確かめます。雨の寄与が見立ての係数 −0.3 に一致すること、部品が効果 ID 順であること、値が 0 なら `available=false`、商品の行が無ければ 0 扱い。

MSVC（`/W3 /WX`）では確認していません。

## 3. 未解決のこと・判断に迷ったこと

**a. 同じ原因を2つの効果が読むと、ラベルの割り当てがずれます（実データで確認）。** 依頼どおり「原因の値を効果ごとに替える」作りにしたため、ID 順で先の効果が後の効果の分まで受け取ります。`explainCustomers` では影響ありません（`effects.json` で原因の共有がありません）。`explainProductUnits` では出ます。

| 変化 | 商品 | 出る部品 | 内訳 |
|---|---|---|---|
| `cal.payday` 0→1.1 | 精肉 `u_017` | `eff_payday_cat`「給料日は精肉と鮮魚が売れる」+0.275 | 精肉・鮮魚 +0.165 と 客 +0.11 |
| `weather.temp` 0→10 | 野菜 `u_001` | `eff_cold_cat`「寒い日は野菜・鮮魚・日配が売れる」−0.2 | カテゴリ −0.15 と 客 −0.05 |
| `weather.temp` 0→10 | 飲料 `u_097` | `eff_hot_cat`「暑い日は飲料と冷凍食品が売れる」+0.25 | カテゴリ +0.3 と 客 −0.05 |

いずれも「暑い日は客が減る」「給料日は客が増える」は 0 になって外れます。和が「その他」で合わせられるので、Σ寄与 + logOther の恒等式は保たれます。設計書 §4.2 の 3 は原因単位の入れ替えなので、この作りは設計書通りでもあります。案は4つで、採否はお任せします。

1. `model/` に効果ごとに原因の値を渡す入口を足す（正確）
2. `why.cpp` で効果ごとに原因の名前を替えた表の複製を使う（正確、`targetSum` の鍵の作り方への依存がある）
3. 同じ原因を読む効果を1組にまとめる
4. MVP はこのまま

**b. 値が 0 のときは `available=false` にしました。** `why.h` の注釈に従いました（`src/belief/why.cpp:145`・`:167`）。設計書 §4.2 の 4 は `ln(y + 1)` としており、食い違っています。設計書を取るなら、この2か所と試験の 0 の部分の直しが要ります。

**c. `maxTemp` は `weather.temp` + 20 としています**（`src/observe/record.cpp:25`）。設計書 §3.3 と `tasks/mvp-day/worker-prompt.md` の「最高気温 − 20」に合わせました。`dayCauses` が同じ定義でないと、記録される最高気温はずれます。

**d. `result.sales` に無い商品の廃棄は、`ProductDay` に載りません。** 依頼の「result.sales の商品ごと」を文字どおりにしました。売れず欠品もしなかった商品の廃棄は、日の `waste` の合計にだけ残ります。行を足す方がよければ数行の変更です。

**e. `recordDay` の `data` 引数は使っていません。** 使う必要がありませんでした。

**f. 対象の効果は、scope が少なくとも1つの呼び出しに当たるものに絞っています**（`src/belief/why.cpp:31`）。`model/demand.cpp` の呼び出し方と同じ引数で `effectInScope` を見ます。絞らないと、a と同じ理由で他カテゴリ限定の効果のラベルが商品に出ることがあります（精肉の「なぜ？」に「寒い日は野菜・…」など）。

**g. `explainProductUnits` も両日の `DaySummary` を要求します。** 「同じ形」と読みました。値そのものには不要です。

**h. `recordDay`・`initialBeliefs`・`believedCoefs`・`summary`・`causesOf` には、残る試験がありません。** 一時的な確認（上の表）だけです。

**i. 依頼の一覧以外のファイルを読みました。** ヘッダーが include する `core/game_data.h`、`model/effects.cpp`・`model/demand.cpp`、`world/state.h`、`sim/game.cpp`、`tests/run.ps1`、`scripts/test-linux.sh`、`scripts/check_layers.py`、`assets/effects.json`、`docs/detail-world-model.md` §3〜§4 などです。書くために必要な最小限でした。
