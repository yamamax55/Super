# Super 構成・試験・M0 の手順の詳細設計書 v0.2

- 作成：2026-11-28、元：基本設計 B14〜B16。下書きは GLM の作業員（`tasks/dd-build/reports/glm-draft-20261128.md`）。司令塔が g4exlike の行の参照を抜き取りで確かめ（`build-app.ps1:36-39`・`tests/run.ps1:632`・`pch.ps1:21-22`、合っていた）、§0 で未決事項を決めた。

## 0. 司令塔の決定（v0.2）

| UD | 決定 | 理由 |
|---|---|---|
| UD-01 | 案のとおり。名前の置き換えだけの写しは行数とファイル数に数えない | 機械的な写しを分けても、レビューの量は変わらない |
| UD-02 | `src/build-app.ps1`。基本設計 B14 の木を直す | AGENTS.md §2 と `$PSScriptRoot` の形に合う |
| UD-03 | (a) `platform/` に置いたまま `tests/run.ps1` に登録する。AGENTS.md §2 に「`ui_layout_check`・`crash_log`・`asset_manifest` は例外」と書く | 試験を捨てずに済み、置き場所の木も変えない |
| UD-05 | 案のとおり `src/headless/` | — |
| UD-06 | 知らせの台帳は `src/sim/`（下の UD-24）、`guide_*` は `src/ui/` | 知らせは進行のまとめ役が出す |
| UD-12 | 案のとおり（資金が尽きた終わりは 0、`end: game_over`。`--days` 1〜3660。Actions で `random` も回す） | — |
| UD-14 | 案のとおり。保存の場所は引数で渡す | 試験とヘッドレスが本物の保存を書かない |
| UD-19 | 下書きの順（1a→1b→1c→2a→2b→3a） | 使い捨ての `app_main.cpp` を作らない |
| UD-21 | 案のとおり。M1-3 で reject に変える | — |
| UD-24・UD-28 | **進行のまとめ役の層 `src/sim/` を足す**。`sim/day_loop.*` が、`world/` の区間の処理（入荷・営業・評判の更新・帳簿）を呼び、続けて `observe/record`（観測の記録）・`belief/` の実験の集計・知らせを呼ぶ。`world/` は `observe/`・`belief/` を include しない。真の世界を外から進めるのは `sim/` だけで、`headless/`・`platform/`（`capture_ui` の通しの場面）・`ui/` の命令は `sim/` を通す。`sim/` は `world/`・`observe/`・`belief/`・`books/` を include してよく、`ui/` は `sim/` の公開の見出し（`sim/public.h`：命令の受付と見える状態）だけを include する | 層が互いを include し合うのを防ぎ、情報の壁の出入り口を1か所にする |
| UD-26 | 基本設計 B14 に `model/`・`sim/`・`headless/` と `src/build-app.ps1` を、AGENTS.md §2 のロジックの層の一覧に `model`・`sim` を足す。文書の名前は今の名前のまま（基本設計の冒頭の案内を正とする） | — |
| ほか | UD-04・07・08・10・13・15〜18・20・22・23・25・27 は案のとおりにし、M0 の §6.1 の調査と最初の Actions の run で確かめる | 読めば分かる・動かせば分かるもの |
| 照合で決めたこと（`tasks/detailed-design/reports/claude-crosscheck-20261128.md`） | 下の行。本文より優先する | — |
| 名前 | 観測の記録は `observe/record.*`（と `observe/obs_log.*`）。データの読み込みは `core/data_load.*`（`loadGameData`）。`json_load.*` は使わない | 世界モデル・保存の詳細設計に合わせる |
| include の向き（§1.2 の表の直し） | `model/` は `core/`・`ontology/`・`model/` を読んでよい。`world/` は `books/` を読んでよい（帳簿の関数は純粋）。`belief/`・`ui/` は `world/public.h` だけを読んでよい（ほかの `world/` は reject）。`ui/` は `sim/public.h` も読んでよい。見える状態の型は `world/public.h`、命令の型は `sim/public.h`（UD-24 の行の「見える状態」は `world/public.h` の誤り）。`ontology/` は `belief/` を読まない（`Affects` は `ui/` が作る） | 情報の壁の出入り口を決めた所に限る |
| `sim` の層 | §1.1 の木、§4 の `logic-syntax` の for 文、§4.1 の層の表に `sim` を足す | AGENTS.md §2 |
| ヘッドレス | `--policy` は省略できて既定は `keep`。`game_over`（資金が尽きた終わり）は終了コード 0・`end: game_over`。シナリオの期限の終わり（勝ちも負けも）は終了コード 0・`end: scenario_end`（m1-goals）。Actions の手は終了コードに加えて `result.json` の `end` が `completed` か `game_over` であることを確かめる | 世界モデル §6 |

- 元にしたもの：[基本設計書](basic-design.md)の B14・B15・B16、[g4exlike から使う資産](g4exlike-reuse.md)、`AGENTS.md`、`.github/workflows/check.yml`。タスクは `tasks/dd-build/`。
- 確かめたことには g4exlike のファイルの行番号を付ける。`build-app.ps1`・`tests/run.ps1`・`run-preview.ps1`・`pch.ps1` は、g4exlike の `prototypes/dxlib-title/` または `scripts/`・`tests/` にあるものを指す（Super にはまだ無い）。版は [g4exlike から使う資産](g4exlike-reuse.md) の書く `7015f66` とする（この作業場所の g4exlike の版は確認していない）。
- 作業員が読んだ g4exlike のファイルは上の4つと `vendor/VERSIONS.md`・`g4ex_pch.h` だけ。g4exlike の C++ のソースは読んでいない。だから「どのファイルが何を include するか」は、スクリプトから分かる範囲（どの翻訳単位が本体だけで、どれが試験にも入るか）しか書いていない。C++ の include の関係は M0-1 の最初の調査（§6.1）で埋める。
- **案** と書いた所は作業員の提案で、未決事項（§7）に載せてある。**依頼** は司令塔の決定、**B14** は基本設計にすでにある名前。

## 1. 置き場所

### 1.1 木

`名.*` は `名.h` と `名.cpp` の組。右端は出典（B14・依頼・案）と未決事項の番号。

```
src/                        ゲーム本体。名前空間 sm。include の根（「core/rng.h」のように src から見て書く）
  build-app.ps1             本体のビルド（AGENTS.md §2。B14 の木では scripts/ にある → UD-02）
  product_info.h            製品名と版。build-app.ps1 が読む                         案
  sm_pch.h                  PCH。g4ex_pch.h を写す                                    依頼
  app.ico                   実行ファイルのアイコン                                     UD-08
  platform/                 Windows・Direct3D 11 に依る部分と、窓の土台
    app_main.*              main。起動の引数を振り分ける
    d3d_device.*            装置
    display_settings.h
    ui_style.*              色・間隔・文字の既定値
    capture_ui.*            --capture-ui。場面の表
    ui_layout_check.*       窓の枠から文字が出ていないかの検査                         UD-03
    crash_handler.*         落ちた場所を記録する
    crash_log.*             記録を書き出す                                             UD-03
    sound_out.*             音の出力                                                  UD-20
    asset_manifest.*        素材の一覧と指紋の照合                                     UD-03
  core/                     標準 C++17 だけ。ほかの層を include しない
    rng.*                   draw(seed, purpose, key, day)
    calendar.h              暦
    json_load.*             ファイルを読んで JSON にする                               案
    save_version.*          saveVersion・rulesFingerprint の検査                        案
  ontology/
    ontology.*              型の表・関係の表・見え方・検査
    ontology_data.*         データからものと関係の事実を作る
    ontology_maker.h
  model/                    式だけ。状態を持たない。係数は引数で受ける                   依頼
    effects_eval.*          効果の表の form 6つの評価                                  案
    demand_eval.*           来店・買い物・商品の選び（B05）                              案
    wait_eval.*             待ち行列の近似（B06）                                       案
  world/                    真の世界。隠れた係数を持つ
    effects.*               真の係数で model/effects_eval を呼ぶ
    demand.*                真の係数で model/demand_eval を呼び、揺れを入れる
    store_ops.*             値札・発注・人・チラシ（B06）
    inventory.*             ロットの在庫
    day_runner.*            1区間の処理の順（B02）
    competitor.*
  observe/
    observation.*           観測の記録（B07）
  belief/
    belief_graph.*          仮説の図（B08.1）
    why.*                   なぜ？（B08.2）
    whatif.*                もし〜なら（B08.3）
    experiment.*            実験（B08.4）
    regression.*            最小二乗
  books/
    ledger.*                帳簿と月の損益（B09）
  ui/                       窓に渡す一覧と窓
    ui_<id>_model.*         一覧。ImGui を呼ばない
    <id>_view.cpp           窓。描画だけ
  headless/
    headless_cli.*          引数と終了コード                                           案・UD-05
    headless_run.*          N 日を回す                                                 案・UD-05
  vendor/                   imgui/ implot/ directxtk/ json.hpp VERSIONS.md LICENSE.MIT
tests/
  run.ps1                   試験のビルドと実行。ロジックの .cpp の一覧はここに置く
  main.cpp                  doctest の main                                            案・UD-10
  <モジュール>_tests.cpp     TEST_CASE を書く
  vendor/doctest/doctest.h
tools/
  import_products.py        products.csv を products.json にする（B13）
scripts/
  run-preview.ps1           場面を撮る（M0）
  pch.ps1                   PCH の計画と作成（M0）
  check_layers.py           include の向きの検査（M0）
  check_docs.py glm-worker.sh review-prompt.md    既にある
assets/                     ゲームが読むデータ（B13）と asset-manifest.json
assets-src/                 products.csv competitors.csv
```

- 窓の ID（B12.1）ごとに `ui_<id>_model.*`（一覧）と `<id>_view.cpp`（窓）を置く。`desk`・`floor`・`products`・`orders`・`staff`・`flyer`・`books`・`guide` は M1-8、`why`・`whatif`・`experiments`・`beliefs` は M2。
- `model/` の3つと `core/` の `json_load.*`・`save_version.*` の名前は案。各詳細設計書が別の名前を決めたらそちらを正とする。
- B14 の木に `model/` を足した（依頼）。B14 の「`world/` effects（効果の評価）」の評価の式は `model/` に移り、`world/effects.*` は真の係数を持って呼ぶだけになる。この文書は B14 を変えないので、B14 の文言の修正は司令塔が行う（§7 の UD-26）。

