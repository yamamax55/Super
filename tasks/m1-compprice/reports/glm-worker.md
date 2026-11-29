# GLM の作業員の最後の報告（m1-compprice、glm-5.4、21 ターン）

## 報告

### 1. 変更したファイル（すべて新規）

- `assets/competitors.json`
- `src/core/competitor_def.h`
- `src/core/competitors.h`
- `src/core/competitors.cpp`
- `tests/competitor_tests.cpp`

`git status --short` ではこの5つが未追跡として出るだけで、既存ファイルの変更はありません。ソースには日本語を書いていないので BOM は付けていません。JSON は BOM なしです。

### 2. 実行した確認と結果

| コマンド | 結果 |
|---|---|
| `g++ -std=c++17 -fsyntax-only -Isrc -Itests -Isrc/vendor src/core/competitors.cpp tests/competitor_tests.cpp` | 合格（出力なし） |
| `scripts/test-linux.sh testCompetitorProblems` | 合格（1件中1件、36アサーション） |
| `scripts/test-linux.sh` | 合格（34件中34件、24,235アサーション。新ファイルが自動で拾われ、試験33→34件） |
| `python3 scripts/check_docs.py` | 合格（0 problem） |
| `python3 -c "import json;json.load(open('assets/competitors.json'))"` | **未実行**。承認が必要として拒否されたため、やり直していません |

試験を最初に通したときは1回失敗しました。`CategoryDef` の一部だけの初期化が `-Werror=missing-field-initializers` に当たったもので、`id` と `label` を渡す形に直して通しました。

### 3. 未解決のこと・判断に迷ったこと

**未検証**
- **JSON の構文解析は通していません。** 目視でしか確認していません。JSON の文字列は CSV から写していますが、機械的な照合もしていません。
- MSVC のビルドと `tests/run.ps1` はこの環境では動きません。
- `src/core/competitors.cpp` の `tests/run.ps1` と `build-app.ps1` 登録、`game_data.cpp` の読み込みは、担当外なので手を付けていません。

**判断したこと（依頼に書かれていない点）**
- **10円丸めの中間（x5）は上に切上げ**ります（`std::llround`）。例は raw 105 → 108。試験に「raw 105, halfway goes up」の行を足しました。
- **100円の境界は `raw` の倍精度の値そのもので比べています。** raw が 99.5 以上 100 未満だと「100円未満」の側で丸まり、値札は 98 ではなく 100 になります。試験には入れていません。
- **掛ける順**は `(basePrice × priceIndex) × categoryIndex` に固定しています。
- **問題の文は1行で次のとおりです。** 先頭は `competitor "<id>": ` です。
  - `the id is a duplicate of an earlier row`
  - `the id is empty`
  - `the name is empty`
  - `priceIndex is 0 or less`
  - `categoryIndex "<category>" is 0 or less`
  - `distanceKm is negative`
  - `unknown category "<category>" in categories`
  - `unknown category "<category>" in categoryIndex`
- 問題の行は壊れている項目ごとに1行出します。空の ID と空の名前は別の行になり、知らないカテゴリは `categories` と `categoryIndex` で別の行になります。
- 問題の行に数値の値は入れていません。ロケールによって書式が変わるのを避けるためです。カテゴリの ID は入れました。
- 試験には、依頼に挙がった行に加えて次の行を入れています。
  - 問題：ID が空。
  - 値段：raw 0 → 1、空の一覧は全カテゴリを売る、ほかのカテゴリの指数は掛からない、両方の指数を掛ける（300 × 1.2 × 1.1 → 398）。依頼にあった raw 158 と raw 189.6 も入れています。
  - 複数の問題が同時にあるときに「行の順、次に検査の順」で出ることの確認。
- JSON は1欄1行で書きました。長い `categories` は2行に折り、`categoryIndex` は1行にしています。
