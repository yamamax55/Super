# 作業：季節と行事のデータと、その日の値を引く部品（新しいファイルだけ）

- 背景：スーパーの経営シミュレーション Super（C++17）。1年を遊ぶと、今は月ごとの違いが天気しかない。カテゴリの月ごとの季節の型（例：鍋の野菜は冬、アイスは夏）と、年の行事（正月・節分・ひな祭り・花見・こどもの日・土用の丑・盆・敬老の日・ハロウィン・クリスマス・年末）を入れる。あなたはデータと、日付からその日の値を引く純関数と、その試験だけを新しいファイルで書く。読み込み（JSON の解析）・世界への組み込み・効果の表は司令塔が後で書く。
- 読むもの（ここに無いものは探し回らない）：
  - `src/core/calendar.h`（全部。`Date`・`Calendar`・`dateOfDay`）
  - `assets/products.json` の `categories`（15のカテゴリの ID と名前）
  - `tests/goals_tests.cpp:1-60`（試験の書き方：doctest、`TEST_CASE("名前")`、表の行で回す形）
- 担当ファイル（新しく作る。ほかのファイルは変えない）：
  - `assets/seasons.json`
  - `src/core/seasons.h`
  - `src/core/seasons.cpp`
  - `tests/seasons_tests.cpp`
- やること：
  1. `src/core/seasons.h`（`#pragma once`。`#include "core/calendar.h"` と標準ライブラリだけ。`namespace sm`）：
     ```cpp
     // A yearly event (docs/requirements.md F15, tasks/m3-season): from one month and day to another, both included. A range
     // that ends before it starts runs over the new year (12/29 - 1/3). visit: added to the log visit rate on its days;
     // categories: category id -> added to the log rate of buying the category.
     struct MonthDay { int month = 1, day = 1; };
     struct SeasonEvent {
         std::string id, label;                       // label: UTF-8, shown to the player
         MonthDay from, to;
         double visit = 0.0;
         std::map<std::string, double> categories;
     };
     struct SeasonData {
         std::map<std::string, std::array<double, 12>> monthSeason;   // category id -> the log rate by month (index 0 = January)
         std::vector<SeasonEvent> events;                            // id order
     };
     // Whether the date is within the event (both ends included; over the new year when to is before from).
     bool eventOn(const SeasonEvent& event, const Date& date);
     // The events on the date, in id order.
     std::vector<const SeasonEvent*> eventsOn(const SeasonData& data, const Date& date);
     // The month's season value of the category (0 when the category is not listed).
     double monthSeason(const SeasonData& data, const std::string& categoryId, int month);
     // The sums over the events on the date: the visit value, and the value of each category (only categories with a value).
     struct EventDay { double visit = 0.0; std::map<std::string, double> categories; std::vector<std::string> labels; };
     EventDay eventDay(const SeasonData& data, const Date& date);
     // The problems of the data: a month outside 1..12, a day outside 1..31 (and 2/30, 2/31, 4/31, 6/31, 9/31, 11/31),
     // a duplicate or empty event id, an empty label, an unknown category (in monthSeason or an event), a value outside
     // -1.0..1.0. Each problem is one English line. Empty: none.
     std::vector<std::string> seasonProblems(const SeasonData& data, const std::vector<std::string>& categoryIds);
     ```
     足す順は id の順（決定性）。`eventDay` の `labels` は id の順の行事の名前。
  2. `src/core/seasons.cpp`：上の関数。
  3. `assets/seasons.json`：`{"monthSeason": {カテゴリ ID: [1月..12月の12個の数]}, "events": [ … ]}`。UTF-8（BOM なし）、字下げ2つ、1つのカテゴリ・1つの行事を1行に。
     - `monthSeason`：15 のカテゴリ全部。値は「その月にそのカテゴリを買う人の割合の、年の平均からの対数の差」（−0.4〜0.4 くらい。年の12か月の平均がおよそ 0 になるように）。日本のスーパーの常識で決めた仮の値でよい（例：野菜・鮮魚は冬に高い、飲料・冷凍（アイス）は夏に高い、果物は秋と冬に高い、日用品はほぼ平ら）。
     - `events`：上の11の行事。日付の範囲と、`visit`（来店の増え方、0〜0.25 くらい）と、効くカテゴリの値（0.1〜0.6 くらい。例：土用の丑は鮮魚、ひな祭りは鮮魚と惣菜、クリスマスは精肉と惣菜とパン、年末は鮮魚・精肉・惣菜・米・調味料、盆は果物と惣菜、ハロウィンは菓子）。ID は `ev_` で始まる英小文字。名前は日本語。年末（12/28〜12/31）と正月（1/1〜1/3）は分ける。
  4. `tests/seasons_tests.cpp`：`TEST_CASE("testSeasonEvents")` を1つだけ。表の行で：年をまたぐ行事の両端と外（12/28・12/29・1/3・1/4 など）、同じ日の2つの行事の足し合わせ（id の順の `labels`）、`monthSeason` の範囲外の月・知らないカテゴリは 0、`seasonProblems` の各問題が1件ずつ出ること（試験の中で小さな `SeasonData` を作る）。実データの読み込みはしない（司令塔が後で別の試験に足す）。
- 完成条件：
  - `g++ -std=c++17 -fsyntax-only -Wall -Wextra -Isrc -Itests -Isrc/vendor src/core/seasons.cpp tests/seasons_tests.cpp` が通る。
  - `scripts/test-linux.sh testSeasonEvents` が通る（新しいファイルは自動で拾われる）。
  - `python3 -c "import json;json.load(open('assets/seasons.json'))"` が通り、15 のカテゴリと 11 の行事がある。
- 関係するテスト：`testSeasonEvents`
- preview：なし
- やらないこと：`src/core/game_data.*`・`src/core/calendar.*`・ほかの `assets/*.json`・`src/world/`・`src/model/`・`docs/`・ほかの試験を変えない。JSON の読み込み（nlohmann）の関数は書かない。
- 進め方：15ターン以内に最初のファイルを書き始める。1ファイルずつ保存して構文の確認を通してから次へ進む。ターンが尽きても書いた分は残す。
- 迷ったとき・失敗したとき：推測で埋めず、直そうとせず、内容を報告に書く。
- 文字コード：日本語を含む .cpp/.h は UTF-8 BOM 付きで保存する（ソースに日本語を書かないなら BOM は要らない）。