生成物でリポジトリに入れないもの（`work/`・`outputs/` は ignore 済み、AGENTS.md §3）:

| 場所 | 中身 | 作るもの |
|---|---|---|
| `outputs/super.exe` | 本体 | `src/build-app.ps1` |
| `outputs/assets/` | データの写し（`assets/*.json`） | 同上（案・UD-07） |
| `outputs/licenses/` | vendor のライセンスの文 | 同上（案・UD-25） |
| `work/app/` | 本体の .obj・依存の記録・PCH | 同上 |
| `work/tests/cache/` | 試験の .obj と `super-tests.exe` | `tests/run.ps1` |
| `work/tests/<8文字>/` | 試験の作業フォルダー（合格すれば消える） | 同上 |
| `work/preview/<場面>/` | PNG と `<場面>.ui.json` | `scripts/run-preview.ps1` |
| `work/headless/` | ヘッドレスの CSV・JSON | `super.exe --headless` |

保存と窓の配置は `%LOCALAPPDATA%\Super\`（依頼）。`imgui.ini` も同じフォルダーに置く（案・UD-14）。

### 1.2 include の向き

| 層 | include してよい | include してはいけない | 出典 |
|---|---|---|---|
| `core/` | 標準ライブラリ・`vendor/json.hpp`・`core/` | ほかの層すべて | 案・UD-21 |
| `ontology/` | `core/`・`ontology/` | `world/`・`observe/`・`belief/`・`books/`・`ui/`・`platform/` | 案・UD-21 |
| `model/` | `core/`・`model/` | `world/`・`belief/`・`ui/` | 依頼 |
| `world/` | `core/`・`ontology/`・`model/`・`world/` | `belief/`・`ui/`・`platform/` | 案・UD-21 |
| `observe/` | `core/`・`ontology/`・`model/`・`world/`・`observe/` | `belief/`・`ui/`・`platform/` | 案・UD-21 |
| `belief/` | `core/`・`ontology/`・`model/`・`observe/`・`belief/` | **`world/`**・`platform/` | 依頼・AGENTS.md §1 |
| `books/` | `core/`・`observe/`（`obs_log.h` だけ） | `world/`・`sim/`・`belief/`・`ui/`・`platform/` | UD-24（m1-books で決めた） |
| `ui/` | `core/`・`ontology/`・`observe/`・`belief/`・`books/` | **`world/`** | 依頼・AGENTS.md §1 |
| `platform/` | すべて（`world/` を含む） | なし | AGENTS.md §1（include を禁じているのは `belief/`・`ui/` だけ） |
| `headless/` | すべて（`world/` を含む） | なし | 案・UD-05 |
| `tests/` | ロジックの層すべて（`world/` を含む） | `platform/`・vendor（`json.hpp`・doctest を除く） | AGENTS.md §1 |

- `model/` のほかの禁止（`observe/`・`books/`・`platform/` を include しない）は案（UD-21）。式だけの層なので、上の層を include する理由は無いはずである。
- `world/` が `observe/` を include するか、`books/` が `world/`・`observe/` のどちら側に付くかは、B02.3（閉店の処理の順）と B07・B09 の詳細設計で決まる（UD-24）。決まるまで `check_layers.py` はこの2つを見ない。
- UD-24 の `books/` の分は m1-books で決めた：帳簿は観測の記録（`ObsLog`）だけから作るので、`books/` は `observe/` の側に付き、`observe/obs_log.h` を読む。真の世界（`world/`）は `books/` を読まない（読むと間接に `observe/` を読むことになる）。`check_layers.py` にこの規則を足すのはバグ一覧 B12。
- `platform/` と `headless/` は include してはいけない層が無いが、B01.1 は「`TrueWorld` を受け取る関数は `world/` と `observe/` の作りの関数だけ」と決めている。include の向きと、真の世界を外から進める方法とは別の問題なので、後者は UD-28 に置く。
- 一覧（`ui_<id>_model.*`）は ImGui を呼ばない。窓（`<id>_view.cpp`）だけが `vendor/imgui` を include する。売り場図の `<id>_view.cpp` は DirectXTK の SpriteBatch も include する（B12.2）。g4exlike でも `ui_desk_model.cpp` などは試験のビルドに入り（`tests/run.ps1:496-518`）、そこに imgui の .cpp は無い。
- include の向きは構造だけを見る。隠れた係数・隠れた原因の**値**が漏れないことは、試験 E（隠れた係数を変えても、観測が同じなら `belief/` の出力が変わらないこと、AGENTS.md §3）で確かめる。

### 1.3 決まり

1. 翻訳単位の基底名（拡張子を除いたファイル名）は、vendor を含めて全体で一意にする。.obj は層ごとに分けず `work/app/obj/` に平らに置く（`build-app.ps1:52,100`）。試験でも同じで、重なれば `run.ps1` が止まる（`tests/run.ps1:632`）。
2. include は `src/` から見た相対パスで書く（`#include "core/rng.h"`）。ビルドは `/I.`（本体）と `/I<repo>\src`（試験）を付ける（案）。
3. 標準ライブラリのヘッダーは、各ファイルが使うものを自分で include する。PCH（`src/sm_pch.h`）は強制に付けるだけ（`pch.ps1:6,41`）で、ソースは PCH が無くても `g++ -std=c++17 -fsyntax-only` を通るように書く（案）。g4exlike から写したファイルがこれを満たさないときは、写すときにヘッダーを足す。
4. 新しいロジックの `.cpp` は `tests/run.ps1` の一覧に登録する。`src/build-app.ps1` はその一覧を読む（AGENTS.md §2）。描画だけのファイル（`*_view.cpp`・`src/platform/`）と vendor は `src/build-app.ps1` にだけ登録する。UD-03 が決まれば `platform/` の例外をここに書く。
5. 日本語を含むソースは UTF-8 BOM 付き（AGENTS.md §2）。g++ は BOM を読み飛ばすので `logic-syntax` にも支えは無い（見込み。最初の M1-1 の Actions で確かめる）。
6. ロジックの層は `core`・`ontology`・`model`・`world`・`observe`・`belief`・`books`。AGENTS.md §2 の一覧に `model` を足す（規則の変更は司令塔）。

## 2. g4exlike から写すファイル

[g4exlike から使う資産](g4exlike-reuse.md) の行ごとに、写し先・変える点・依存を書く。「依存」は §冒頭に書いたとおりスクリプトから分かる範囲だけ。写し終えた行は `docs/g4exlike-reuse.md` の状態に取り込み元の版と変えた点を書く（AGENTS.md §1。この文書の担当外）。

