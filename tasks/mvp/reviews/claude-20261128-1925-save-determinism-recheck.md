# 保存・決定性・情報の壁の再レビュー（Opus、直した所に絞る）

- 対象：`git show 4e9deed` と `git show d744223`
- 版の照合：始め 4e9deed・空の差分、終わり 17a2665・空の差分（間は司令塔のコミット 703deca・17a2665。レビュー担当の書き込みではない）。
- 下は報告そのまま。

---

## 保存・決定性・情報の壁のレビュー（観点3、直した所に絞る）TaskId=mvp

**対象と前提**
- 見た差分：`git show 4e9deed` と `git show d744223`（src・scripts・tests）。あわせて、呼び出し元と関係するコードも読んだ：`world/day.cpp`・`world/state.cpp`・`world/true_params.cpp`・`model/effects.cpp`・`model/demand.cpp`・`belief/why.cpp`・`sim/game.cpp`・`ui/ui_app_view.cpp`（保存・題名・場面の部分）・`tests/sim_tests.cpp`・`assets/effects.json`・`store.json`・`calendar.json`。
- 版の照合：
  - 始め：HEAD `4e9deed`、`git diff | sha256sum` は空の値（`e3b0c442…`）。
  - 終わり：HEAD `17a2665`、空の値のまま。
  - HEAD が進んだのは、別のセッションのコミット（`703deca`「Fix the cash boundary test…」・`17a2665`「Keep the ci-previews branch…」）による。レビュー担当の書き込みではない。
  - 途中で1回だけ、`git status` に `M tests/sim_tests.cpp` が出た。これも、そのセッションの作業が途中に見えたもの。
- ファイルは一切変更していない。実行したのは読むだけのもの：`python3 scripts/check_layers.py`（違反 0 件）・`gh run list`・`gh run view --log-failed`、それと、浮動小数の往復を確かめる Python の1行。

### 指摘

- **[P1] 観測の記録の `rep.level` の意味を変えたのに、保存の版を上げていない**（状態：確認済み。古い保存が手元にあるかは未確認）
  - 対象：`src/sim/game.cpp:22`（`kSaveVersion = 1` のまま）、`src/observe/record.cpp:52-55`
  - 発生条件：4e9deed より前の版で作った `auto.json` を、今の版で「つづきから」読んだとき。
  - 影響：
    - 照合の値も `rulesFingerprint`（データの指紋で、コードの変更では変わらない）も一致するので、古い保存は読めてしまう。
    - その結果、`ObsLog.causes` の古い日には評判の内部値（0〜1000 ÷ 1000）が残り、`belief/`・`ui/` に渡る。直した漏れが、古い保存の中に残る。
    - 内部値の日と表示値の日の境目では、「なぜ？」の `eff_rep_attr` に、ありもしない動きが出る。
  - 根拠：
    - AGENTS.md §3「保存の形式や規則の版を変えるときは版を上げ、古い版の保存は読み替えずに拒む」。
    - `saveBody` の `obs.causes` は、記録をそのまま書いている（`game.cpp:93-94`）。
    - `docs/versions.md` はまだ無い（`game.cpp:22` のコメントが指している先）。
  - 頻度の見立て：PR はまだマージされていない。preview の場面は保存のフォルダーに書かない。だから、古い保存は開発者の手元にしか無いはず。頻度はごく低い。
  - 確認方法：`kSaveVersion` を 2 に上げ、台帳に行を足す。版 1 の保存が「版の違う保存」で拒まれることは、既存の拒む経路で足りる。

- **[P1] 資金が尽きた日の保存を読む経路（`today.day == world.day − 1`）と、新しく足した拒む行に、試験が無い**（状態：確認済み。読んだかぎり、ロジックは正しい）
  - 対象：`src/sim/game.cpp:271`・`:291`、`tests/sim_tests.cpp`（`testSaveResumeSameAsContinuous`）
  - 発生条件：資金が尽きたあとの自動保存を「つづきから」読むとき。
  - 影響：今の条件は正しいと読んだ（下の「見て問題が無かったもの」(3)）。ただ、この例外の分岐は、どの試験も通らない。後で条件を少しでも変えて壊すと、正しい保存を「保存の日付が正しくありません」で拒むようになり、資金が尽きた店の記録を読めなくなる。発注の3つの拒み（知らない商品・数 0 以下・届く日が過去）と日付のずれにも、試験の行が無い。
  - 根拠：`sim_tests.cpp` の中で、`saveGame` と `loadGame` を呼ぶのは行 59〜79 だけで、資金が尽きる場面は無い。
  - 確認方法：S の試験を足す。`startCash` を小さくしたデータで、資金が尽きるまで回し、保存→読み込み→`stateHash` が一致することを見る。発注の届く日を過去に書き換え、照合の値を計算し直した保存は拒まれることも、同じケースの表で見る。

