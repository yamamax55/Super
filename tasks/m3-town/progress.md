# m3-town：進み具合

- ブランチ：`ccr-fb1175e3-1lw37w`（main `26ba6fc` から）

## 変更ファイル
- `assets/town.json`（`changes`）、`src/core/game_data.{h,cpp}`（`TownChange`・読み込み・検査）、`src/model/demand.cpp`（世帯に増減を足す）、`src/world/day.cpp`（原因）、`src/sim/game.cpp`（知らせ）、`tests/town_tests.cpp`（新）、文書

## 判断と理由
- 小さな段なので GLM に回さず司令塔が書いた（部品が1つで、依頼文を書くより早い）。
- task.md の案 A（決まった日の段の増減）。

## 次の一手
- 段E（1年の仕上げ）。
