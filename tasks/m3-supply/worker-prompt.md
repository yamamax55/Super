# 作業：仕入れの出来事（値上げ・欠品）の純関数とデータと試験（新しいファイルだけ）

- 背景：スーパーの経営シミュレーション Super（C++17）。仕入れ先が決まった日に値上げしたり欠品したりする。あなたは出来事の表のデータと、日付からその日の値上げの倍率・欠品かを引く純関数と、発注の原価の計算と、データの検査と、その試験を、新しいファイルだけで書く。世界への組み込み・読み込み（JSON の解析）・保存・画面は司令塔が後で書く。
- 読むもの（ここに無いものは探し回らない）：
  - `tasks/m3-supply/task.md`（全部。特に「範囲」と「境界の表」。これが仕様）
  - `src/world/state.cpp:88-100`（今の `unitCost` の丸め方）
  - `assets/products.json` の `suppliers`（仕入れ先の ID は s01〜s04 と inhouse。段D で s05・s06 を足す予定）
  - `tests/goals_tests.cpp:1-60`（試験の書き方：doctest、`TEST_CASE("名前")`、表の行で回す形）
- 担当ファイル（新しく作る。ほかのファイルは変えない）：
  - `assets/supply.json`
  - `src/core/supply.h`
  - `src/core/supply.cpp`
  - `tests/supply_tests.cpp`
- やること：
  1. `src/core/supply.h`（`#pragma once`。標準ライブラリと `<cstdint>` だけ。`namespace sm`。`using Yen = std::int64_t;` は `core/game_data.h` にあるので、この header は `core/game_data.h` を include してよい）：
     ```cpp
     // A supplier event (tasks/m3-supply): from day to day (both included), a price rise by factor or a stockout.
     struct SupplyEvent {
         std::string id, supplierId, kind;   // kind: "price" | "stockout"
         int from = 0, to = 0;               // days, both included
         double factor = 1.0;                // the price rise (kind "price" only)
     };
     // The product of the factors of the price events of the supplier on the day (1 without one), in the order of the events.
     double supplyPriceFactor(const std::vector<SupplyEvent>& events, const std::string& supplierId, int day);
     // Whether a stockout event of the supplier covers the day.
     bool supplyStopped(const std::vector<SupplyEvent>& events, const std::string& supplierId, int day);
     // The events that start on the day / that ended the day before (day == to + 1), in the order of the events.
     std::vector<const SupplyEvent*> supplyEventsStarting(const std::vector<SupplyEvent>& events, int day);
     std::vector<const SupplyEvent*> supplyEventsEnded(const std::vector<SupplyEvent>& events, int day);
     // The unit cost of an order: round(basePrice x costRate x supplierFactor x priceFactor) with std::llround, at least 0.
     // With both factors 1 it equals round(basePrice x costRate), the cost before stage D.
     Yen orderUnitCost(Yen basePrice, double costRate, double supplierFactor, double priceFactor);
     // The problems of the events, in their order: an empty or duplicate id, an unknown supplier (not in supplierIds), an
     // unknown kind, from < 0, to < from, a price event with factor 0 or less. Each problem is one English line starting with
     // "supply event \"<id>\": ". Empty: none.
     std::vector<std::string> supplyProblems(const std::vector<SupplyEvent>& events, const std::vector<std::string>& supplierIds);
     ```
  2. `src/core/supply.cpp`：上の関数。`orderUnitCost` の掛け算の順は書いたとおり（決定性）。
  3. `assets/supply.json`：`{"events": [ … ]}`。UTF-8（BOM なし）、字下げ2つ、1つの出来事を1行に。`task.md` の仮の予定の3行（id は `sup_` で始まる英小文字）：`s01` の値上げ 60〜120 日目 1.15、`s03` の欠品 200〜203 日目、`s02` の値上げ 280〜330 日目 1.10。欠品の行の `factor` は 1.0。
  4. `tests/supply_tests.cpp`：`TEST_CASE("testSupplyEvents")` を1つだけ。表の行で：値上げの期間の前日・始まり・終わり・翌日、同じ仕入れ先の2つの値上げの掛け合わせ、ほかの仕入れ先には効かないこと、欠品の判定の両端、`supplyEventsStarting`・`supplyEventsEnded` の日、`orderUnitCost` の丸め（倍率 1 で `round(base × rate)` と同じ、値上げで上がる、0.5 の丸め）、`supplyProblems` の各問題が1件ずつ（試験の中で小さなデータを作る。ファイルは読まない）。
- 完成条件：
  - `g++ -std=c++17 -fsyntax-only -Wall -Wextra -Isrc -Itests -Isrc/vendor src/core/supply.cpp tests/supply_tests.cpp` が通る。
  - `scripts/test-linux.sh testSupplyEvents` が通る（新しいファイルは自動で拾われる）。
  - `scripts/test-linux.sh`（全部）も回す。落ちたら直さずに報告に書く。
- 関係するテスト：`testSupplyEvents`
- preview：なし
- やらないこと：`src/core/game_data.*`・ほかの `assets/*.json`・`src/world/`・`src/sim/`・`src/ui/`・`docs/`・ほかの試験を変えない。JSON の読み込みは書かない。
- 進め方：15ターン以内に最初のファイルを書き始める。1ファイルずつ保存して構文の確認を通してから次へ進む。ターンが尽きても書いた分は残す。
- 迷ったとき・失敗したとき：推測で埋めず、直そうとせず、内容を報告に書く。
- 文字コード：日本語を含む .cpp/.h は UTF-8 BOM 付きで保存する（ソースに日本語を書かないなら BOM は要らない）。
