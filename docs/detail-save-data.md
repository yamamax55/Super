# Super 詳細設計書：オントロジー・データ・保存 v0.2

- 作成：2026-11-28。元：[基本設計](basic-design.md) B03・B11・B13。式は [detail-world-model.md](detail-world-model.md)、観測と仮説は [detail-observation-belief.md](detail-observation-belief.md)。

## 1 オントロジー（B03）

### 1.1 写し方

g4exlike の `ontology.h`・`ontology.cpp`・`ontology_data_refs.*`・`ontology_maker.h`（origin/main `7015f66`）を `src/ontology/` に写す。

| 変える所 | 中身 |
|---|---|
| 名前空間 | `title` → `sm` |
| `OntologyType` | 基本設計 B03.1 の12の型（`Store, Department, Category, Product, Supplier, Segment, District, Competitor, Staff, Action, Event, Experiment`） |
| `OntologyRelation` | `PartOf, Substitutes, BoughtWith, Supplies, LivesIn, Near, Prefers, WorksIn, Targets, Affects` |
| 見え方 | `Public`・`Hidden` の2段（g4exlike の `OwnFaction`・`Self` は使わない） |
| 作る関数（producer） | `ontology_products.cpp`（売り場の木・仕入れ・代わり・巻き添え）、`ontology_town.cpp`（客層・地区・競合）。`Affects` は `ui/ui_guide_model.cpp` が仮説の図から作る（`ontology/` は `belief/` を include しない） |
| 消す所 | 人物・家・勢力・艦隊などの producer と、それらの型に頼る検査 |

- 型と関係の表は `assets/ontology.json` に置き、読み込みで `validateOntologySchema`（写したもの）を通す。
- `Affects` は仮説の図（`Beliefs`）からだけ作る。`TrueParams` から作る関数を書かない（情報の壁）。
- `Substitutes`・`BoughtWith`・`Prefers` は事実として見せるが、強さ（`weight`）は出さない。

### 1.2 ID の決まり

`<型>/<ID>`。商品は `product/u_001`（`assets-src/products.csv` の `id`。JAN が入っても ID は変えない）。ID は英小文字・数字・`_` だけ。名前を変えても ID は変えない。

## 2 データのファイル（B13）

### 2.1 一覧と形

| ファイル | 中身（主な欄） | 作り方 |
|---|---|---|
| `assets/ontology.json` | `types[]`（name・label）、`relations[]`（name・from・to・symmetric・visibility・label） | 手で |
| `assets/products.json` | `products[]`：id・jan・name・maker・size・category・basePrice・costRate・shelfLifeDays・supplier・q（1人の個数）・baseUtility・keyItem（値段の印象に使う主な品）・secPerUnit；`substitutes[]`・`boughtWith[]`（[id, id, weight]） | `tools/import_products.py` が `assets-src/products.csv` と `assets-src/product-links.csv` から |
| `assets/store.json` | 店の型・売り場・棚の枠・仕入れ先（leadDays・minQty・priceIndex）・従業員（maxHoursPerDay）・レジの serviceMin・maxWaitMin・`u0[c]`・チラシの単価と品の上限（20）・光熱費・家賃・命令の範囲（値札の比 0.3〜3、カテゴリの % 50〜200、見切り 0〜90%、実験 7〜56 日・同時に 3 つ）・`wasteWarnRate`（0.15） | 手で |
| `assets/store-layout.json` | 文字の並びの格子と、文字→棚・売り場の対応表（画面の詳細設計 U-12） | 手で |
| `assets/town.json` | 地区・客層・世帯数 `H[s][d]`・`baseVisit[s][b]`・`baseCategory[s][c]`・`baseWaitTolerance[s]`・`priceSens[s]`・`distCoef[s]`（m3-compete で入れた）・`A_out`・店（自店と競合）の位置と `baseAttraction`・競合の値段の指数 | `tools/build_town.py` が `assets-src/competitors.csv` と統計から |
| `assets/effects.json` | 効果の行（世界モデル §3.2・§8） | 手で |
| `assets/calendar.json` | 開始の年の祝日の表・給料日の決まり・カテゴリの季節の型（月ごとの値）・天気の平年（月ごとの雨の日の率・最高気温の平均と標準偏差） | `tools/build_calendar.py` が家計調査と気象庁の CSV から |
| `assets/events.json` | 出来事・隠れた原因 | 手で |
| `assets/scenarios.json` | シナリオ：開始の日・資金・地区の選び・目標・導きの札・隠れた原因の選び | 手で |
| `assets/supply.json` | 仕入れの出来事（m3-supply）：`events`（id・supplier・kind（price・stockout）・from・to（日、両端を含む）・factor）。指紋に入る | 手で（GLM の作業員） |
| `assets/seasons.json` | 季節と年の行事（m3-season）：`monthSeason`（カテゴリ → 1〜12 月の値）と `events`（id・label・from・to（月と日）・visit・categories）。仮の値（家計調査からの値への差し替えは M3 段E か M5）。指紋に入る | 手で（GLM の作業員） |
| `assets/competitors.json` | 競合の店（m1-compprice）：id・name・strategy・note・distanceKm・priceIndex・categories（扱うカテゴリ、空は全部）・categoryIndex（カテゴリの指数）。m3-compete で districtKm（地区ごとの距離）と baseAttraction（来店の取り合いの重み）を足した。指紋に入る | `assets-src/competitors.csv` から手で（GLM の作業員） |
| `assets/guide-terms.json` | 事典の用語（語・読み・説明・関連の項目）と、画面に出さない語の一覧（画面の詳細設計 U-16・U-25） | 手で |
| `assets/data-sources.json` | 出典：統計の名・表の ID（e-Stat の `statsDataId`）・取った日・利用規約の名・URL・どのファイルのどの欄に使ったか | `tools/` が書く |