| 順 | g4exlike のファイル（行数） | 写し先 | 変える点 | 依存（読んで確かめた範囲） | 段 |
|---|---|---|---|---|---|
| 1 | `prototypes/dxlib-title/vendor/`（imgui・implot・directxtk・json.hpp・VERSIONS.md・LICENSE.MIT）、`tests/vendor/doctest/` | `src/vendor/`（同じ構造）、`tests/vendor/doctest/doctest.h` | ソースは書き換えない（AGENTS.md §1）。`VERSIONS.md` は場所と場面の文言だけ直す（`--capture-ui all` は Super に無い。`build-app.ps1` は `src/` にある。`credits_text.h` は Super にあれば）。SpriteBatch を足すのは売り場図の段（UD-16） | 本体のビルドは vendor の .cpp を11個（imgui 4・backends 2・implot 2・directxtk 3）コンパイルし、`/I` に `vendor\imgui`・`vendor\implot`・`vendor\directxtk\Inc`・`\Src` を持つ（`build-app.ps1:42-47`）。全部 `/W3 /WX /DIMGUI_USE_WCHAR32`（`build-app.ps1:48`、`VERSIONS.md:12`）。`json.hpp` は PCH から include される（`g4ex_pch.h:41`）。doctest は試験のビルドだけ（`VERSIONS.md:16`） | M0-1a |
| 2 | `d3d_device.*`・`app_main.cpp`・`ui_style.*`・`crash_handler.*`・`crash_log.*`・`display_settings.h`（約 1,000） | `src/platform/`（同じ名前） | 名前空間 `title`→`sm`。製品名は `src/product_info.h` の `kProductName`（`build-app.ps1:145-148` が `kProductName="…"` と `kProductVersion="x.y.z"` を読む）。窓の題を `題###ID` に。保存の場所を `%LOCALAPPDATA%\Super` に。実行ファイルの名前 `g4exlike.exe`→`super.exe`（`crash_handler.cpp` は落ちた場所を `g4exlike.exe+offset` で書く: `build-app.ps1:188-189`）。環境変数の `G4EX_` を `SUPER_` に（案）。`app_main.cpp` の `--headless` の分岐は M1-5 まで外す（案） | `app_main.cpp`・`d3d_device.cpp`・`ui_style.cpp`・`crash_handler.cpp` は本体だけの翻訳単位（`build-app.ps1:36`）。`crash_log.cpp` は試験の一覧にあり（`tests/run.ps1:370`）、`tests/crash_log_tests.cpp`（`:332`）がある → UD-03。`app_main.cpp` が include する自前のヘッダーは読んでいない → UD-04 | M0-1b |
| 3 | `capture_ui.*`・`ui_layout_check.*`（約 4,800） | `src/platform/` | 場面の表を作り直す。g4exlike の120余りの名前（`run-preview.ps1:35,37`）を、Super は B12.3 の `title`・`desk-day1`・`floor-busy`・`books-month`・`why-rain-promo`・`experiment-result`・`game-month` に。宇宙の場面は消す。`selftest-overflow`・`selftest-fail` は残す（12 で終わることを `preview` が確かめる: `run-preview.ps1:11-12`）。M0 で作るのは `title` と selftest の2つだけで、ほかは各段で足す | `capture_ui.cpp` は本体だけ（`build-app.ps1:36`）。`ui_layout_check.cpp` は試験の一覧にあり（`tests/run.ps1:380`）、`tests/ui_layout_check_tests.cpp`（`:220`）がある → UD-03 | M0-1c（写しと削除）、M0-3a（`title`） |
| 4 | `battle_random.*`・`game_calendar.h`（約 240） | `src/core/rng.*`・`src/core/calendar.h` | 名前を世界の乱数に。`weatherRoll(seed, placeId, day)` の形（B04.3）を `draw(seed, purpose, key, day)` に。会戦の言葉を消す | `battle_random.cpp` は試験の一覧にある（`tests/run.ps1:359`）。`game_calendar.h` は一覧に無い（ヘッダーだけと見える。M1-1 で確認） | M1-1 |
| 5 | `save_reader.*`、`strategic_world_store.cpp` の版の検査の部分（約 300） | `src/core/save_version.*`（案の名前） | 形を流用、中身は書き直す（B11: `saveVersion`・`rulesFingerprint`。読み替えはしない） | `save_reader.cpp`（`tests/run.ps1:442`）と `strategic_world_store.cpp`（`:391`）は試験の一覧にある | M1-1（版の検査）、M1-7（保存→再開） |
| 6 | `ontology.*`・`ontology_data_refs.*`・`ontology_maker.h`（約 750） | `src/ontology/ontology.*`・`src/ontology/ontology_data.*`・`src/ontology/ontology_maker.h` | 型と関係の表を入れ替える（B03）。`ontology_data_refs` は B14 の名前 `ontology_data` に変える。`ontology_people.cpp`・`ontology_economy.cpp`（`tests/run.ps1:509-510`）は写さない | `ontology.cpp`・`ontology_data_refs.cpp` は試験の一覧（`tests/run.ps1:507-508`）。`tests/ontology_tests.cpp`（`:211`） | M1-2 |
| 7 | `why_record.h`・`why_breakdown.*`（約 250） | `src/belief/why_record.h`・`src/belief/why_breakdown.*`（B14 の「why」） | 値の ID を店の値に替え、一般化する（B08.2） | `why_breakdown.cpp` は試験の一覧（`tests/run.ps1:505`） | M2 |
| 8 | `company_books.*`・`margin_math.*`（約 400） | `src/books/ledger.*`（B14 の「ledger」）。`margin_math` の名前は B09 の詳細設計で決める | 店の損益に合わせる（B09） | 試験の一覧（`tests/run.ps1:536,590`）、`tests/company_books_tests.cpp`（`:246`）・`tests/margin_math_tests.cpp`（`:289`）。`company_books_json.cpp`（`:537`）は資産の表に無い。保存の形は M1-7 で決める | M1-6 |
| 8b | `economy_core.*`・`commodity_market.*`・`bom.*`、小売の会社の設計書 | 写さない | 考え方だけ参考にする | なし | — |
| 9 | `sound_out.*`・`sound_synth.*`・`audio_director.*`・`music_score.*`（約 600） | `src/platform/`（B14 の「sound_*」） | 鳴らし方だけ。曲は作り直す | `sound_out.cpp` は本体だけ（`build-app.ps1:36`）。`sound_synth.cpp`・`audio_director.cpp`・`music_score.cpp` は試験の一覧（`tests/run.ps1:541-543`） | M5（B16b）。`app_main.cpp` が `sound_out` を使っていれば M0-1b で最小限を写す（UD-20） |
| 10 | `asset_manifest.*`（約 370） | `src/platform/`（UD-03） | そのまま。素材の一覧は空から。`build-app.ps1:245-252` は `assets/asset-manifest.json` と `assets/portraits/` を実行ファイルの横に写すが、肖像の部分は切る | 試験の一覧（`tests/run.ps1:544`）、`tests/asset_manifest_tests.cpp`（`:252`） | 素材を最初に入れる段（UD-27） |
| 11 | `guide_encyclopedia.*`・`guide_tips.*`・`guide_terms.*`・`notice_ledger.*` | `notice_ledger.*` は B14 に場所が無い（UD-06）。`guide_*` は事典の窓と一緒に `src/ui/` で、要る分だけ | 事典・こつ・知らせ。Super の事典はオントロジーから作る（B12.1） | 4つとも試験の一覧（`tests/run.ps1:502-504,530`）。`tests/guide_tests.cpp`（`:210`）・`tests/notice_ledger_tests.cpp`（`:241`） | 知らせは 1日の進行（M1-5）、事典は M1-8 |
| 12 | `headless_cli.*`・`headless_run.*`（約 770） | `src/headless/`（案・UD-05） | N 日を回す形だけ流用する。引数・出力・終了コードは §5.3 | 試験の一覧（`tests/run.ps1:379,407`）。`tests/headless_run_tests.cpp`（`:139`） | M1-5 |
| 13 | `tests/run.ps1`・`prototypes/dxlib-title/build-app.ps1`・`scripts/*.ps1`・`scripts/review-prompt.md` | `tests/run.ps1`・`src/build-app.ps1`・`scripts/run-preview.ps1`・`scripts/pch.ps1` | §3 | `tests/run.ps1` は `find-windows-sdk.ps1`・`build-slots.ps1`・`obj-cache.ps1`・`pch.ps1` を dot-source し（`tests/run.ps1:49-55`）、`-Related` で `related-tests.ps1` を読む（`:751-752`）。`build-app.ps1` は `obj-cache.ps1`・`pch.ps1`（`build-app.ps1:59-60`）と `build-slots.ps1`（`:195`）を読む。アイコンは `make-app-icon.ps1` が `assets-src/svg/app/app-icon.svg` から作る（`build-app.ps1:143`） | M0-2a・M0-2b・M0-3a |
| 14 | `AGENTS.md`・`CLAUDE.md`・`tasks/README.md`・`tasks/_template/`・`.claude/skills/dev-cycle/` | Super にすでにあるもの: `AGENTS.md`・`CLAUDE.md`・`tasks/_template/`（`task.md`・`worker-prompt.md`・`progress.md`・`checks.md`）。`tasks/README.md` はこの作業場所に無い | この文書の担当外。残るのは AGENTS.md §2 の一覧に `model` を足すことと、UD-02 | なし | 済みかどうかは司令塔が資産の表の状態に書く |

### 2.1 スクリプトから分かったこと

- 本体だけの翻訳単位（`build-app.ps1:36,40`）: `app_main.cpp`・`d3d_device.cpp`・`ui_style.cpp`・`ui_shell_view.cpp`・`ui_windows_view.cpp`・`ui_wallet_view.cpp`・`ui_map_icons.cpp`・`game_screen_view.cpp`・`sound_out.cpp`・`crash_handler.cpp`・`title_screen_view.cpp`。このうち資産の表に無い6つ（`ui_shell_view`・`ui_windows_view`・`ui_wallet_view`・`ui_map_icons`・`game_screen_view`・`title_screen_view`）は、`app_main.cpp` が使っているかもしれない。写すかどうかは UD-04 の調査で決める。
- 試験にも入る翻訳単位のうち資産の表にあるもの: `battle_random`・`save_reader`・`ontology`・`ontology_data_refs`・`why_breakdown`・`company_books`・`sound_synth`・`audio_director`・`music_score`・`asset_manifest`・`guide_terms`・`guide_encyclopedia`・`guide_tips`・`notice_ledger`・`headless_cli`・`headless_run`・`ui_layout_check`・`crash_log`（`tests/run.ps1` の一覧）。つまり g4exlike では、窓の絵を描かない部分は全部試験のビルドでコンパイルできていた（Direct3D・ImGui を含まない。リンクは Windows のライブラリに依る: `tests/run.ps1:635`）。Super でも、`src/platform/` に置いたまま試験に入れる物が出てくる（UD-03）。
- `app.ico`・`product_info.h`・`credits_text.h` は `build-app.ps1` が名前で持つ（`build-app.ps1:143,145-151,262`）。`credits_text.h` は題名の画面のクレジットの行で、ライセンスの文の一覧と一緒に直す（`VERSIONS.md:14`）。Super に題名の画面のクレジットを置くかは UD-08・UD-25 と一緒に決める。

## 3. スクリプトを Super に合わせる変更点

### 3.1 共通

| 項目 | g4exlike | Super |
|---|---|---|
| ソースの根 | `prototypes/dxlib-title/`（`build-app.ps1:25`、`tests/run.ps1:28`） | `src/`。`src/build-app.ps1` は `$PSScriptRoot` をそのまま使える |
| リポジトリの根 | `$src/../..`（`build-app.ps1:26`） | `$src/..` |
| 実行ファイル | `outputs/g4exlike.exe` | `outputs/super.exe` |
| 試験の実行ファイル | `work/tests/cache/g4exlike-tests.exe`（`tests/run.ps1:682`） | `work/tests/cache/super-tests.exe` |
| 旗（本体） | `/nologo /c /std:c++17 /EHsc /utf-8 /MT /O2 /W3 /WX /DUNICODE /D_UNICODE /DNDEBUG /DIMGUI_USE_WCHAR32`（`build-app.ps1:48`） | 同じものに `/fp:precise` を明示して足す（B04.4） |
| 旗（試験） | `/nologo /std:c++17 /EHsc /MT /utf-8 /DUNICODE /D_UNICODE /I<ソースの根>`（`tests/run.ps1:634`） | 同じものに `/fp:precise` と `/I<repo>\tests` を足す（案） |
| 環境変数 | `G4EX_TEST_VCVARS`（`tests/run.ps1:43-44`）、`G4EX_PCH`（`pch.ps1:25`）、`G4EX_BUILD_SLOTS`・`G4EX_OBJ_CACHE` | `SUPER_TEST_VCVARS`・`SUPER_PCH`（案）。ほかの2つは切るので無くなる |
| include の根（本体） | `/Ivendor\imgui /Ivendor\implot /Ivendor\directxtk\Inc /Ivendor\directxtk\Src`（`build-app.ps1:47`） | 同じものに `/I.` を足す（案。§1.3 の2） |
| 作業場所 | `work/`・`outputs/`（リポジトリの根） | 同じ |