- **[P2] 画面の層が、場面の世界の種 `kSceneSeed` をまだ持っている**（状態：確認済み。今は何も漏れていない）
  - 対象：`src/ui/ui_app_view.cpp:30`・`:165`・`:170`・`:173`
  - 発生条件：preview の場面 `desk-day1`・`game-month`。
  - 影響：
    - 「はじめる」の経路は `newGameFromClock` に移った。一方で、場面の経路は `ui/` が世界の種を決めて `newGame` に渡したまま。`newGame(data, seed)` も `sim/public.h` で ui に見えたまま。
    - 本当の係数に届くには `normal` が要る。`ui → core/rng.h` が禁じられ、ui の読むヘッダーをたどっても `rng.h` に届かない（下の (2)）。だから今は作り直せない。設計 §3.5 の「種を持つのは world/ と sim/ だけ」は、まだ半分しか満たしていない。
  - 根拠：前回の指摘の確認方法（場面用は `sim/` の場面の関数から呼ぶ）のうち、場面の側は直っていない。
  - 確認方法：場面の種を `sim/` の側に置く（例：`newSceneGame(data)`）。

- **[P2] `check_layers.py` の正規化は、先頭が `.` のパスにしか効かない**（状態：確認済み。今のコードに違反は無い）
  - 対象：`scripts/check_layers.py:47-52`
  - 発生条件：ui の中で `#include "belief/../world/state.h"` や `#include "model/../core/rng.h"` と書いたとき。
  - 影響：どちらも `world/` や `core/rng.h` で始まらないので、検査を素通りする。
  - 根拠：`if target.startswith(".")` のときだけ `resolve()` している。
  - 確認方法：`..` を含むパスは、`posixpath.normpath` で正規化してから比べる。

- **[P2] 自動保存の移し先の名前を999個使い切ると、読めない保存を上書きする**（状態：確認済み。頻度はごくまれ）
  - 対象：`src/ui/ui_app_view.cpp:271-281`
  - 発生条件：`auto.unreadable-1.json`〜`-999.json` が全部あるとき。
  - 影響：ループが `break` しないまま抜け、`autoSaveChecked_ = true` になる。そのまま `saveGame` が、読めない `auto.json` を置き換える。
  - 確認方法：ループが空きを見つけられなかったら、`return false`（保存しない）にする。

- **[P2] `testBeliefIgnoresTrueParams` の「2つの世界」の比べ合いは、何も確かめていない**（状態：確認済み）
  - 対象：`tests/sim_tests.cpp:157-165`
  - 発生条件：いつも。
  - 影響：
    - 変えているのは、足した `eff_zz_hidden` の `priorMean` だけ（`back()` はその効果）。
    - この効果の原因 `hidden.construction` は `dayCauses` に無いので、値は 0 で、世界に一度も効かない。
    - だから、2つの世界はいつも同じになる。コメントの「観測に真の値の道があれば記録は違う」は成り立たない。
    - 評判の直し（M13）を捕まえているのは、星の値を見る行（:150-154）だけ。
  - 確認方法（E）：例を2つ挙げる。
    - 評判の内部値が同じ星の範囲の中で違う2つの状態から1日回し、`rep.level` の列が同じことを見る。
    - または、`eff_stockout_rep` の本当の係数だけが違う2つの世界で、欠品が無い日の記録が一致することを見る。