- 文字コードは UTF-8（BOM なし）。数は JSON の数（文字列にしない）。お金は円の整数。

### 2.2 読み込みの検査（E）

`core/data_load.cpp` の `loadGameData(dir) -> DataResult`。全部を読んでから検査し、問題を全部集めて返す（最初の1件で止めない）。1件でもあれば、ゲームを始めない（題名の画面に一覧を出す）。

| 検査 | 例 |
|---|---|
| 欠け | 商品のカテゴリが無い、仕入れ先が無い、効果の原因が §3.3 の表に無い |
| 重なり | 同じ ID の商品、同じ的・同じ原因・重なる scope の効果 |
| 型・範囲 | basePrice ≤ 0、costRate が 0〜1 の外、shelfLifeDays < 0、prior.sd ≤ 0、lagDays が 1〜28 の外、世帯数 < 0 |
| つながり | 棚の枠に置けない数の商品が初期の品揃え、`substitutes` が別のカテゴリをつなぐ（警告だけ） |
| 情報の壁 | `observable: false` の効果の原因が `hidden.*` でない、`hidden.*` の原因が `observable: true` |

### 2.3 実データの取り込み（`tools/`）

- Python 3.12。ゲームのビルドに入れない。取ったデータの生の CSV は `assets-src/raw/`（ファイルが大きければ ignore して、取り方だけを残す）。
- `tools/estat.py`：e-Stat API（API キーはユーザーの環境の変数 `ESTAT_APP_ID`。リポジトリに入れない）から表を取る。表の ID は `tools/sources.toml` に書く。
- M1 で使う表（要件 D10）：家計調査（品目ごとの月の支出）→ カテゴリの季節の型。気象庁の過去の気象データ（東京・日ごと、手で取った CSV）→ 天気の平年。
- 出典は `assets/data-sources.json` に必ず書き、事典の「出典」の頁で出す。

## 3 保存（B11）

### 3.1 ファイル

- 置き場所：`%LOCALAPPDATA%\Super\saves\<名前>.json`。書くときは同じフォルダーの `<名前>.json.tmp` に書いて閉じ、`MoveFileExW(…, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)` で入れ替える。
- 閉店の処理の後に自動で1回。手で別名の保存もできる。

### 3.2 頭の欄

```json
{ "format": "super-save",
  "saveVersion": 1,
  "rulesFingerprint": "a1b2c3d4e5f60718",
  "seed": 1234567,
  "scenarioId": "tutorial_rain",
  "day": 34,
  "stateHash": "0f1e2d3c4b5a6978",
  ... }
```

- `saveVersion`：保存の形の版。`docs/versions.md` の台帳で番号を取る（AGENTS.md §2）。
- `rulesFingerprint`：規則と世界に効くデータ（`ontology.json`・`products.json`・`store.json`・`town.json`・`effects.json`・`calendar.json`・`events.json`・`scenarios.json`・`competitors.json`（m1-compprice）。実装は `src/core/game_data.cpp` の `kFiles` の名前の順に `events.json` を最後に足す）を、ファイル名の順に、改行を LF にそろえて FNV-1a 64 したもの。データが変わると本当の係数・隠れた原因も変わるので、違えば拒む。画面だけのデータ（`store-layout.json`・`guide-terms.json`・`data-sources.json`）は含めない。
- `stateHash`：下の本体（`stateHash` の欄を除く）を、鍵の順をそろえた JSON（`nlohmann::json::dump()` は鍵を並べる）の FNV-1a 64。読み込みで計算し直し、違えば壊れた保存として拒む。

