## 1. 変更したファイル

新規3ファイルだけです。既存のファイルと見出し（`.h`）は変えていません（`git diff` は空）。3ファイルとも ASCII のみで、BOM は付けていません。

- `src/model/effects.cpp`：`effectValue`・`effectInScope`・`sourceKey`・`targetSum`
- `src/model/demand.cpp`：`bandHours`・`expectedVisits`・`categoryRate`・`productShares`
- `tests/model_tests.cpp`：`testEffectForms`・`testProductSharesStockout`

`tests/run.ps1` への登録は不要です（`model\*.cpp` と `tests\*.cpp` を括って読む形でした）。

## 2. 実行した確認と結果

| コマンド | 結果 |
|---|---|
| `scripts/test-linux.sh testEffectForms` | 試験1件・表明37件、すべて合格 |
| `scripts/test-linux.sh testProductSharesStockout` | 1回目は表明25件中1件失敗、修正後は25件すべて合格 |
| `scripts/test-linux.sh`（全部） | 試験3件・表明64件、失敗0（既存の `testDataAccessorsFindById` を含む） |
| `git status --short` | 上の3ファイルの `??` だけ |
| `git diff` | 出力なし |

1回目の失敗は実装ではなく試験側の誤りでした。「残りの和が増える」を、欠品商品を含む3商品の合計と比べていました。残りの2商品どうしの前後比較に直しました。

MSVC のビルド（`tests/run.ps1`・Actions）はこの環境では動かせず、実行していません。`check_docs.py` は文書を変えていないので走らせていません。

依頼の一覧以外に、試験を組むために `tests/main.cpp`・`tests/smoke_tests.cpp`・`tests/run.ps1`（`model` の行だけ検索）・`src/core/calendar.h`・`src/core/game_data_access.cpp` と、設計書の25行目（時間帯の定義）と §8（M1 の効果の表）を読みました。

## 3. 未解決のこと・判断に迷ったこと

**確認してほしいこと**

1. **`categoryRate` の `band`**：`category_rate` の効果の scope 判定にそのまま渡しています。依頼の「scope は segment・category」は「band は渡さない」とも読めます。その場合は引数 `band` が使われないなくなります。M1 の表に band を限定した `category_rate` の効果はないので、今のデータではどちらも同じ結果になります。
2. **band の scope の書式**：`scopeBands` は `"0"`・`"1"`・`""` の文字列と比較します（`std::to_string`）。設計書には `"band": ["*"]` しか例がなく、特定の band の書き方は推測です。まだ無い読み込みの処理が同じ形で入れる必要があります。
3. **「空の band」は負の値**：`store_attraction` と `utility` には `-1` を渡しています。負の band は「全部」の scope にだけ当たります。

**実装で選んだこと**

4. `expectedVisits` は、客層が `data.segments` に無ければ 0 を返します（`baseVisit` を読めないため）。
5. `expectedVisits` は、時間帯の長さか世帯数が 0 以下なら `exp` を計算する前に 0 を返します（境界の表 §4.7）。係数が極端でも 0 が NaN にならないためです。
6. `bandHours` の午後は、開店が12時を過ぎても閉店が17時より早くても固定の5時間です（設計書25行目「午後は固定」のとおり）。0〜2 以外の band は 0 です。
7. `productShares` は `inStock` に項目が無い商品を棚に無いもの扱いにして 0 を返します。
8. `targetSum` は `data.effects` を並びのまま見て、並べ替えはしません（id 順は読み込みに任せます）。

**見出しについて（変えていません）**

9. `sourceKey` が置き換えるのは `[p]` と `[c]` だけです。§8 の `eff_flyer_visit` の原因 `flyer.reach[d]` は、`targetSum` に地区の引数が無いため常に 0 になります。MVP にチラシは無いので影響ありません。

**試験について**

10. 依頼の4項目に、確認を少しだけ足しました。`inStock` の項目が無い場合、17時閉店で夜の来店が 0、世帯数が無い場合と無い地区で来店 0、12時開店でも午後の来店は 0 より大、の4点です。
11. 期待値は試験の中で手で計算した値で、相対誤差 1e-12 で比べます。`testEffectForms` の表は定数を文字どおり書いています。
