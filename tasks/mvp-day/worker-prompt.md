# 作業：真の世界の1日（src/world/true_params.cpp・day.cpp）

- 背景：Super の MVP。1日 = 朝（入荷・廃棄・天気）→営業の3つの時間帯（来店・買い物）→閉店（評判・費用・資金）。式は `model/` を呼ぶ（本当の係数で）。
- 読むもの：`src/world/true_params.h`・`src/world/day.h`・`src/world/state.h`・`src/model/effects.h`・`src/model/demand.h`・`src/core/rng.h`・`src/core/calendar.h`・`src/core/game_data.h`（全部。コメントが仕様）、`docs/detail-world-model.md` の §2.3・§3.3〜3.5・§4・§5.1・§6。`assets/effects.json`・`assets/town.json`・`assets/store.json`。
- 担当ファイル：`src/world/true_params.cpp`・`src/world/day.cpp`・`tests/world_day_tests.cpp`（新規）。
- やること：
  1. makeTrueParams：見出しのとおり（normal(seed,"coef",id,0)）。
  2. weatherOfDay：月（dateOfDay）の rainRate で uniform(seed,"weather","tokyo",day) < 率なら雨、気温は tempMean + tempSd × normal(seed,"weather2","tokyo",day) を丸めた整数（雨の日は −2）。
  3. dayCauses：weather.rain（0/1）・weather.temp（最高気温 − 20）・cal.weekend・cal.payday・"price.ratio[<id>]"（値札÷基準の値段。値札が無ければ 1）・price.image（全商品の price.ratio の平均）・"stock.freshness[<id>]"（在庫のある商品の最も古いロットの（day − receivedDay）÷ shelfLifeDays。期限なしは 0）・rep.level（reputation ÷ 1000）・stock.out_rate（前日に欠品した時間帯の数の合計 ÷（商品の数 × 3））。
  4. startMorning：phase=0、receiveOrders、discardExpired（out.discards と out.waste に原価の合計）、out.weather = weatherOfDay、out.day = w.day。
  5. runBusinessAndClose：out.causes = dayCauses(...)。時間帯 b=0..2 ごとに：hours = bandHours(store,b)。客層 s（id 順）×地区 d（id 順）で V = poissonDraw(expectedVisits(...), seed, "visit", "<s>/<d>/<b>", day)。客層ごとの来店の合計 Vs。カテゴリ c（id 順）ごとに B = Vs × categoryRate、在庫ありの表で productShares、商品 p ごとに want = poissonDraw(B × share × unitsPerBuyer, seed, "sale", "<s>/<p>/<b>", day) を客層について足し、sold = min(want, 在庫)、takeUnits で原価、売上 = sold × 値札。want > 在庫 なら stockout。お客の数（customers[b]）は、少なくとも1つ買った人の数の近似として「買い物の人数の合計 × (1 − Π_c (1 − categoryRate))」ではなく、MVP では「来店の合計 × 0.9」を丸めたもの（観測で「レジを通った人数」）。閉店：reputation += round(1000 × targetSum(reputation_delta))（0〜1000 に切る）。stockoutBandsPrev を今日の欠品の時間帯の数に。費用：labor = laborPerHour × 営業の時間（時間）、utilities = utilitiesPerHour × 営業の時間、rent = 月の最後の日なら rentPerMonth。cash += revenue − labor − utilities − rent（仕入れは発注の日に払う。sim が引く）。cash < 0 なら gameOver。day += 1、phase = 0。
  6. 試験 `testSaleBoundaries`：本物のデータで1日を回す（startMorning → runBusinessAndClose）。表：在庫 0 の商品は売れず stockout が立つ／在庫がちょうど欲しい数以上なら stockout なし／開店 12:00（時間帯0の長さ 0）で customers[0] が 0／同じ種・同じ状態で2回回すと DayResult が同じ（売上・客数・各商品の sold）。
  7. 試験 `testDayCustomersInRange`：本物のデータで、全商品に在庫 1000 を入れて30日回し、1日の客数（customers の合計）が 300〜3000 に入る。外れたら報告に実際の値を書く（データの調整は司令塔が決めるので、データを変えない）。
- 完成条件：`scripts/test-linux.sh` 合格。

- 共通の決まり：C++17、名前空間 `sm`。標準ライブラリと `src/vendor/json.hpp` だけ。Windows の見出しを include しない。見出し（`.h`）は司令塔が書いた形を変えない（足りないものは報告に書く）。和は ID の昇順、乱数は `core/rng.h` の鍵つきの引きだけ（`docs/detail-world-model.md` §3.5 の鍵の表）。
- 試験：doctest。`tests/<名前>_tests.cpp`。書くのは下の名前の試験だけ。本物のデータは `#include "test_paths.h"` の `sm::test::assetsDir()` を `loadGameData` に渡して読む。
- 確認：`scripts/test-linux.sh` が合格すること（-Werror、全部の試験）。1件ずつ書いて `scripts/test-linux.sh <名前>` で回す。
- やらないこと：担当外のファイルを変えない。コミットしない。
- 進め方：15ターン以内に書き始める。ターンが尽きても書いた分は残す。迷ったら推測で埋めず報告に書く。
