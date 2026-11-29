# 作業：競合の値段の表の部品（データ・型・値段の計算・データの検査・試験）を新しいファイルだけで書く

- 背景：スーパーの経営シミュレーション Super（C++17）に、近くの競合5店の「値段の表」を持たせる。M1 では表は固定で、画面に自店の値札と並べて見せるだけ。読み込み（`src/core/game_data.cpp`）と画面への組み込みは司令塔が後で行う。あなたは新しいファイルだけを書く。
- 読むもの（ここに無いものは探し回らない）：
  - `assets-src/competitors.csv`（5店の案。全行）
  - `src/core/game_data.h:1-40`（`Yen`・`ProductDef`・`CategoryDef` の形）
  - `assets/products.json` の `categories`（カテゴリの ID は vegetable, fruit, meat, fish, deli, dairy, chilled, bread, rice, seasoning, noodle, snack, beverage, frozen, household の15）
  - `tests/goals_tests.cpp:1-60`（試験の書き方：doctest、`TEST_CASE("名前")`、表の行で回す形）
- 担当ファイル（新しく作る。ほかのファイルは変えない）：
  - `assets/competitors.json`
  - `src/core/competitor_def.h`
  - `src/core/competitors.h`
  - `src/core/competitors.cpp`
  - `tests/competitor_tests.cpp`
- やること：
  1. `src/core/competitor_def.h`（`#pragma once`。標準ライブラリだけを include。`namespace sm`）：
     ```cpp
     // A nearby competitor (docs/requirements.md M1: it only has a price table; its AI is M3). assets/competitors.json.
     struct CompetitorDef {
         std::string id, name, strategy, note;      // UTF-8; name is the shown name
         double distanceKm = 0.0;                   // from our store, shown only
         double priceIndex = 1.0;                   // its prices against our standard prices
         std::vector<std::string> categories;       // the categories it sells; empty: all
         std::map<std::string, double> categoryIndex;   // category id -> a further index (default 1)
     };
     ```
  2. `src/core/competitors.h`（`#include "core/game_data.h"` と `"core/competitor_def.h"`）と `src/core/competitors.cpp`：
     ```cpp
     // Whether the competitor sells the category (an empty list: all).
     bool sellsCategory(const CompetitorDef& competitor, const std::string& categoryId);
     // The competitor's price tag of the product: 0 when it does not sell the product's category. raw = basePrice x priceIndex x
     // categoryIndex[category] (1 when not listed). Below 100 yen: rounded to the nearest yen, at least 1. From 100 yen: rounded
     // to the nearest 10 yen, then 2 yen off (134.3 -> 128, 158 -> 158, 189.6 -> 188).
     Yen competitorPrice(const CompetitorDef& competitor, const ProductDef& product);
     // The problems of the competitors' data, in the order of the rows, then of the checks below: a duplicate id, an empty id or
     // name, priceIndex or a categoryIndex value 0 or less, a negative distanceKm, an unknown category in categories or in
     // categoryIndex. Empty: none. Each problem is one English line starting with "competitor \"<id>\": ".
     std::vector<std::string> competitorProblems(const std::vector<CompetitorDef>& competitors,
                                                 const std::vector<CategoryDef>& categories);
     ```
     丸めは `std::llround` などで決定的に（浮動小数の足し算の順を変えない）。
  3. `assets/competitors.json`：`{"competitors": [ … ]}`。ID の昇順。各行の欄は `id, name, strategy, note, distanceKm, priceIndex, categories, categoryIndex`。値は次のとおり（名前・方針・メモは CSV の `name`・`strategy`・`note` を写す。`model` の欄は入れない）：
     | id | distanceKm | priceIndex | categories | categoryIndex |
     |---|---|---|---|---|
     | c01 | 4.5 | 1.0 | []（全部） | {} |
     | c02 | 1.8 | 0.85 | fish・deli・fruit を除く12 | {"frozen": 0.9} |
     | c03 | 1.2 | 0.9 | [] | {} |
     | c04 | 2.5 | 1.2 | household を除く14 | {"fruit": 1.1} |
     | c05 | 0.6 | 0.92 | ["beverage", "household", "snack"] | {"household": 0.9} |
     JSON は UTF-8（BOM なし）、字下げ2つ。
  4. `tests/competitor_tests.cpp`：`TEST_CASE("testCompetitorProblems")` を1つだけ。正しい5店風の小さなデータ（試験の中で `CompetitorDef` と `CategoryDef` を作る。ファイルは読まない）で問題が0件、そこから1か所ずつ壊した行（ID の重なり、名前が空、priceIndex 0、categoryIndex の値が負、distanceKm が負、知らないカテゴリ（categories と categoryIndex のそれぞれ））で、問題がちょうど1件出て、その行の ID を含むことを、表の行で確かめる。同じケースの中で `competitorPrice` の境界も表で確かめる：扱わないカテゴリは 0、raw 99.4 → 99、raw 0.4 → 1、raw 100 → 98、raw 134.3 → 128、カテゴリの指数が掛かること。
- 完成条件：
  - `g++ -std=c++17 -fsyntax-only -Isrc -Itests src/core/competitors.cpp tests/competitor_tests.cpp` が通る（`-Isrc/vendor` も足す）。
  - `scripts/test-linux.sh testCompetitorProblems` が通る（新しいファイルは自動で拾われる）。
  - `python3 -c "import json;json.load(open('assets/competitors.json'))"` が通る。
- 関係するテスト：`testCompetitorProblems`
- preview：なし
- やらないこと：`src/core/game_data.*`・`assets/*.json`（competitors.json 以外）・`src/ui/`・`docs/`・ほかの試験を変えない。JSON の読み込み（nlohmann）の関数は書かない（司令塔が game_data.cpp に書く）。
- 進め方：15ターン以内に最初のファイルを書き始める。1ファイルずつ保存して構文の確認を通してから次へ進む。ターンが尽きても書いた分は残す。
- 迷ったとき・失敗したとき：推測で埋めず、直そうとせず、内容を報告に書く。
- 文字コード：日本語を含む .cpp/.h は UTF-8 BOM 付きで保存する（試験の .cpp に日本語を書かないなら BOM は要らない）。