### 3.3 本体の欄

| 欄 | 中身 | 区分 |
|---|---|---|
| `store` | 資金・評判・営業の時間・品揃え（棚の枠 → 商品。m1-assort の実装は `world.offShelf`：棚から外した商品の ID の並び。読み手は知らない商品と、枠を超えるカテゴリを拒む）・値札・見切りの率・人の配置（日の予定）・借入 | ① |
| `lots` | 在庫のロット（productId・qty・receivedDay・expiryDay・unitCost）。productId、receivedDay の順 | ① |
| `orders` | 発注の残り（orderNo の順） | ① |
| `plans` | 予約された施策（値札・チラシ・品揃え・人の配置。適用の日の順） | ① |
| `lagged` | 遅れて効く原因の過去の値（`lag` の効果が読む日数ぶん。原因の名前・日の順）。見える原因だけ（隠れた原因の過去の値は作り直す） | ① |
| `prevDay` | 前の日の原因の値（`stock.out_prev`・`wait.minutes`・`shelf.gap`） | ① |
| `hiddenRuns` | `chance` の隠れた出来事の、続いている回の始まった日 | ①（下の注） |
| `obs` | 観測の記録（`ObsLog` の表） | ② |
| `whyDaily` | 毎日の「なぜ？」の記録（客数・売上・粗利） | ③ |
| `beliefs` | 仮説の図（取り込んだ推定の ID の列を含む） | ③ |
| `experiments` | 実験の計画・割り当て・状態・結果 | ③ |
| `books` | 帳簿の日の行と月の締め | ① |
| `notices` | 知らせの台帳（まだ読んでいないもの） | ① |
| `tutorial` | 導きの札の進み | 画面 |

- 入れないもの：本当の係数（種とデータから作る）、隠れた原因の値（種と日から作る）、`ObsLog` から作り直せる集計、画面の一覧、窓の配置。
- 注：`chance` の隠れた出来事は「続いている間は新しく始まらない」ので、始まった日は過去の `draw` を day 0 から順に見れば作り直せる。保存の読み込みを速くするために `hiddenRuns` に持つが、読み込みで作り直した値と食い違えば壊れた保存として拒む（二重の持ち方の食い違いを見逃さない）。

### 3.4 読み込み

1. `format`・`saveVersion`・`rulesFingerprint` を確かめる。違えば拒み、理由（「データが変わったため、この保存は読めません」）を出す。上書きしない。
2. 本体を読み、型と範囲を検査する（負の在庫・負の数・知らない ID は拒む）。
3. `stateHash` を確かめる。
4. 本当の係数と隠れた原因を作り直し、`hiddenRuns` と照らす。

### 3.5 版の台帳（`docs/versions.md`）

| 種類 | 番号 | 取ったタスク | 日付 | 中身 |
|---|---|---|---|---|

PR を出す前に行を足す。番号は等しいかだけを見る（大小で読み替えない）。

## 4 試験の骨組み

| 区分 | `TEST_CASE` | 確かめること |
|---|---|---|
| S | `testSaveResumeSameAsContinuous` | 種を決めて 20 日回して保存→読み込み→10 日回した結果のハッシュが、続けて 30 日回したものと同じ（実験の途中・発注の残り・隠れた出来事の途中を含む） |
| S | `testSaveRejectsMismatch` | `saveVersion`・`rulesFingerprint`・`stateHash` の違い、負の在庫を拒み、元のファイルを変えない |
| E | `testDataValidationCollectsAll` | 問題を3件入れたデータから、3件とも返す。§2.2 の各行の代表を1つずつ表で |
| E | `testOntologySchemaSuper` | 写したスキーマの検査が Super の表で 0 件、対称の関係の誤りを入れると拒む |

## 5 未決事項

| ID | 内容 | 案 |
|---|---|---|
| SD1 | 保存の大きさ（365 日の `productSales` は 120×3×365 行 ≈ 13 万行） | JSON で数 MB。重ければ M3 で列の形にする |
| SD2 | e-Stat の API キーの持ち方 | ユーザーの環境の変数。取り込みは手で回す |
| SD3 | 手で別名の保存の数の上限 | 10 |

## 更新履歴

- v0.1（2026-11-28）：作成。
- v0.2（2026-11-28）：`guide-terms.json` を足した（画面の詳細設計 U-16）。