`/fp:precise` は MSVC の既定なので、g4exlike は書いていない（`build-app.ps1:48`）。Super は規則として明示する。`/fp:fast` を足す変更があれば、この行を見れば分かる。FMA の縮約（`/fp:contract`）が既定で入るかどうかは確認していない（UD-13）。

### 3.2 `src/build-app.ps1`

切るもの（AGENTS.md §2「g4exlike の機械全体のビルドの枠・.obj の共有キャッシュ・E ドライブの台帳は使わない。PCH は使ってよい」）:

- 機械全体のビルドの枠: `scripts/build-slots.ps1`。`G4EX_BUILD_SLOTS`・`Enter-BuildSlot`・`Exit-BuildSlot`（`build-app.ps1:193-204`）。Actions の実行環境は毎回まっさらで、他の check-out と譲り合う必要が無い。
- .obj の共有キャッシュ: `scripts/obj-cache.ps1`。`Get-ObjCacheRoot`・`Get-ObjCacheToolchain`・`Restore-ObjCacheEntry`・`Save-ObjCacheEntry`・`Limit-ObjCacheSize`（`build-app.ps1:59,61-62,115-124,213,215`）。
- E ドライブの台帳: PCH の共有の置き場 `E:\g4exlike-cache\pch\`（`pch.ps1:9,27`）。
- 宇宙の素材の写し: `assets/icons/`・`portraits/`・`badges/`・`symbols/`・`backgrounds/`（`build-app.ps1:236-260`）。

残すもの: 同じ check-out の中での差分ビルド（依存の記録 `cl /sourceDependencies`、`build-app.ps1:76-113,205-212`。オプションの指紋、`:54-74`）、レスポンスファイル（`:130-139,186-191`。cmd.exe の 8191 文字の限度のため）、PCH、`/DELAYLOAD`（`:8,50`。装置を作らない `--headless` では D3D を読まない）、リンクの `/WX` と `/MAP`（`:190`）。

| g4exlike の行 | 中身 | Super での変え方 |
|---|---|---|
| 3, 15, 190, 273 | 出力 `outputs/g4exlike.exe` | `outputs/super.exe`。`/MAP` は `work/app/super.map` |
| 25-30 | 場所 | `$repo = $src/..`。ほかはそのまま |
| 36, 40 | 本体だけの翻訳単位（`$drawSources`） | `src/platform/` の .cpp を、`platform/app_main.cpp` のようにフォルダー付きで並べる。一覧は M0-1b の調査で確定する（UD-04） |
| 37-39 | `tests/run.ps1` の本文から論理の .cpp を読む（`'prototypes/dxlib-title/([A-Za-z0-9_]+\.cpp)'`）。50 未満なら止める | 正規表現を `'src/([a-z_]+/[A-Za-z0-9_]+\.cpp)'` に。50 の下限は外す |
| 42-46 | vendor の .cpp（11個） | そのまま。SpriteBatch は売り場図の段で足す（UD-16） |
| 47 | `/I` | `/I.` を足す（案） |
| 48 | `$common` | `/fp:precise` を足す |
| 49-50 | `$libs`・`$delay` | そのまま写す。要らない物（`winhttp.lib`・`winsqlite3.lib` など）は、include を調べてから外す |
| 52, 100 | .obj の名前は基底名 | そのまま（§1.3 の1） |
| 54-74 | オプションの指紋 | 残す（UD-23）。`$toolchain` は `obj-cache.ps1` から取らずに、`$vsPath` と `VC\Tools\MSVC\` の下の最新のフォルダー名から作る（案） |
| 76-113 | 依存の記録 | 残す（UD-23） |
| 115-124, 213, 215 | 共有キャッシュ | 切る |
| 142-151, 184-185 | アイコンと版の情報（`product_info.h`・`app.ico`・`rc`） | `OriginalFilename` を `super.exe` に。アイコンは UD-08 |
| 193-204 | `build-slots.ps1` | 切る |
| 221-235 | データを実行ファイルの横に写す（長い一覧） | `assets/*.json` を `outputs/assets/` に（案・UD-07） |
| 236-260 | アイコン・肖像・紋章・背景 | 切る |
| 261-272 | ライセンスの文 | 残す（UD-25） |

### 3.3 `tests/run.ps1`

切るもの: `scripts/build-slots.ps1`（`tests/run.ps1:50-51,702,740,748,761,884-885`）、`scripts/obj-cache.ps1`（`:52-53,657,683-697,717-723`）、`scripts/related-tests.ps1`（`-Related`、`:751-757`）。引数の `-Parallel`・`-Repeat`・`-PauseSeconds` も切る（案・UD-09）。並列は機械全体の譲り合い（`Enter-TestRunMark`）と時間の記録（`durations.tsv`）の上に成り立っていて（`:759-875`）、Actions では要らない。

| g4exlike の行 | 中身 | Super での変え方 |
|---|---|---|
| 1-24 | 引数 `-Repeat`・`-PauseSeconds`・`-Filter`・`-Parallel`・`-Clean`・`-Related` | `-Filter`・`-Clean` だけ（案・UD-09） |
| 27-28 | 場所 | `$source = $repoRoot\src` |
| 33-41 | 作業フォルダー（8文字の名前。試験が保存を書く。MAX_PATH 260 のため） | 残す |
| 43-44, 888 | `G4EX_TEST_VCVARS` | `SUPER_TEST_VCVARS`（案） |
| 47-55 | dot-source が4つ | `pch.ps1` だけ。`find-windows-sdk.ps1` は、vcvars64.bat が INCLUDE と LIB を設定するなら要らない（`:47-48` の注釈。UD-17） |
| 57-88 | 内容の hash と依存の記録 | 残す |
| 95-630 | `$units`（`tests/*.cpp` と `prototypes/dxlib-title/*.cpp`） | `tests/*.cpp` と `src/<層>/*.cpp` |
| 631-632 | 基底名の重複の検査 | 残す |
| 634 | `$options` | `/nologo /std:c++17 /EHsc /MT /utf-8 /fp:precise /DUNICODE /D_UNICODE /I"<repo>\src" /I"<repo>\tests"`（`/fp:precise`・`/I tests` は案） |
| 635-640 | リンクするライブラリと Windows SDK の追加のパス | ライブラリは要るものだけ。SDK の追加のパスは `Find-WindowsSdk` と一緒に切る（UD-17） |
| 642-653 | `build.lock`（同じ check-out で1度に1つ） | 残す（案） |
| 655-668 | PCH の計画とオプションの指紋 | 残す（共有キャッシュは無し） |
| 669-672 | ソースを全部 hash する | 残す。`src\vendor` は対象外にする（`json.hpp` は PCH の鍵が覆う: `pch.ps1:13-16`）（案） |
| 674-681, 700-724 | コンパイル（`/MP`・レスポンスファイル）と依存の記録 | 残す。キャッシュへの保存（`:717-723`）は切る |
| 682-697 | `g4exlike-tests.exe` と共有キャッシュ | `super-tests.exe`。キャッシュは切る |
| 725-749 | リンクの印（stamp）と実行ファイルを作業フォルダーへ写す | 残す |
| 822-834 | 実行: `& $testExe $assetsDir -tc=<Filter> -ns -npf` | 残す。`$assetsDir = $repoRoot\assets`。Filter が1件も合わなければ失敗にする（`:6-8` の約束を、単一プロセスでも `-ltc` の一覧（`:783-786`）で確かめる）。Filter が無いときに0件でも失敗にする（案） |
| 881-895 | 後始末（合格したら作業フォルダーを消す） | 残す |

`-ns` は名指しされた skip の試験だけを走らせ、`-npf` は doctest のメッセージにフォルダーを付けない（`:769-774`）。

### 3.4 `scripts/run-preview.ps1`

| g4exlike の行 | 中身 | Super での変え方 |
|---|---|---|
| 3-25 | 説明（場面の一覧・終了コード） | Super の場面と `outputs/super.exe` に書き直す |
| 28-31 | 引数 `-Name`・`-TimeoutSeconds`（10〜900、既定 300）・`-MockUi` | そのまま |
| 34-37 | 場面の一覧（`$scenes`） | Super の場面（M0 は `title`・`selftest-overflow`・`selftest-fail`）。`capture_ui.cpp` の表と同じに保つ（`:34`） |
| 38, 45-50 | 根を `git rev-parse --show-toplevel` で取り、`outputs/g4exlike.exe` が無ければ 2 | `outputs/super.exe`。ほかはそのまま |
| 52-54 | `work/preview/<Name>`。古い PNG・JSON を消す | そのまま |
| 56-62 | 起動: `--capture-ui <Name> --out <dir> --dump-ui-tree [--mock-ui]`。標準出力を読み、`WaitForExit` で待つ | そのまま |
| 63-79 | 124（時間切れ）・`EXIT=<code>` の行・PNG の一覧・`exit $code` | そのまま |

- 終了コードは 0（場面の検査に合格）・12（不合格）・2（実行ファイルが無い、場面の名が違う）・124（時間切れ）（`:20-23`）。AGENTS.md §2 の「終了コード 0 は場面の検査も合格、12 は失敗」と同じ。
- WARP で 1920×1080 にする仕組み（AGENTS.md §2）は `capture_ui`・`d3d_device` の中にあるはずで、読んでいない（UD-15）。
- 本体は GUI の実行ファイル（`/SUBSYSTEM:WINDOWS`、`build-app.ps1:190`）なので、終了コードを取るときはこのスクリプトと同じく `WaitForExit`（`:66`）か `Start-Process -Wait -PassThru` で待つ。PowerShell から直接起動したときに待つかどうかは版で違うので、それに頼らない。

### 3.5 `scripts/pch.ps1` と `src/sm_pch.h`

| g4exlike | Super |
|---|---|
| `$script:PchFormat = 'g4exlike-pch-1'`（`pch.ps1:21`） | `'super-pch-1'` |
| `$script:PchHeader = 'g4ex_pch.h'`（`:22`） | `'sm_pch.h'` |
| `$env:G4EX_PCH`（`:25`） | `$env:SUPER_PCH`（案） |
| ソースの根 `prototypes\dxlib-title`（`:26`） | `src` |
| 置き場所: 共有キャッシュの横（`E:\g4exlike-cache\pch\<kind>-<key>`）。キャッシュが無ければ呼び出し元の work フォルダー（`:9,27`） | 呼び出し元の work フォルダーだけ（`work/app/pch/<kind>-<key>`・`work/tests/cache/pch/<kind>-<key>`） |
| 鍵: 形式・種類・オプション・ツールチェーン・`g4ex_pch.h` と `vendor/json.hpp` の内容・フォルダー（`:30-35`） | `sm_pch.h` と `vendor/json.hpp` の内容。ほかは同じ |
| `g4ex_pch.pch`・`g4ex_pch.obj`（`:38-39`） | `sm_pch.pch`・`sm_pch.obj` |
| ミューテックス `g4exlike-pch-<key>`（`:54`） | `super-pch-<key>`。同じ check-out で2つ同時に作らないために残す |
| `/Yu`・`/FI`・`/Fp` の引数（`:41`） | そのまま |

`src/sm_pch.h` は `g4ex_pch.h` と同じ中身（標準ライブラリのヘッダーと `vendor/json.hpp`、`g4ex_pch.h:5-41`）。`<windows.h>` は入れない（`:4`。NOMINMAX とそのマクロのため）。リポジトリのヘッダーも入れない（`:2-3`。変えるたびに全部を作り直すことになる）。

## 4. GitHub Actions

`.github/workflows/check.yml` には `docs`（Linux）と `windows-toolchain`（Windows）がある。B15 に従って4つの job を足す。最終的な形の骨組みだけを書く。手は段ごとに足す（表の「足す段」）。

| job | 実行環境 | 中身 | 足す段 | 成果物 |
|---|---|---|---|---|
| `layers` | `ubuntu-latest` | `scripts/check_layers.py` | M0-2b | なし |
| `logic-syntax` | `ubuntu-latest` | g++ でロジックの層の構文を確認 | M0-2b | なし |
| `build-test` | `windows-latest` | `src/build-app.ps1`・`tests/run.ps1`・ヘッドレス | M0-2a（ビルド）、M0-2b（試験）、M1-5（ヘッドレス） | ヘッドレスの CSV・JSON |
| `preview` | `windows-latest` | `src/build-app.ps1`・`scripts/run-preview.ps1` | M0-3a | PNG と `.ui.json` |

B16 は `build-test`・`preview` を M0-3 に置いている。M0-2 の完成条件には Actions でのビルドの根拠が要るので、`build-test` は M0-2 から足す（UD-19）。

```yaml
  layers:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - name: Check the include directions
        run: python3 scripts/check_layers.py

  logic-syntax:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - name: Syntax-check the logic with g++
        shell: bash
        run: |
          g++ --version | head -n 1
          for dir in core ontology model world observe belief books; do
            for file in src/"$dir"/*.cpp src/"$dir"/*.h; do
              [ -e "$file" ] || continue
              g++ -std=c++17 -fsyntax-only -Isrc "$file"
            done
          done

  build-test:
    runs-on: windows-latest
    timeout-minutes: 60
    steps:
      - uses: actions/checkout@v4
      - name: Build the game
        shell: pwsh
        run: ./src/build-app.ps1
      - name: Run the tests
        shell: pwsh
        run: ./tests/run.ps1
      # M1-5 から（ヘッドレスが入る段）。
      - name: Headless, 365 days, 20 seeds
        shell: pwsh
        run: |
          foreach ($policy in 'keep', 'random') {
            foreach ($seed in 1..20) {
              $out = Join-Path $PWD.Path "work/headless/$policy/s$seed"
              New-Item -ItemType Directory -Force $out | Out-Null
              $arguments = "--headless --days 365 --seed $seed --policy $policy --out `"$out`""
              $process = Start-Process -FilePath ./outputs/super.exe -ArgumentList $arguments -WorkingDirectory $PWD.Path -NoNewWindow -Wait -PassThru -RedirectStandardOutput "$out/stdout.log" -RedirectStandardError "$out/stderr.log"
              if ($process.ExitCode -ne 0) { throw "headless ($policy, seed $seed) exited $($process.ExitCode)." }
            }
          }
      - uses: actions/upload-artifact@v4
        if: always()
        with:
          name: headless-${{ github.run_id }}-${{ github.run_attempt }}
          path: work/headless/
          if-no-files-found: ignore

  preview:
    runs-on: windows-latest
    timeout-minutes: 60
    steps:
      - uses: actions/checkout@v4
      - name: Build the game
        shell: pwsh
        run: ./src/build-app.ps1
      - name: Capture the scenes
        shell: pwsh
        run: |
          $failed = @()
          foreach ($scene in @('title', 'selftest-overflow', 'selftest-fail')) {
            ./scripts/run-preview.ps1 -Name $scene -TimeoutSeconds 600
            $expected = if ($scene -like 'selftest-*') { 12 } else { 0 }
            if ($LASTEXITCODE -ne $expected) { $failed += "$scene exited $LASTEXITCODE (expected $expected)" }
            if ($scene -eq 'title' -and @(Get-ChildItem "work/preview/$scene" -Filter *.png -ErrorAction SilentlyContinue).Count -eq 0) { $failed += "$scene wrote no PNG" }
          }
          ./scripts/run-preview.ps1 -Name no-such-scene
          if ($LASTEXITCODE -ne 2) { $failed += "an unknown scene exited $LASTEXITCODE (expected 2)" }
          if ($failed.Count -gt 0) { throw ($failed -join '; ') }
      - uses: actions/upload-artifact@v4
        if: always()
        with:
          name: preview-${{ github.run_id }}-${{ github.run_attempt }}
          path: work/preview/
          if-no-files-found: warn
```

- `shell: pwsh` は `windows-toolchain` と同じ書き方。`shell: bash` は `-e -o pipefail` 付きで動く。
- 成果物の名前に `github.run_id` と `github.run_attempt` を入れる。`upload-artifact@v4` は同じ run で同名の成果物を拒むので、再実行してもぶつからない。
- 場面の一覧（`title`・`selftest-overflow`・`selftest-fail`）は、場面ができるたびに `scripts/run-preview.ps1` の `$scenes` と一緒に足す（B12.3: `desk-day1`・`floor-busy`・`books-month`・`game-month` は M1-8、`why-rain-promo`・`experiment-result` は M2）。
- ヘッドレスは `Start-Process -Wait -PassThru` で待つ（§3.4）。`random` の方針も回すかは UD-12。
- `timeout-minutes: 60` は止まったときに job が残らないための上限（案）。
- `windows-toolchain` は `build-test` が通り始めたら外してよい（版は `requirements.md` に記録済みかどうかを確かめてから。UD-18）。`check.yml` 冒頭の注釈「コードが入るまでは…」は M0-2a で書き直す。
- `ubuntu-latest` に g++ が入っているか、日本語のフォントがあるか、WARP で 1920×1080 になるかは、この作業場所では確認できない（UD-15）。M0-2b・M0-3a の最初の run で確かめる。

### 4.1 `scripts/check_layers.py`

- 起動: `python3 scripts/check_layers.py`。引数なし（`check_docs.py` と同じ形、B14）。
- 終了コード: 違反が無ければ 0、1つでもあれば 1。
- 見るファイル: `src/` の下の `*.h`・`*.hpp`・`*.cpp`・`*.inl`（`src/vendor/` を除く）と `tests/*.cpp`。
- 層の判定: `src/` の直下のフォルダー名（`platform`・`core`・`ontology`・`model`・`world`・`observe`・`belief`・`books`・`ui`・`headless`・`vendor`）。`src/` の直下のファイル（`sm_pch.h`・`product_info.h`）は層 `root`。`tests/` は層 `tests`。木に無いフォルダーができたときは、層の表に足すまで落とす。
- include の解決: `#include "…"` は、include したファイルのフォルダー、次に `src/` を基準に解決する（§1.3 の2）。`src/vendor/` に解決したものは層 `vendor`。`#include <…>` と解決できなかったものは、禁じられたヘッダーの表（`windows.h`・`d3d11.h`・`dxgi.h`・`imgui.h`・`implot.h`・DirectXTK のヘッダー。大文字小文字を区別しない）に当たるかだけを見る。
- コメント（`//` と `/* */`）と文字列の中の `#include` は数えない。
- 出力: `src/ui/foo.cpp:12: ui -> world: 'ui/' must not include 'world/'` を違反ごとに、最後に `check_layers: <ファイル数> file(s), <違反数> violation(s)`。英語で書く（`check_docs.py` と同じかどうかは写すときに合わせる）。
- 規則はスクリプトの中の1つの表（層の対・種別・出典）に置く。規則を足したら、違反する include を一時的に書いて一度落とることを確かめてから戻す。

