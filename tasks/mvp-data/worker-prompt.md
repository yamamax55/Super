# 作業：データのファイルと読み込み（assets・tools・src/core/game_data.cpp）

- 背景：Super の MVP。データは `assets/*.json`、読み込みは `loadGameData`（`docs/detail-save-data.md` §2）。
- 読むもの：`src/core/game_data.h`（全部。欄の名前が JSON の鍵になる）、`assets-src/products.csv`、`docs/detail-world-model.md` §3.3 と §8（効果の表の案）、`docs/detail-save-data.md` §2.1〜2.2。
- 担当ファイル：`tools/import_products.py`・`assets/products.json`・`assets/store.json`・`assets/town.json`・`assets/effects.json`・`assets/calendar.json`・`src/core/game_data.cpp`・`tests/game_data_tests.cpp`（新規）。
- やること：
  1. `tools/import_products.py`（Python 3、標準ライブラリだけ）：products.csv を読み、`assets/products.json` を書く。形：`{"categories":[{"id","label","u0"}],"suppliers":[{"id","label","leadDays","minQty"}],"products":[{"id","jan","name","maker","size","category","basePrice","costRate","shelfLifeDays","supplier","unitsPerBuyer","baseUtility"}]}`。カテゴリは CSV の category と category_label から（u0 は 0.5）。仕入れ先 s01 生鮮（届く1日・最小1）、s02 日配（1日・最小6）、s03 加工食品（2日・最小12）、s04 日用品（3日・最小6）、inhouse 自店（0日・最小1）。unitsPerBuyer は精肉・鮮魚・野菜 1.3、ほか 1.0。baseUtility は 0。実行して products.json を作る。
  2. `assets/store.json`：store の欄（startCash 3000000、rentPerMonth 900000、utilitiesPerHour 4000、laborPerHour 12000（レジと品出しの固定の人数分）、openMinute 540、closeMinute 1260、baseAttraction 0、outsideAttraction 0.5、startReputation 500、minPriceRatio 0.3、maxPriceRatio 3.0）。
  3. `assets/town.json`：客層6（young_single 単身・dual_income 共働き・family_kids 子育て・senior_couple シニア夫婦・senior_single 単身シニア・student 学生。priceSens はそれぞれ 0.8・0.9・1.2・1.0・1.1・1.4。baseVisit[3] は1世帯1時間の対数の来店の見込みで、ln(0.006) 前後を時間帯と客層で少し変える。baseCategory は各カテゴリの ln(買う見込み)。生鮮・日配は ln(0.35)、日用品は ln(0.08) 前後、客層の色を少し付ける）、地区4（station 駅前・east 住宅街東・danchi 団地・north 郊外北。households は客層ごとに 100〜900）。形：`{"segments":[...],"districts":[{"id","label","households":{seg:数}}]}`。1日の客数がおよそ 800〜1500 人になるように合わせる（下の試験で確かめる）。
  4. `assets/effects.json`：`{"effects":[...]}`。§8 の表のうち MVP の行だけ：eff_rain_visit・eff_temp_visit・eff_weekend_visit（scopeBands ["0","1"]）・eff_payday_visit・eff_rep_attr（source rep.level）・eff_price_image_attr（source price.image、form log）・eff_hot_cat（scopeCategories beverage・frozen）・eff_cold_cat（vegetable・fish・chilled）・eff_payday_cat（meat・fish）・eff_price_util（source "price.ratio[p]"、form log）・eff_fresh_util（scopeCategories vegetable・fruit・meat・fish・deli・dairy・chilled・bread、source "stock.freshness[p]"）・eff_stockout_rep（target reputation_delta、source stock.out_rate）。prior は §8 の値。欄は EffectDef と同じ名前（scopeSegments などは配列、ref・scale・line は要るものだけ）。
  5. `assets/calendar.json`：`{"start":{"year":2027,"month":4,"day":1},"paydayOfMonth":25}`。
  6. `src/core/game_data.cpp`：loadGameData と validateGameData（GameData::product などの探す関数は `src/core/game_data_access.cpp` にあるので書かない）。読み込みは nlohmann/json。各表を id で並べる。検査（問題を全部集める）：id の重なり、商品のカテゴリ・仕入れ先が無い、basePrice ≤ 0、costRate が 0〜1 の外、shelfLifeDays < 0、効果の target が5つ以外、form が linear・log・saturate・threshold 以外、priorSd < 0、saturate の scale ≤ 0、households < 0、ファイルが無い・JSON が壊れている。rulesFingerprint は5つのファイルを名前の順に、CRLF を LF にした中身を続けて FNV-1a 64（`core/rng.h` の fnv1a64 を使う。rng.cpp は別の作業員が書くので、この作業場所ではリンクのために自分で `fnv1a64` を書かない。試験で fingerprint の値を調べない）。
  7. 試験 `testDataValidationCollectsAll`：本物の assets を読んで問題 0 件、商品 120・カテゴリ 15・客層 6・地区 4。手で壊した GameData（id の重なり・カテゴリの無い商品・知らない form）で3件とも返る。
- 注意：rng.cpp が無いと fnv1a64 のリンクで落ちる。この作業場所では `tests/` と同じ所に一時の `src/core/rng_stub_for_data.cpp` を置かず、代わりに game_data.cpp の中で fingerprint を計算する関数を `static std::uint64_t fnvLocal(...)` として自分で書いてよい（同じ FNV-1a 64 の定数 1469598103934665603 と 1099511628211）。
- 完成条件：`scripts/test-linux.sh` 合格。`python3 tools/import_products.py` が products.json を作る。

- 共通の決まり：C++17、名前空間 `sm`。標準ライブラリと `src/vendor/json.hpp`（`#include "vendor/json.hpp"`）だけを使う。Windows の見出しを include しない。ソースが ASCII だけなら BOM は要らない（日本語の文字列を書くファイルは UTF-8 BOM 付き）。見出し（`.h`）は司令塔が書いた形を変えない（足りないものがあれば報告に書き、変えない）。
- 試験：doctest。`tests/<名前>_tests.cpp` に `#include "vendor/doctest/doctest.h"` と `TEST_CASE("名前")`。書くのは下の名前の試験だけ（AGENTS.md §3 の6種）。資産のファイルを読むときは `#include "test_paths.h"` の `sm::test::assetsDir()`。
- 確認：`scripts/test-linux.sh` が合格すること（-Werror。全部の試験が通る）。1件ずつ書いて `scripts/test-linux.sh <名前>` で回してから次へ進む。
- やらないこと：担当外のファイルを変えない。コミットしない。
- 進め方：15ターン以内に書き始める。ターンが尽きても書いた分は残す。迷ったら推測で埋めず報告に書く。
