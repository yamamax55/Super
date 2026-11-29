作業は完了しました。`scripts/test-linux.sh` は16件全部合格（3,67 アサーション）ですが、`check_layers.py` だけは実行できていません（承認が必要で拒否されました）。

## 1. 変更したファイル

| ファイル | 変更 |
|---|---|
| `src/world/hidden.cpp`（新規） | `loadHiddenEvents`・`hiddenCausesOf`・`activeHiddenEffects`。英字のみ、BOM なし |
| `assets/events.json`（新規） | `hid_construction`（40〜70 日）と `hid_tv`（chance 0.03、3 日、u_049〜u_056 の8品） |
| `assets/effects.json` | 4行を id 順の位置に追加 |
| `src/world/true_params.cpp` | `eff_decoy_` で始まる効果の係数を 0 に（`normal` を引かない） |
| `src/observe/record.cpp` | `hidden.` で始まる原因を `DayCauses` から除く（`<iterator>` を追加） |
| `tests/hidden_tests.cpp`（新規） | `testHiddenEventsDeterministic` 1件 |

`build-app.ps1` と `tests/run.ps1` は層の `*.cpp` をまとめて拾うので、登録は不要です。

## 2. 実行した確認と結果

| コマンド | 結果 |
|---|---|
| `scripts/test-linux.sh testHiddenEventsDeterministic` | 合格（1件、370 アサーション） |
| `scripts/test-linux.sh` | 合格（16件、3,677 アサーション、失敗 0、-Werror） |
| `python3 scripts/check_docs.py` | 0 problem(s) |
| `python3 scripts/check_layers.py` | **未実行**（承認が必要で断られた）。代わりに差分の include を手で確認：`hidden.cpp` は `world/hidden.h`・`core/rng.h`・`vendor/json.hpp` と標準だけ |
| `git status --short` / `git diff` | 上の6ファイルだけ |

試験の中身は依頼の6点です。
- **本物の events.json**：問題 0 件。
- **固定の窓の境目**：39・71 日はオフ、40・70 日はオン。
- **同じ種・同じ日**：同じ値（0〜119 日、出来事の並びを逆にしても同じ）。
- **確率の出来事**：365 日中 30 日オン（種 20261129。10回の始まりがそれぞれ3日間）。
- **壊れた行**：問題が出る。
- **囮の係数**：0。

MSVC のビルドと Actions はまだ一度も走っていません。

## 3. 未解決のこと・判断に迷ったこと

**依頼の検査一覧に足したもの**（不要なら削ってください）
- **窓の欠けの検査**：`from` だけ、`to` だけ、`from` が負の行を問題にしました。hidden.h は窓を `from >= 0` で見分けるので、負の `from` は検査を抜けて二度と発火しないためです。試験の `b_half`・`b_negative` の2行がこれに対応します。
- **試験に足した確認**：`recordDay` が `hidden.` を除くこと、`hid_tv` の候補が chilled の全商品と一致すること、型の違う行が1件の問題になること、ファイルが無ければ問題 0 件になること。

**決めたこと**
- **0 日より前は引かない**：確率の出来事は窓の日が負になるところで打ち切り、開始日にイベント進行中の日 0 はありません。
- **問題のある行は残す**：`loadGameData` と同じ作りです。型の誤りだけは「1件の問題と表は空」にしました。
- **`from`/`to` と `chance` の「両方ある」**：欄があるかどうかで判定します。`"chance": 0` と窓の両方がある行は問題になります。
- **`activeHiddenEffects` の id 順**：並べ替えず、`loadHiddenEvents` が並べた順に依存します。

**設計書・見出しとの食い違い**（直していません）
- **開始の重なり**：`docs/detail-world-model.md` §3.4 は「続いている間は新しく始まらない」（先の開始が品を決める）ですが、hidden.h は「一番遅い始まりが勝つ」です。hidden.h に合わせました。重なった日は品が切り替わり、発火率もわずかに上がります。
- **工事の原因**：設計書 §8 の表は `hidden.construction[east]`（地区 east）ですが、依頼どおり `hidden.construction`（全地区）にしました。
- **鍵の表**：§3.5 に `hidden2`（品のくじ）の行がありません。
- **true_params.h のコメント**：式に囮の例外が書かれていません。
- **`products` の検証**：`loadHiddenEvents` の引数に `GameData` が無いので、商品 id が実在するかは調べられません。試験だけが担保しています。

**ほかに読んだファイル**
- 依頼の一覧以外に、書くために必要な最小限を読みました：`core/game_data.{h,cpp}`、`model/effects.h`、`core/rng.cpp`、`world/{day.h,true_params.h}`、`observe/record.h`、`observe/obs_log.h`、`tests/{test_paths.h,world_day_tests.cpp,sim_tests.cpp,run.ps1}`、`scripts/{test-linux.sh,check_layers.py}`、`src/build-app.ps1`、`tasks/m2/task.md`。