### 見て問題が無かったもの
- **(1) 評判を表示値にした直し**
  - `reputationShown(rep/1000.0)` は、内部値 0〜1000 の全部の整数で、`static_cast<int>(x*1000.0)` が元の整数に戻る（Python の IEEE double で確かめた）。境目の 200・400・600・800・1000 も同じ。`visibleStore` の `clamp(1 + rep/200, 1, 5)` と同じ星になる。
  - ほかの観測の道も見た。`dayCauses` のほかの値は、どれも本当の係数で動く状態から作っていない。
    - 天気・暦：外から決まる。
    - `price.*`：値札から作る。
    - `stock.freshness`：ロットの入った日から作る。
    - `stock.out_rate`：前の日の欠品の帯から作る。これは `ProductDay.stockout` と同じ元。
  - 本当の係数で動く状態は評判だけで、それが表示値になった。
  - `DaySummary`（客数＝来店の 0.9 倍の丸め、資金、粗利、費用）と `ProductDay`（売れ、欠品、売上、廃棄）から、係数が直接読める道は無い。どれも店長が見られる値か、それから決まる値。
  - 星が替わる日を見れば、`eff_stockout_rep` に幅の粗い手がかりは得られる。ただしこれは、机の5段階の表示と同じ情報で、設計（観測 §2.1「`rep.level` の表示値」）のとおり。
  - 「なぜ？」（`why.cpp`）は、表示値の `rep.level` でも崩れない。
    - `eff_rep_attr` は linear で、log の形のような 0 の扱いは要らない。
    - 星が同じ日は寄与がちょうど 0 になり、項から外れる（`part == 0.0`）。星が替わった日だけ、1段分が出る。
    - 表示値は帯の上の端（平均 +0.1）なので、ロジットの取り分に少し偏りが出る。今の定数（`baseAttraction` 0・`outsideAttraction` −1.5・事前の平均 1.5）で見積もると、対数の差は 0.01 にも届かない。無視できる。
  - 観測の値は保存にも同じ表示値で入るので、`stateHash` は保存→再開で一致する。
- **(2) 種を sim/ に移した直しと `check_layers` の規則**
  - ui の読むヘッダーを、間接のものまでたどった。`sim/public.h`・`sim/autoplay.h`・`belief/*.h`・`observe/obs_log.h`・`model/effects.h`・`core/game_data.h`・`core/calendar.h`・`world/public.h`・`platform/ui_style.h` で、そこから `core/rng.h`・`world/state.h`・`world/true_params.h`・`world/day.h`・`observe/record.h` には届かない。
  - `newGameFromClock` は時計の値を FNV に通すだけで、判定の決定性には入らない。
  - `beliefSeed` は `deriveSeed` の結果で、ui はそれを作り直す関数に届かない。
- **(3) 読み込みの検査**
  - ふつうの朝の保存：`today.day == world.day`（`beginDay` が合わせる）。
  - 資金が尽きた日の保存：`advance` は `beginDay` の前に抜けるので、`g.today.day == world.day − 1` で、`gameOver` は真。条件のとおり受け付ける。
  - 発注：朝の `receiveOrders` が、届く日が今日の発注を消す。リードタイム 0 の発注は、その場で受け取る。だから、ふつうの保存の届く日はいつも `> world.day` になる。資金が尽きた日の保存では `== world.day` が残りうるが、`<` だけを拒むので受け付ける。正しい保存を拒む道は見つからなかった。
  - `gameOver` は行 263 で、日付の検査（行 291）より先に読んでいる。
- **(4) 読めない自動保存を移す直し**
  - 「つづきから」で読めた場合は、`autoSaveChecked_` が立つので移さない。
  - 自動保存が無い場合は、何もしない。
  - 移せなかった場合は、保存しない。次の保存でもう一度試す。
  - 読めない保存を上書きしないことは、上の999個の場合を除いて満たしている。
  - `saveGame` の `.tmp` を `path += ".tmp"` にした直し（M18）は正しい。

### 完成条件ごとの所見（観点3に関わるもの）
- **情報の壁**：観測の側の漏れ（評判の内部値）は、新しく作る保存では塞がった。include の向きも、ui から本当の係数に届かない。不足は2つ。版を上げていないので、古い保存には漏れが残る。E の試験の後半は、何も確かめていない。
- **S・D**：新しく足した読み込みの検査は、ふつうの保存も、資金が尽きた日の保存も拒まないと読んだ。ただし、資金が尽きた日の経路には試験が無い。

### 未検証事項
- 試験・ビルドは実行していない。参考までに、Actions の run 46180039039（4e9deed の後に始まったもの）のログでは、落ちたのは `testOrderValidation` の1件（行 107。703deca で直されたもの）だけだった。`testBeliefIgnoresTrueParams` は合格していた。
- 4e9deed より前の版で作った保存が、実際に手元にあるか。
- `ui_app_view.cpp` の描画の部分は、保存・題名・場面の部分しか読んでいない。
- `headless_cli.cpp` が出す結果の JSON の中身は見ていない（`core/rng.h` を読み、種を引数から受け取るのは設計どおり）。
- 703deca・17a2665 はレビューの対象の外として、差分の一部しか見ていない。
