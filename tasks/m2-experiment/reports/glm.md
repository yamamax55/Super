## 1. 変更したファイル

- `src/belief/experiment.cpp`（新規、UTF-8 BOM 付き）：`isTreatmentDay`・`validatePlan`・`analyseExperiment`
- `tests/experiment_tests.cpp`（新規、UTF-8 BOM 付き）：`TEST_CASE("testExperimentFindsPriceEffect")` 1件

追跡済みファイルの変更はありません（`git diff` は空、`git status --short` は上の2件だけ）。コミットはしていません。

## 2. 実行した確認と結果

**最終版の `scripts/test-linux.sh` はリンクで失敗し、試験は動いていません。** 原因はこの checkout の既存部分で、担当外です。`src/sim/game.cpp` が、この checkout には定義が無い4つの関数を参照しています。

- `loadHiddenEvents`・`hiddenCausesOf`・`activeHiddenEffects`（`world/hidden.h` はあるが `world/hidden.cpp` が無い）
- `beliefsFrom`（引数3つ。`belief/beliefs.cpp` に無い）

この段階で翻訳単位は全部コンパイルを通っています（`-Wall -Wextra -Werror` でエラー0）。

試験を動かすため、4つの関数の代わりの定義を一時的に私の試験ファイルへ入れ、実行後に削除しました。代わりは「隠れた出来事なし、仮説は事前分布どおり」という動作です。

| 確認 | 結果 |
|---|---|
| `scripts/test-linux.sh`（代わりあり、全部） | 19件中 18件合格、1件失敗（主張 22057 中 1）。失敗は `tests/causal_tests.cpp` の `testCausalSaveResume` |
| `scripts/test-linux.sh testExperimentFindsPriceEffect`（代わりあり） | 合格（主張 226、最後の1行削除の前の版） |
| `python3 scripts/check_layers.py` | **未実行**（承認が必要で動かない）。読みで確認した限り違反0件：`experiment.cpp` の include は `belief/`・`core/rng.h`・標準ライブラリのみ |
| BOM | 両ファイルとも先頭は EF BB BF（試験内で一時に読んで確認し、その確認コードは削除済み） |

代わりありの実行で、くじ・28日の結果は次のとおりでした。
- tau = −1.61、se = 0.16、効き目 −79.9%、95% の幅 [−85.4%, −72.4%]
- 群は処置13日・对照15日
- 種3の本当の係数は −3.69 なので、本当の効き目は約 −77.6% で、幅の中に入っています

## 3. 未解決のこと・判断に迷ったこと

**担当外で直す必要があるもの**

1. `tests/causal_tests.cpp:59-63` の `testCausalSaveResume` は、`validatePlan` の規則どおりだと失敗します。計画が7日で原因1つ（`cal.weekend`）のため k+5 = 8 に足りず、`startExperiment` が `BadValue` を返します。8日以上にするか、原因を空にする必要があります。
2. 上記4つの定義が揃うまで、この作業場所では試験全体は動きません。

**依頼と実際が食い違ったこと（試験）**

3. 「約 −63% が幅に入る」は種3では成り立ちません。種3の本当の係数は −3.69（事前分布の平均 −2.5 ではない）で、幅の上限 −72.4% より本当の値が大きく下にあります。そこで試験は2つに分けました。
   - 因果モードのゲーム（`startExperiment`→`experimentResult`）：向き（tau < 0）と幅の上限 < 0 だけを見ます。
   - 基本モードのゲームで同じくじの計画の値札を毎朝手で付け、`analyseExperiment` を直接呼ぶ：こちらで `makeTrueParams(data, 3)` から出した本当の効き目が幅に入ることを見ます。隠れた出来事が無いので、統合後も結果が変わりません。
4. `autoMorning` だけでは在庫は切れました。u_049 だけだと、1・4・6・23日に欠品になりました（4日は処置の日で2個、23日は对照の日で2個）。試験に `keepStocked`（棚と発注中を合わせて120まで発注）を足しました。これで欠品は0日になりました。

**実装での判断（依頼に書かれていないもの）**

5. 群ごとの差の「全体の標準偏差」は n で割る式にしました。差は絶対値で見ます。
6. `ok` が false のとき注意の文は出しません。
7. 6日は問題が2つ出ます（7..56の外、k+5 未満）。
8. 回帰で外された原因についての注意の文は出していません。設計書 §6.2 は「外したことを注意に書く」とありますが、`experiment.h` と依頼文の3種だけに合わせました。文の文言がどこにも無いためです。
9. 同じ原因の重複は `validatePlan` では拒んでいません（回帰が外します）。
10. `testPrice` か `basePrice` が正でない、または Δx = 0 のときは、推定は b = se = 0 のままにします（`beliefsFrom` は se ≤ 0 を無視します）。

**気づいたこと（担当外、`sim/game.cpp` を読んでの推測）**

11. 実験の最後の日の翌朝は、値札がまだその日の値札のままで、基本の値段に戻るのはその日の `advance` の中です。その朝に同じ商品で `startExperiment` をすると、最後の日が処置日なら `basePrice` に試す値段が入ります。手での `setPrice` も戻す処理で上書きされそうです。

**未検証**

- Windows（MSVC）でのビルドと試験。
- 本物の隠れた出来事があるゲームでの因果モード2本の結果（上の数字はすべて代わりあり）。

試験は依頼に書かれた分のほか、次を足しています。
- 偏りの注意の文の境界（ちょうど0.25で出ない、越えると出る）
- 7日の実験による「日数が少ない」注意
- 命令経由での k+5 未満の拒否