| 規則 | 種別 | 出典 |
|---|---|---|
| `belief` は `world` を include しない | reject | 依頼 |
| `ui` は `world` を include しない | reject | 依頼 |
| `model` は `world`・`belief`・`ui` を include しない | reject | 依頼 |
| `core`・`ontology`・`model`・`world`・`observe`・`belief`・`books`・`tests` は `platform` を include しない | reject | AGENTS.md §2（ロジックは標準 C++17 だけ） |
| 同じ8つの層は `windows.h`・D3D・ImGui・ImPlot・DirectXTK のヘッダーを include しない | reject | B14 |
| 同じ8つの層が include してよい vendor は `json.hpp` だけ | reject | AGENTS.md §1 |
| `core` はほかの層を include しない | warn（案） | UD-21 |
| 下の層は上の層を include しない（`core` < `ontology` < `model` < `world` < `observe` < `belief` < `ui`） | warn（案） | UD-21・UD-24 |

- `reject` は違反で落とす。`warn` は書くだけで落とさない。規則が固まったら `reject` に変える。
- `tests` は `world/` も `belief/` も include してよい（`model/` も）。情報の壁の試験 E は、隠れた係数を変えた2つの真の世界を作って `belief/` の出力を比べるので、両方を見る必要がある（AGENTS.md §3）。
- `world` → `observe` と `books` の位置は見ない（UD-24）。

## 5. 試験

### 5.1 `tests/` の作り

