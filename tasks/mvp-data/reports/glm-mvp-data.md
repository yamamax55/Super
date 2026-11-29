## 1. 変更したファイル（すべて新規。追跡中のファイルの変更なし）

| ファイル | 中身 |
|---|---|
| `tools/import_products.py` | CSV から products.json を作る道具。日本語のラベルを含むため BOM 付き |
| `assets/products.json` | 商品 120・カテゴリ 15・仕入れ先 5 |
| `assets/store.json` | 指定の11欄 |
| `assets/town.json` | 客層 6・地区 4（世帯 11,900） |
| `assets/effects.json` | MVP の12行 |
| `assets/calendar.json` | 2027-04-01 開始・給料日 25 日 |
| `src/core/game_data.cpp` | `loadGameData`・`validateGameData`（ASCII） |
| `tests/game_data_tests.cpp` | `testDataValidationCollectsAll` |

`tests/run.ps1` は `*.cpp` を自動で拾うので変えていません。

## 2. 実行した確認と結果

- **`scripts/test-linux.sh`（最終版）**: 2 件合格・0 失敗（表明 11）。`-Werror` で通ります。
- **`python3 scripts/check_docs.py`**: 0 件。
- **`git status --short`**: 新規 `assets/`・`src/core/game_data.cpp`・`tests/game_data_tests.cpp`・`tools/`。**`git diff`**: 変更なし。
- **`python3 tools/import_products.py`**: 実行できませんでした（承認が必要と言われて拒否）。完成条件の「道具が products.json を作る」は未確認です。
- **一時的な試験（最終版の直前のコードで実行、6 件合格・表明 2,189。終わったので消しました）**:
  - products.json と CSV を欄ごとに照合し、全部一致。
  - town.json の数値が ln(…) と小数 6 桁で一致。
  - effects 12 行が §8 と一致。
  - ファイルが無い・JSON が壊れている・型違い・負の世帯数・`priorSd < 0`・`saturate` の scale 0・知らない target が、落ちずに問題として返る。
  - fingerprint は 16 桁。
- その後の3つの小さな変更（products の id 重複の検査の位置、fingerprint のループ、読めないファイルの文にパスを追加）の後は、最終の2件しか回していません。
- 「1件ずつ `<名前>` で回す」のはせず、通して回しました。

## 3. 未解決のこと・判断に迷ったこと

1. **1日の客数が share 込みで 800〜1500 になりません。**
   - share を掛ける前は約 1,006 人（午前 231・午後 400・夕 376）で範囲内です。
   - 設計 §4.1 の share（`outsideAttraction` 0.5 で 0.3775）を掛けると約 380 人です。
   - 「ln(0.006) 前後」「households 100〜900」「share 込み 800〜1500」は同時に成り立ちません。share 込みで 800 人にするには世帯が約 2.5〜3 万要り、上限は 21,600 です。
   - 指示の数値を優先しました。世界モデルが share を掛けるなら、次のどれかが必要です。
     - baseVisit 全部に +0.97 する。
     - `outsideAttraction` を −1.5 にする（約 820 人）。
     - 世帯数の上限を上げる。
   - 「下の試験で確かめる」の試験は項目7に無いので、客数の試験は書いていません。
2. **products.json は手で書きました。**
   - 道具と同じ出力形にして、一時試験で CSV と照合しました。
   - 道具自身は実行していないので、読んで点検しただけです。
   - 実行して差分が出るか確かめてください。
3. **fingerprint は `fnvLocal` で計算しています。**
   - `rng.cpp` が無いため、`fnv1a64` と同じ算法を `game_data.cpp` に置きました。
   - `rng.cpp` が入ったら `fnv1a64` に替えて消してください。
4. **依頼と設計書の食い違い（依頼に従いました）。**
   - `unitsPerBuyer`（見出し・依頼）に対し、設計 §2.1 は `q`。
   - カテゴリの u0 と仕入れ先は products.json に置きました。設計 §2.1 は store.json。
   - ファイルは `src/core/game_data.cpp` です。設計 §2.2 は `core/data_load.cpp`。
   - `priorSd` は 0 を通しています（依頼は `< 0`、設計 §2.2 は `≤ 0`）。
   - `stock.out_rate` は設計 §3.3 の原因の表にありません。
   - 的は5つです。設計 §3.1 は `wait_tolerance` を含む6つです。
5. **実装していない検査**（依頼の一覧に無く、設計 §2.2 にはあるもの）:
   - 知らない原因
   - 同じ的・原因で重なる scope
   - `lagDays` の範囲
   - 世帯数や `baseCategory`・scope のキーが存在しないこと
   - 空の id と ID の文字種
   - store と calendar の範囲（開店・閉店の順、評判、給料日、値札の比）
6. **問題の文は英語です。**
   - 例: `products: duplicate id "u_001"`、`<パス>/town.json: cannot be read`。
   - 画面に出すなら日本語に変えます。その場合は BOM 付きにします。
7. **壊れたファイルは、ファイルごとに最初の1件だけを問題にします。**
   - メンバー欠けや型違いのファイルは、その表を空のままにします。
   - ほかのファイルは検査を続けます。
8. **省略できるメンバー**:
   - effects の `scope*`（空は全部）、`ref` 1・`scale` 1・`line` 0、`observable` true。
   - それ以外（`label`・`priorMean`・`priorSd` を含む）は必須です。
9. **パスは `std::filesystem::u8path` で開いています。**
   - UTF-8 として扱い、Windows で日本語のフォルダーでも開けるようにするためです。
   - ビルドが C++17 であることを前提にしています。
10. **town.json と effects.json の数値・文言**:
    - baseVisit は 0.003〜0.006〜0.010 の範囲です。
    - `baseCategory` は基準 0.05〜0.40 に客層の色 0.6〜1.3 を掛けた対数です。
    - effects の `label` の文言は私が付けたものです。
11. **「読むもの」の他に読んだもの**:
    - `src/core/calendar.h`・`src/core/rng.h`・`src/core/game_data_access.cpp`
    - `tests/test_paths.h`・`tests/smoke_tests.cpp`
    - `scripts/test-linux.sh`・`scripts/check_docs.py`（冒頭）
    - `tests/run.ps1`・`.github/workflows/check.yml`（語句の検索のみ）
    - `tasks/mvp-data/worker-prompt.md`
12. **一時的に作って消したもの**:
    - `work/tmp-data/`（壊したデータ。`rm -r` で削除）
    - `tests/game_data_tests.cpp` 内の一時試験4件（削除）
