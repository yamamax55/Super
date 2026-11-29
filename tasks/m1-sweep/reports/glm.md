# GLM の作業員の報告（m1-sweep）

下は報告そのまま。

---

15件すべて実装しました。Linux の試験は全合格ですが、`python3 scripts/check_layers.py` は実行できず（承認が必要と出て拒まれた）、UI の 2 ファイルはローカルでコンパイルできていません。両方は未検証です。

## 1. 変更したファイル

- `src/observe/record.cpp` — B2：売れの行の無い商品の廃棄に、日の行を商品 ID の順の位置で足す。
- `src/world/day.cpp` — B8：営業のある最後の時間帯のレジが 0 人なら見切りは売らない。
- `src/sim/game.cpp` — B10（`setFlyer`・`startExperiment` の `Locked`）、B15（読み手の終わりの一致検査）、B18（`guide()` が `doneWhen` を入れる）。
- `src/sim/public.h` — B18（`GuideCard.doneWhen`）。B10 の新しい `Locked` の文言もコメントに足しました。
- `src/books/goals.cpp` — B16：基礎点の整数比べ。
- `src/ui/ui_models.cpp` — B11：年をまたぐとき列名に年を付ける。
- `src/ui/ui_app_view.cpp` — B18（「1日進める」ボタン）、B14（コメント）。
- `scripts/check_layers.py` — B4（中の `..` を `posixpath.normpath` で正規化）、B12（規則 4 本）。
- `tests/world_day_tests.cpp` — B2 の G 行（`#include "observe/record.h"` も足した）。
- `tests/markdown_tests.cpp` — B8 の G 行。
- `tests/causal_tests.cpp` — B10 の G 行 2 本、B5 の `REQUIRE`。
- `tests/sim_tests.cpp` — B15・B6・B17 の `bad[]` の 6 行。
- `tests/goals_tests.cpp` — B16 の行。
- `tests/game_data_tests.cpp` — B7・B13・B17 の行。
- `tests/guide_tests.cpp` — B17 の S の行。

`tests/flyer_tests.cpp` は変えていません。新しい `TEST_CASE` はありません。BOM 付きの 3 ファイル（`game.cpp`・`ui_app_view.cpp`・`ui_models.cpp`）は `git diff` に 1 行目が出ていないので、BOM は残っています。

## 2. 実行した確認と結果

- `scripts/test-linux.sh`（最終版）：33 ケース全部合格、24187 アサーション中 24187 合格、0 失敗（変更前は 24154）。
- `python3 scripts/check_docs.py`：0 件。
- 直しを一時的に外したとき（B2・B8・B10・B15・B16 とも外した行が落ち、戻しました）：

| 項目 | 試験 | 外したときの失敗 |
|---|---|---|
| B2 | `testSaleBoundaries` | 1 件：`a_sold:0 u_019:2`（`m_never_sold` の行が無い） |
| B8 | `testMarkdownBoundaries` | 2 件：売上が空でない、売れる前の在庫が 80 のところ 0 |
| B10 | `testCausalCommandBoundaries` | 161 行が失敗（チラシが `Locked` でなく 0）。167 行も別に外して失敗（実験が `Locked` でなく 0） |
| B15 | `testSaveRejectsMismatch` | 1 件：`end-flag.json` が読めてしまう |
| B16 | `testGoalCheck` | 1 件：0.7% ちょうどが未達になる |

- B15 で「資金が尽きた日の保存は読める」行（`back`）はそのまま通っています。
- `python3 scripts/check_layers.py`：**未実行**。代わりに Grep で静かに調べた範囲では、`src/` の `..` を含む include は vendor の 1 件だけ（対象外）で、`books/` の include は `books/*`・`core/calendar.h`・`observe/obs_log.h`・`<cmath>`・`<vector>` だけ、`world/` に `books/` の include はありません。0 件のはずですが、実行結果ではありません。

## 3. 未解決のこと・判断に迷ったこと

- **未検証の 2 つ**：`check_layers.py` の実行（上のとおり）と、`src/ui/ui_app_view.cpp`・`src/ui/ui_models.cpp` のコンパイル（`test-linux.sh` は `src/ui` をビルドしない）。読んでの確認だけなので、Actions のビルドと preview が必要です。
- **B2 の試験の置き場所**：担当内に `recordDay` を呼ぶ既存ケースが無かったので、`testSaleBoundaries` で直接 `recordDay` を呼び、手作りの `DayResult` で確かめました。「和が合う」形ではなく、1 本の `CHECK` で ID の順での挿入位置も見ています。
- **B7 で依頼の表に無い行**：バグ一覧の B7 が「`startRegisters + startStockers` の超過」も挙げているので、その 2 行（`crowded`）を足しました。不要なら外してください。
- **B8 の検証の範囲**：依頼どおり「全部 0」と `{1, 1, 1}` だけです。`{1, 1, 0}`（最後の時間帯だけ 0 人）は見ていないので、「どれかの時間帯が 0 なら売らない」誤実装と区別できません。
- **B16 の端**：依頼の式 1 本だけにしました。目標が負で売上 0・廃棄 0 だと「達成」になります（今は未達）。検査で弾かれるデータなので通常は起きません。
- **B4 の残り**：`"..\world\state.h"` のようなバックスラッシュの include は正規化されないままです（前からある範囲外）。
- **設計書は未更新**（担当外）：`detail-ui.md` U5（5枚目の札のボタン）、層の規則の `books/`、保存の拒否「保存の終わりが正しくありません」、廃棄の行、廃棄の率の整数比べ。
- **B2 の影響**：保存の形は変わりませんが、廃棄があったゲームの `stateHash` は変わります。