| 決まり | 中身 | 根拠 |
|---|---|---|
| 枠組み | doctest v2.5.3。`tests/vendor/doctest/doctest.h`。テストのビルドだけで使う | `VERSIONS.md:16`、AGENTS.md §1 |
| 実行ファイル | 1つ。`work/tests/cache/super-tests.exe`。`tests/*.cpp` と、`tests/run.ps1` の一覧にあるロジックの `.cpp` 全部をリンクする | g4exlike `tests/run.ps1:95-630,682` |
| main | `tests/main.cpp`（案）。`DOCTEST_CONFIG_IMPLEMENT` と `main`。`main` は `argv[1]` を `assets/` の場所として受け取り、残りを doctest に渡す | g4exlike は `& $testExe $assetsDir` の形で起動する（`tests/run.ps1:828`）。受け取り方の実体は読んでいない（UD-10） |
| 旗 | `/utf-8 /MT /fp:precise`。`/WX` は付けない | `tests/run.ps1:634`、§3.1 |
| 作業フォルダー | `work/tests/<8文字>/r1/`。試験が書くファイル（保存など）は、すべてこの中に相対パスで書く | `tests/run.ps1:33-41,823-825` |
| 一部だけ実行 | `tests/run.ps1 -Filter <doctest の filter>` | AGENTS.md §2、`tests/run.ps1:6-8` |
| 登録 | `TEST_CASE("関数名")`。各ケースは単独でも合格する（実行順に依存しない） | AGENTS.md §2 |
| 1つの段で増える試験 | 3件まで。部品は公開する関数1つに1件。6種（S・D・P・R・G・E）以外は書かない | AGENTS.md §3 |

### 5.2 置き場所と登録の決まり

- ファイルは `tests/<モジュール>_tests.cpp`。モジュールは `src/` の `.cpp` の基底名に合わせる（g4exlike では `tests/company_books_tests.cpp` と `company_books.cpp`、`tests/run.ps1:246,536`）。
- `TEST_CASE` の名前は被試験関数の名前（AGENTS.md §2）。種類（S・D・P・R・G・E）は名前に入れない。対応は `tasks/<id>/task.md` の試験の骨組みの表（`TEST_CASE` の名前と確かめること）が持つ。
- 1つの関数に種類の違うケースが2つ要るときは `<関数名>_<確かめること>` にする（案・UD-11）。同じ規則の入力だけが違う変種は、1つのケースの中の表にまとめる（AGENTS.md §3）。
- ロジックの `.cpp` を足すときの手順:
  1. `src/<層>/<名>.cpp` を `tests/run.ps1` の `$units` に足す。`src/build-app.ps1` はこの一覧を読む（AGENTS.md §2）。
  2. `tests/<名>_tests.cpp` が無ければ作り、`$units` に足す。
  3. 基底名がほかと重ならないことを確かめる（`tests/run.ps1:632` が重なれば止まる）。
  4. `tasks/<id>/task.md` の骨組みの表に書いた `TEST_CASE` の名前に合わせる。結果を決める規則・保存・決定性に触れる段では、表のほかに境界（0・上限・ちょうど・同時）を `task.md` に書いてから実装する（AGENTS.md §3）。

B16 の段と試験のファイルの対応。ファイル名は案で、`TEST_CASE` の名前と確かめることは各詳細設計書が決める（この文書では書かない）。

| 段 | 中身（B16） | 試験のファイル（案） | 種類（B16） |
|---|---|---|---|
| M1-1 | `core/rng`・`calendar`・保存の版の検査 | `tests/rng_tests.cpp`・`tests/calendar_tests.cpp`・`tests/save_version_tests.cpp` | S・D |
| M1-2 | オントロジーの写しと表の入れ替え、データの検査 | `tests/ontology_tests.cpp` | E |
| M1-3 | 効果の表の評価 | `tests/effects_tests.cpp` | R・D |
| M1-4 | 在庫のロット・発注・期限 | `tests/inventory_tests.cpp` | R |
| M1-5 | 需要（B05）と1日の進行（B02）、ヘッドレス | `tests/demand_tests.cpp`・`tests/day_runner_tests.cpp`・`tests/headless_run_tests.cpp` | P |
| M1-6 | 観測（B07）と帳簿（B09） | `tests/observation_tests.cpp`・`tests/ledger_tests.cpp` | B16 に書かれない |
| M1-7 | 保存→再開 | `tests/save_tests.cpp` | S |
| M1-8 | 画面の一覧と窓 | `tests/ui_<id>_model_tests.cpp`（一覧の関数だけ） | B16 に書かれない |

`tests/demand_tests.cpp` は AGENTS.md §4 の例に出てくる名前（在庫0の商品は売れず、代わりの商品へ流れる）。`model/` に置いた式の試験のファイル名（`tests/demand_tests.cpp` に合わせるか、`src/model/demand_eval.cpp` に合わせて `tests/demand_eval_tests.cpp` にするか）は、M1-5 の詳細設計が決める。

### 5.3 ヘッドレス

起動: `super.exe --headless --days N --seed S --policy keep` または `--policy random`（B15）。窓を作らず、Direct3D を読まない（`build-app.ps1:8`）。

| 引数 | 中身 | 必須 | 既定 |
|---|---|---|---|
| `--headless` | ヘッドレスで走る旗 | 必須 | — |
| `--days N` | 回す日数。1 以上。上限は M1-5 の詳細設計で決める | 必須 | — |
| `--seed S` | 世界の種。0 以上の整数。型は M1-1 の `core/rng` に合わせる | 必須 | — |
| `--policy keep` | 初期の決め方を変えない（発注・値札・人数・チラシをいじらない） | `keep` か `random` のどちらか | — |
| `--policy random` | 鍵つきの引き `draw(seed, "policy", key, day)` で毎日決める。同じ種なら同じ決め方（`"policy"` という purpose の名前は案） | 同上 | — |
| `--out <folder>` | 出力先 | 任意 | `work/headless/<policy>-s<seed>/`（案・UD-12） |

`random` の中身（何をどの範囲で変えるか）は M1-5 の詳細設計が決める。

出力（案。列と中身は M1-5 の詳細設計で確定する。UD-12）:

| ファイル | 中身 |
|---|---|
| `<out>/daily.csv` | 1行目は見出し。日ごとに1行。少なくとも `day`・`cash_end`・`stock_units`（在庫の合計）・`state_hash`（その日の閉店の後の状態の hash）を含む。売上・客数・廃棄・欠品の列は M1-5 で決める |
| `<out>/result.json` | 1回の実行について1つ: `seed`・`policy`・`days`（指定）・`days_run`（回った日数）・`end`（`completed`・`game_over`・`violation`・`crash`）・`violations`（引っかかった検査の一覧。日と内容）・`final_state_hash`・`elapsed_ms`（合計と1日の最大） |
| 標準出力 | 確認の行（`headless: policy=keep seed=1 days=365/365 exit=0` の形） |

`state_hash` と `final_state_hash` の定義は S・D の試験と同じものを使う（B11）。`elapsed_ms` の1日の最大は、B04.4 の目標 50ms を見るためのもので、Actions の job はこれで落とさない（実行環境の速さは当てにならない）。

終了コード:

| 終了コード | とき |
|---|---|
| 0 | N 日を回り終えて、検査に引っかかったものが無い |
| 2 | 実行できなかった。引数の誤り（必須の欠け・範囲の外・`policy` の値が違う・知らない旗）、`assets/` が見つからないか読めない（試験 E と同じ検査に落ちる）、`--out` に書けない |
| 12 | 回ったが、検査に引っかかった。落ちた（捕捉した例外・クラッシュ）、止まった（1日が終わらない、日が進まない）、負の在庫、負の資金（B15） |

- 12 のときは、引っかかった日の分まで CSV と JSON を書いてから終わる（どこで壊れたかを見るため）。
- ハンドラーが走らない落ち方（スタックの溢れなど）では OS の終了コードになる。0 では無いので Actions の job は落ちる。
- 資金が尽きて終わる（B09）のは、設計された終わりなので検査とは別にしたい（案。`end: game_over`）。このときの終了コードは未決（UD-12）。

## 6. M0 の段の分け方

B16 の M0-1・M0-2・M0-3 を、1本の PR が25ファイル・+600行までに収まるように6本の PR に分ける（案）。vendor の写しは行数に数えない（依頼）。ファイル数にも数れない（imgui・implot・directxtk だけで25を超える）。platform の写しも、取り込み元との差分が名前の置き換えだけの間は同じ扱いにする（UD-01）。これを認めないと `capture_ui.*`（約 4,800 行）が1本に収まらない。

| PR | 段（B16） | 中身 | 手で書く行数（見込み） | ファイル数（vendor・doctest を除く） |
|---|---|---|---|---|
| M0-1a | M0-1 | vendor・doctest・PCH のヘッダー・`product_info.h` | 約 20 | 3〜4 |
| M0-1b | M0-1 | platform の土台（窓・装置・様式・落ちた場所の記録・`app_main`） | 置き換えの差分、約 50〜150 | 10〜25（§6.1 の調査で確定） |
| M0-1c | M0-1 | `capture_ui`・`ui_layout_check`（場面の表を作り直す、宇宙の場面を消す） | 約 20（削除は数えない） | 4 |
| M0-2a | M0-2 | `src/build-app.ps1`・`scripts/pch.ps1`・Actions の `build-test`（ビルドまで） | 約 330 | 3 |
| M0-2b | M0-2 | `tests/run.ps1`・`tests/main.cpp`・`scripts/check_layers.py`・Actions の `layers`・`logic-syntax`・試験を実行する手 | 約 370 | 4 |
| M0-3a | M0-3 | `scripts/run-preview.ps1`・Actions の `preview`・題名の場面 | 約 150〜250 | 3〜4 |

