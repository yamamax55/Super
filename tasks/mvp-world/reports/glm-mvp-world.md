## 報告：在庫のロットと発注の入荷（`src/world/state.cpp`）

### 1. 変更したファイル

- `src/world/state.cpp`（新規）— 見出しの5つ（`stockOf`・`receiveOrders`・`discardExpired`・`takeUnits`・`unitCost`）を実装。ASCII のみで BOM なし。
- `tests/world_state_tests.cpp`（新規）— `TEST_CASE("testLotsExpiryAndFifo")` の1件に4つの SUBCASE。ASCII のみで BOM なし。

`tests/run.ps1` と `scripts/test-linux.sh` は `src/world/*.cpp` と `tests/*.cpp` を抜いているので、登録の追加は要りませんでした。

### 2. 実行した確認と結果

| コマンド | 結果 |
|---|---|
| `scripts/test-linux.sh testLotsExpiryAndFifo` | 合格 1・失敗 0（73 assertions） |
| `scripts/test-linux.sh` | 合格 2・失敗 0（75 assertions） |
| `python3 scripts/check_docs.py` | 0 problem(s) |
| `git status --short` | 上の2つの新規ファイルだけ（他は無変更） |

試験が空振りしていないことを確かめるため、`state.cpp` に一時的に3か所の壊し入れをしました（`upper_bound`→`lower_bound`、期限の判定 `>=`→`>`、`llround`→切り捨て）。6 assertions が失敗したのを確認して元に戻し、上の全体を実行し直しました。MSVC のビルドと `tests/run.ps1` はここでは動かせていません。

### 3. 未解決のこと・判断に迷ったこと

**依頼と設計書の食い違い**

- `docs/detail-world-model.md` §5.1 は `unitCost = round(basePrice × costRate × supplierPriceIndex)` としていますが、`state.h` と依頼には `supplierPriceIndex` がありません。見出しのとおり `round(basePrice × costRate)` で実装しました。どちらを直すかは未決です。

**依頼に書かれていない部分で、私が決めた動作**

- **データにない商品の発注**（`data.product()` が nullptr）：ロットは作らず、発注は `orders` から消します。
- **`qty` が 0 以下の発注**：ロットは作らず、発注は `orders` から消します。
- **`receiveOrders` の並び**：`orders` の並びに頼らず、届く発注を `orderNo` で `stable_sort` してからロットにしています。
- **`takeUnits`**：
  - 「古いロットから」は `lots` が productId・receivedDay の順に並んでいる前提で、先頭から見ます。
  - `qty` が 0 以下なら何も取りません。
  - `qty` が 0 以下のロットは飛ばします（消しもしない）。
- **`discardExpired`**：期限切れのロットは全部集計します。`qty` 0 のロットがあると `qty` 0 の行が返ります（通常の進行では起きません）。
- **`day + shelfLifeDays` のあふれ**は見ていません（データの検証で上限を設ける想定です）。
- **`stockOf`**：依頼の箇条書きにはありませんが、見出しにあるので実装しました。

**試験**

依頼の5項目に加えて、同じケースの中で次も確かめています。

- `unitCost` の丸め：`basePrice` 101 × `costRate` 0.5 = 50.5 → 51（切り捨てなら 50）。
- 廃棄の商品ごとの合計と productId の順。
- `lots` の並び（商品順・`receivedDay` 順・同じ日のものは `orderNo` 順）。
- 在庫より多く要求したときは在庫分だけ。

**担当外で気づいたこと**

- `tests/smoke_tests.cpp` に「最初のロジックの試験が来たら削除」という注釈があります。私は触っていません。
