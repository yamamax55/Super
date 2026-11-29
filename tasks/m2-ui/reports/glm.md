## 報告：因果モードの画面（src/ui）

画面の組立てと場面の追加は書き終え、g++ の構文の確認2本は通りました。MSVC のビルド・PNG の目視・`check_layers.py` の実行はできていません。

### 1. 変更したファイル

- `src/ui/ui_app_view.cpp`
  - 題名：「はじめる」を「はじめる（基本モード）」「はじめる（因果モード）」に分けました。
  - 窓を8つに増やし、実験・もし〜なら・仮説の図を足しました。メニュー「窓」は因果モードのときだけ3つを出します。
  - 朝の机（因果モードのみ）：日付の下に「因果モード」、「おまかせ発注」の下に「聞き込み」。
  - 実験 `実験###experiments`：作る欄、一覧、結果、「仮説の図に取り込む」。
  - もし〜なら `もし〜なら###whatif`：商品・新しい値段と10%・50%・90% の表。
  - 仮説の図 `仮説の図###beliefs`：効果・平均・幅・確からしさ・推定の表。
  - 場面 `causal-day1`・`experiment-result` と、その checkScene。
- `src/ui/ui_models.h`・`src/ui/ui_models.cpp`
  - 純粋な関数：`covariateLabel`・`priceTagOf`・`priceTimes`・`experimentRows`・`experimentResultRow`・`whatIfModel`・`beliefRows`。
  - 文を作るのは `ExperimentResultRow` と `WhatIfRow` の文字列だけです。
- `scripts/scenes.txt`：`causal-day1` と `experiment-result` を足しました（`uiSceneNames()` と同じ並び）。

BOM は `ui_app_view.cpp` と `ui_models.cpp` で保たれています。`ui_models.h` は元々 BOM なしで、Edit では BOM を付けられなかったので、日本語を書かず英語のコメントだけにしました。

### 2. 実行した確認と結果

| 確認 | 結果 |
|---|---|
| `g++ -std=c++17 -fsyntax-only -Isrc -Isrc/vendor -Isrc/vendor/imgui src/ui/ui_app_view.cpp` | 通る（警告0） |
| 同じ形で `src/ui/ui_models.cpp` | 通る（警告0） |
| `python3 scripts/check_layers.py` | **未実行**（この作業員のセッションでは許可されなかった） |
| `scripts/test-linux.sh` | **リンクで失敗**（期待どおり） |
| Actions のビルド・preview の PNG | 未実行 |

- **check_layers**: 代わりにソースを読みました。ui の3ファイルが新しく足した include は `<functional>`・`<iterator>`・`<cstdio>`・`belief/whatif.h` だけで、規則に当たるものはありませんでした。司令塔の実行をお願いします。
- **test-linux**: コンパイルは通り、リンクで未定義参照になりました。`analyseExperiment`・`beliefsFrom`・`activeHiddenEffects`・`isTreatmentDay`・`hiddenCausesOf`・`validatePlan`・`loadHiddenEvents` です。この試験は `src/ui` を含みません。
- **MSVC の /WX**: g++ の既定の警告でしか見ていません。

### 3. 未解決のこと・判断に迷ったこと

**読んだ範囲について**
- 「読むもの」以外に、型と動作の確認のために読んだファイルがあります。
  - 型の定義：`core/game_data.h`・`model/effects.h`・`observe/obs_log.h`・`world/public.h`・`ui/ui_app.h`・`platform/ui_style.h`・`sim/autoplay.h`・`belief/expectation.h`
  - 動作の確認：`sim/game.cpp` の因果モードの部分、`platform/app_main.cpp` の capture の部分、`platform/ui_style.cpp` の最初の50行
  - その他：`scripts/` の各ファイル、`.github/workflows/check.yml`、`assets/products.json` の chilled の行、`tasks/m2-regression/worker-prompt.md`

**判断したこと（変えるなら小さい変更です）**
1. **場面で開く窓は4つ**：机・実験・もし〜なら・仮説の図だけにし、商品と値札・発注は閉めました。実験を左上に置くと商品と値札の上に重なるためです。
2. **「一番売れそうな日配の商品」**：0日目は記録が無いので、データだけから「unitsPerBuyer 最大 → baseUtility 最大 → id 順」で選びました。今のデータでは全部同着で、u_049「たまご Mサイズ」(248円 → 試す値段 198円) になります。
3. **既定の配置**：実験は左上 {0.0042, 0.0444, 0.4802, 0.62}（商品と値札より高い）、もし〜ならは「なぜ？」の位置、仮説の図は帳簿の位置。どれも机と重なりません。数値は目視で調整が要ります。
4. **もし〜ならは自動で計算**：「計算する」ボタンは置かず、商品・2つの値段・記録・仮説が変わったときだけ `whatIfPrice` を呼びます。新しい値段の既定は今の値段と同じです。
5. **もし〜ならの表は各2行**：窓が 478px と狭いので、「売れる数」などの名前の下に、薄く「今の値段で」「新しい値段で」と出します。
6. **実験の結果は選んだ行の分**：一覧の行を選ぶと結果が変わります（既定は最新）。終わっているが結果が計算できないときは「結果を出せませんでした。」で、取り込むボタンは出しません。
7. **1/p の丸め**：四捨五入で整数（桁区切り付き、最小1）。p が 0.0001 未満は「偶然でもこのくらいの差が出るのは 1万回に1回より少ない」。
8. **仮説の図**：平均と幅は `%.3f`。取り込んだ推定は 0 でも「0」と出します（設計書 U2.12 の「まだ実験で確かめていません」は出していません）。
9. **もし〜ならの新しい値段が1円未満**：「値段は1円以上で比べられます。」と出して計算しません。命令が無いので画面で弾いており、「判定を画面に書かない」に触れます。
10. **指定外の検査を1つ足しました**：`causal-day1` で `inquire` が受理されたかを見ます。
11. **`desk-day1`**：窓が8つになったので `open_.fill(true)` を「基本モードの5つだけ開く」書き方に変えました。結果は同じです。

**担当外で気づいたこと**
- `sim/game.cpp` の `inquire` は知らせの日を `day - 1` で入れるので、机では前日の日付で出ます（2日目の朝の聞き込みが「1日目」）。
- 日数が「原因の数 + 7」に満たないときは `BadValue` で「その値にはできません。」としか出ません。画面には理由を出していません。
- 実験の窓は、選んだ行が終わっている間は毎フレーム `experimentResult` を呼びます。