- 行数は g4exlike の行数（`build-app.ps1` 274、`tests/run.ps1` 896、`run-preview.ps1` 80、`pch.ps1` 81）から、切る部分を除いて見込んだもの。
- 進める順は M0-1a → M0-1b → M0-1c → M0-2a → M0-2b → M0-3a（UD-19）。
- どの PR も保存・乱数・処理順・情報の壁に触れない。M0-1b 以外は10ファイル未満なので、AGENTS.md §6 の「小さな段」に当たる。独立レビューは省いてよく、目的・完成条件・実行した確認（版つき）・省略の理由を PR の本文に書く。M0-1b は10ファイルを超える見込みなので、同じ節の基準で独立レビューを1回行う。M0-3a の目視は省かない。
- それぞれの PR に `tasks/<id>/`（`task.md`・`progress.md`・`checks.md`）を1つ作る。GLM に渡すものは `worker-prompt.md` も書く（AGENTS.md §5・§8）。

### 6.1 最初の調査（PR にしない。司令塔）

M0-1b の前に、g4exlike の platform のファイルの依存を調べる。読むだけの GLM の作業員（`scripts/glm-worker.sh <id> --read-only`）に `#include "…"` の一覧を出させ、司令塔がそのうち数個を元のファイルで確かめる（AGENTS.md §8）。

- 対象: `app_main.cpp`・`d3d_device.*`・`ui_style.*`・`crash_handler.*`・`crash_log.*`・`capture_ui.*`・`ui_layout_check.*`・`display_settings.h` と、それらが include する自前のヘッダー。
- 出すもの: `tasks/<id>/task.md` に、(1) 各ファイルの include の一覧 (2) `app_main.cpp` が使う、資産の表に無いファイル（§2.1）(3) `product_info.h`・`credits_text.h`・`app.ico` を使う場所 (4) `G4EX_` の環境変数と `%LOCALAPPDATA%` を読む場所 (5) WARP・画面の大きさ・フォントを読む場所 (6) 名前空間 `title` の使われ方。
- 決まること: UD-04・UD-15・UD-20・UD-22 のうち、読めば分かるもの。M0-1b のファイルの一覧。

### 6.2 PR ごとの一覧と完成条件

**M0-1a vendor・doctest・PCH のヘッダー**

- ファイル: `src/vendor/**`（imgui・implot・directxtk・`json.hpp`・`VERSIONS.md`・`LICENSE.MIT`）、`tests/vendor/doctest/doctest.h`、`src/sm_pch.h`、`src/product_info.h`、`docs/g4exlike-reuse.md`（行1の状態）。
- 担当: 司令塔だけ。機械的な写しで、GLM に回すほどの量では無い。
- 完成条件:
  - [ ] `src/vendor/` と `tests/vendor/doctest/doctest.h` の各ファイルが、g4exlike `7015f66` の同じパスのファイルと同じ内容 — 確認: 司令塔が両側の `sha256sum` を比べ、件数を `checks.md` に書く
  - [ ] `src/vendor/VERSIONS.md` の版が AGENTS.md §1 と同じ（json 3.12.0・Dear ImGui v1.92.9b・ImPlot v1.1・DirectXTK may2026・doctest v2.5.3） — 確認: 文面を照合
  - [ ] `src/sm_pch.h` の include が `g4ex_pch.h` と同じ — 確認: `diff`（注釈の行だけが違う）
  - [ ] `python3 scripts/check_docs.py` が 0 件、Actions の `docs` が合格 — 確認: run の結果

**M0-1b platform の土台**

- ファイル（§6.1 の調査で確定）: `src/platform/` の `app_main.cpp`・`d3d_device.*`・`display_settings.h`・`ui_style.*`・`crash_handler.*`・`crash_log.*` と、`app_main.cpp` が要するもの。
- 担当: 司令塔が機械的に写し、`worker-prompt.md` に置き換えの一覧（名前空間・製品名・窓の題・保存の場所・実行ファイルの名前・環境変数）を書く。GLM が置き換える。司令塔が差分を全部読む。
- 完成条件:
  - [ ] 取り込み元との差分が、許した置き換えだけ — 確認: 司令塔がファイルごとに `diff -u <g4exlike> <Super>` を読む
  - [ ] 名前空間 `title` と `g4ex`・`G4EX` が `src/platform/` に残っていない — 確認: `grep -rn` が 0 件（題名の意味の `title` は数えない。名前空間だけを数える）
  - [ ] 保存の場所が `%LOCALAPPDATA%\Super` — 確認: `LOCALAPPDATA` を探して、その行を読む
  - [ ] 日本語を含むソースは BOM 付き — 確認: 各ファイルの先頭3 byte が `EF BB BF`
  - [ ] `check_docs.py` が 0 件、Actions の `docs` が合格 — 確認: run の結果
- この PR には `src/build-app.ps1` が無いので、ビルドの根拠は M0-2a で取る。

**M0-1c `capture_ui`・`ui_layout_check`**

- ファイル: `src/platform/capture_ui.*`・`src/platform/ui_layout_check.*`。
- 担当: 司令塔が機械的に写し、残す関数の一覧（引数の解析・PNG の保存・`--dump-ui-tree`・selftest 2つ・枠の検査）を `worker-prompt.md` に書く。GLM が、一覧に無い場面を消して include を整理する。司令塔が差分を読む。
- 完成条件:
  - [ ] 場面の表に Super の場面だけがある（この時点では selftest 2つ。`title` は M0-3a） — 確認: 場面の表を読む。g4exlike の場面の名前（`run-preview.ps1:35,37`。`title` と `selftest-*` は Super でも使うので除く）を探して 0 件
  - [ ] 宇宙の素材（艦・紋章・肖像・背景）を読む所が無い — 確認: `assets/icons`・`portraits`・`badges`・`symbols`・`backgrounds` を探して 0 件
  - [ ] BOM 付き、`check_docs.py` が 0 件 — 確認: M0-1b と同じ

**M0-2a 本体のビルド**

- ファイル: `src/build-app.ps1`、`scripts/pch.ps1`、`.github/workflows/check.yml`（`build-test` のビルドまで）。
- 担当: 司令塔が `worker-prompt.md` に §3.2・§3.5 の表を渡す。GLM が2つのスクリプトを書く。司令塔が差分を読み、Actions を緑にする。
- 完成条件:
  - [ ] Actions の `build-test` で `outputs/super.exe` ができ、警告が 0 — 確認: ログに `build-app: exit 0, warnings 0`（`build-app.ps1:218` の行）
  - [ ] `$drawSources`・`$vendorSources` に書いてあるのは `src/platform/` と vendor だけ — 確認: その2つの行を読む
  - [ ] `obj-cache`・`build-slots`・`E:\` が `src/build-app.ps1`・`scripts/pch.ps1` に無い — 確認: `grep` が 0 件
  - [ ] M0-1b・M0-1c のコンパイルの誤りをこの PR で直す — 確認: 直した箇所を `checks.md` に手戻りとして書く
- g4exlike の `build-app.ps1` は `tests/run.ps1` の本文から論理の .cpp を読む（`build-app.ps1:37`）。M0-2a の時点では `tests/run.ps1` がまだ無い（ファイルが無ければ `ReadAllText` は失敗する）。読む処理を M0-2b で足すか、M0-2a で一覧が空の `tests/run.ps1` を置くかは、司令塔が GLM の依頼文で選ぶ。

**M0-2b 試験のビルドと検査の道具**

- ファイル: `tests/run.ps1`、`tests/main.cpp`、`scripts/check_layers.py`、`.github/workflows/check.yml`（`layers`・`logic-syntax`・`Run the tests` の手）。
- 担当: GLM が `tests/run.ps1`・`tests/main.cpp`・`scripts/check_layers.py` を書く（§3.3・§4.1・§5.1 を渡す）。司令塔が `check.yml` を書き、差分を読む。
- 完成条件:
  - [ ] Actions の `build-test` の `Run the tests` が合格 — 確認: ログに `Completed 1 test run(s).`（`tests/run.ps1:881` の行）
  - [ ] `src/build-app.ps1` が `tests/run.ps1` の一覧から論理の .cpp を読む — 確認: `build-app.ps1` の正規表現の行と `tests/run.ps1` の `$units` を読む。M0 の時点では論理の .cpp が無いので、ログの `game A of B`（`build-app.ps1:128` の行）の B は `$drawSources` の数と一致する
  - [ ] `layers` が合格 — 確認: ログに `check_layers: … 0 violation(s)`
  - [ ] `logic-syntax` が動く（M0 では対象のファイルが無くてよい） — 確認: ログに g++ の版
  - [ ] `-Filter` に当たらない名前を渡すと失敗する — 確認: 最終版のコミットの上に `-Filter noSuchCase` を呼ぶ手だけを足した commit を別のブランチで回し、`Run the tests` が落ちること。run の番号を `checks.md` に書く
  - [ ] `check_layers.py` の規則が実際に落とす — 確認: `src/belief/` から `world/` を include する一時的なファイルを足した commit で `layers` が落ちること（同じ方法）

**M0-3a 題名の場面と preview**

- ファイル: `scripts/run-preview.ps1`、`.github/workflows/check.yml`（`preview`）、`src/platform/capture_ui.cpp`（`title` の場面）、`src/product_info.h`（題名の文字列）。
- 担当: 司令塔が題名の場面を書き、`check.yml` の `preview` を足す。GLM が `run-preview.ps1` を Super 向けに書き直す（§3.4 を渡す）。司令塔が PNG を目視する。
- 完成条件:
  - [ ] Actions の `preview` が合格 — 確認: ログに `title` の `EXIT=0`、`selftest-overflow`・`selftest-fail` の `EXIT=12`
  - [ ] 知らない場面の名前で 2 — 確認: 同じログに `Unknown preview: no-such-scene`
  - [ ] 題名の場面の PNG に Super の製品名が出ている。日本語が豆腐になっていない — 確認: 司令塔が成果物の PNG を Read で開いて見る（CLAUDE.md。他者に委任しない）
  - [ ] `check_docs.py` が 0 件 — 確認: run の結果

### 6.3 先回り

M0-1 の PR を司令塔が進めている間に、次の PR の、ファイルが重ならないものを GLM に回せる（AGENTS.md §8）。

- M0-2a の `src/build-app.ps1`・`scripts/pch.ps1`、M0-2b の `tests/run.ps1`・`scripts/check_layers.py` は、M0-1 とファイルが重ならない。作業場所を分けて（`work/glm/<id>`）先に書かせられる。
- 作業員の箱ではビルドが動かないので、書いたものが動くことは Actions でしか分からない。先に書かせた分は、M0-1 がマージされてから順に Actions で確かめる。
- `.github/workflows/check.yml` は M0-2a・M0-2b・M0-3a が触る。先回しで GLM に書かせると同じ所を変えることになるので、`check.yml` は各 PR で司令塔が順に変える。

## 7. 未決事項

「案」は作業員の提案。採るかどうかと、別の案は司令塔が決める。

| ID | 決めること | 案 | 関係 |
|---|---|---|---|
| UD-01 | 写しの行数とファイル数。platform の機械的な写し（約 6,000 行）を +600 行に数えるか。vendor を25ファイルに数えるか | 取り込み元との差分が名前の置き換えだけの間は、vendor と同じ扱いにする（数えない）。手を入れた差分（場面を消す、関数を足す）は数える | AGENTS.md §3・§6 |
| UD-02 | `build-app.ps1` の場所。AGENTS.md §2 は `src/build-app.ps1`、B14 の木は `scripts/` | AGENTS.md §2 に合わせる。スクリプトが `$PSScriptRoot` をソースの根として使う形を保てる（`build-app.ps1:25`）。B14 の木を直す | §1.1 |
| UD-03 | `ui_layout_check`・`crash_log`・`asset_manifest` の置き場所と試験への登録。B14 は `platform/`。AGENTS.md §2 は `src/platform/` を `build-app.ps1` にだけ登録する。g4exlike では3つとも試験の一覧にあり、試験のファイルがある | (a) `platform/` に置いたまま3つを `tests/run.ps1` に登録する（AGENTS.md §2 に例外を書く）。(b) 標準 C++ で書ける3つを `platform/` の外へ移す。(c) B14 のままにして、3つの試験を写さない（`asset_manifest`・`crash_log`・`ui_layout_check` の試験が無くなる） | B14・§2 |
| UD-04 | platform の写すファイルの最終一覧。`app_main.cpp` が、資産の表に無い `ui_shell_view`・`ui_windows_view`・`ui_wallet_view`・`ui_map_icons`・`game_screen_view`・`title_screen_view` を使うか | §6.1 の調査で決める。使っていれば、その呼び出しを消すか、最小限を写すかを司令塔が決める | §2.1 |
| UD-05 | ヘッドレス（`headless_cli`・`headless_run`）の置き場所。B14 に無い | `src/headless/`。`world/` を include するので `core/` には置けない | §1.1・§5.3 |
| UD-06 | `notice_ledger`・`guide_*` の置き場所。B14 に無い | 知らせの台帳は B02 の詳細設計で `core/` か `world/` かを決める。`guide_*` は `src/ui/` | §2 |
| UD-07 | 実行ファイルとデータの置き場所、読み込みのパス | `outputs/super.exe` と `outputs/assets/*.json`。g4exlike はデータを実行ファイルの横の `outputs/` に直接置く（`build-app.ps1:221-235`）。読み込み方は §6.1 の調査で | §3.2 |
| UD-08 | 実行ファイルのアイコン（`app.ico`）。g4exlike は `build-app.ps1` が、アイコンが無ければ止まる（`:150-151`）。題名の画面のクレジット（`credits_text.h`）も同じ所で名前を持つ | M0 ではアイコンもクレジットも置かず、資源（`rc`）の塊を版の情報だけにする。アイコンは M5 で作る | §3.2 |
| UD-09 | `tests/run.ps1` の引数。`-Parallel`・`-Repeat`・`-PauseSeconds`・`-Related` を切るか | 切る。AGENTS.md §2 は `-Filter` だけを書いている | §3.3 |
| UD-10 | 試験の main が `assets/` の場所を受け取る方法 | `argv[1]`（g4exlike の起動の形と同じ）。M0-2b の前に g4exlike の試験の main を読んで確かめる | §5.1 |
| UD-11 | `TEST_CASE` の名前。1つの関数に種類の違うケースが2つ要るとき | `<関数名>_<確かめること>` | §5.2 |
| UD-12 | ヘッドレスの詳細。(1) 資金が尽きて終わったときの終了コード (2) `--days`・`--seed` の範囲 (3) `--out` の既定 (4) CSV の列 (5) JSON の中身 (6) Actions で `random` も回すか | (1) 0 にする（検査の失敗ではないので）。JSON に `end: game_over` を書き、Actions の手は `days_run` が `days` に満たなければ失敗にする (2) `--days` は 1〜3660 (3) `work/headless/<policy>-s<seed>/` (4)(5) §5.3 (6) 回す。中身は M1-5 の詳細設計 | §4・§5.3 |
| UD-13 | FMA の縮約（`/fp:contract`）。既定で入るなら、`/O2` の本体と `/O2` の無い試験で結果が変わる可能性がある | Actions で `cl /?` の出力かドキュメントで既定を確かめてから決める。止めるときは両方のビルドに `/fp:contract-` を付ける | §3.1 |
| UD-14 | 試験とヘッドレスが保存・`imgui.ini` を書く場所。`%LOCALAPPDATA%\Super` に直接書くと、利用者の PC で試験やヘッドレスが本物の保存を上書きする | 保存の場所は関数の引数で渡し、既定のフォルダーを直接見ない。試験は作業フォルダーへ、ヘッドレスは `--out` へ書く。`imgui.ini` は §6.1 の調査で分かってから | §1.1・§5 |
| UD-15 | Actions の実行環境。(1) `ubuntu-latest` に g++ が入っているか (2) 日本語のフォントがあるか (3) WARP で 1920×1080 にする指定の仕方 | (1) 無ければ `sudo apt-get install -y g++` の手を足す (2) 無ければ、入っているフォントを指定するかフォントのファイルを `assets/` に置く（AGENTS.md §1 の素材の規則に従う） (3) §6.1 の調査 | §4 |
| UD-16 | DirectXTK の SpriteBatch の取り方。g4exlike の `vendor/directxtk/` には ScreenGrab・WICTextureLoader・SimpleMath しか無い（`VERSIONS.md:10`） | 売り場図（M1-8）の段に決める。g4exlike の中に同じ版（may2026）の物があればそこから、無ければ上流の may2026 から必要なファイルだけ | §2 |
| UD-17 | `find-windows-sdk.ps1` を切れるか | vcvars64.bat が INCLUDE と LIB を設定するなら要らない（`tests/run.ps1:47-48` の注釈）。M0-2b の最初の run で確かめる | §3.3 |
| UD-18 | `windows-toolchain` の job を残すか | `build-test` が通り始めたら外す。版の記録が `requirements.md` にあることを確かめてから | §4 |
| UD-19 | M0 の PR の順。B16 の順（M0-1→M0-2→M0-3）では M0-1 の PR でビルドの根拠が取れない。`build-test` は B16 の M0-3 ではなく M0-2 で足している | この下書きの順（1a→1b→1c→2a→2b→3a）。M0-1b・1c は差分の確認を根拠にして、ビルドは M0-2a で確かめる。別の案: M0-2a を先に出し、最小の `app_main.cpp` でビルドを通してから platform を足す。すべての PR でビルドの根拠が取れるが、使い捨ての `app_main.cpp` が1つ要る | §4・§6 |
| UD-20 | 音（`sound_out.*` ほか）を M0 で写すか | `app_main.cpp` が `sound_out` を使っていれば、M0-1b で `sound_out.*` だけ写す。ほかは M5 | §2 |
| UD-21 | `check_layers.py` に層の順序の規則（`core` は他の層を include しない、下の層は上の層を include しない）を reject として入れるか | warn で入れて、各層の最初のファイルが揃う頃（M1-3）に reject に変える | §1.2・§4.1 |
| UD-22 | 依頼による値で、ソースで確認していないもの。名前空間 `title`、保存の場所を差し替える場所、`G4EX_` の環境変数の一覧 | §6.1 の調査で確かめる。この下書きは依頼のとおりに書いた | §2 |
| UD-23 | 同じ check-out の中の差分ビルド（依存の記録・オプションの指紋・レスポンスファイル）を残すか | 残す。利用者の PC で何度もビルドするのに要る。Actions では毎回まっさらなので節約にはならないが、害も無い | §3.2 |
| UD-24 | `world/` が `observe/` を include するか（B02.3 の閉店の③「観測の記録」を `day_runner` が呼ぶ形だと要る）。`books/` が `world/`・`observe/` のどちら側に付くか | B02・B07・B09 の詳細設計に合わせる。`observe/`→`world/`（B01.1）と `world/`→`observe/` が同時に起きると、層が互いを include し合う。呼び方を先に決める | §1.2 |
| UD-25 | vendor のライセンスの文を実行ファイルの横に写すか（個人で遊ぶ作品で、配布・販売しない: AGENTS.md §1） | 残す。スクリプトにすでにあり、外す理由が無い | §3.2 |
| UD-26 | ほかの文書への反映。(1) B14 の木への `model/` と `src/headless/` (2) 「`world/` effects（効果の評価）」の文言 (3) AGENTS.md §2 の一覧への `model` (4) B14 の `scripts/build-app.ps1` (5) この文書の名前 `docs/detail-build-test.md` は、基本設計が決めた `docs/detail-<ID>-*.md` の形に合わない | 司令塔が決めて直す（この下書きは他の文書を変えない） | 全体 |
| UD-27 | `asset_manifest.*` を写す段 | 素材を最初に入れる段まで待つ（売り場図の絵は M5 で差し替える: B16b）。UD-03 が (c) なら試験は書かない | §2 |
| UD-28 | 真の世界を外から進める所（`headless_run`、`capture_ui` の通しの場面 `game-month`）が、B01.1 の「`TrueWorld` を受け取る関数は `world/` と `observe/` の作りの関数だけ」とどう両立するか | include の向きでは禁じない（`platform/`・`headless/` は `world/` を include してよい）。値を渡す方法は B01・B02・B12 の詳細設計が決める。`check_layers.py` は見ない | §1.2 |

## 更新履歴

- v0.1（2026-11-28）：作成。
- v0.2（2026-11-28）：司令塔が §0 で未決事項を決めた（とくに UD-24・28：進行のまとめ役の層 `sim/`）。
