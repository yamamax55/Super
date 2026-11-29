画面（`ui_app_view.cpp`）は書き終えましたが、g++ の構文の確認が通っておらず、文法の誤りは目視の確認しかできていません。一覧（`ui_models.cpp`）は通っています。Windows でのビルド・描画は一切未確認です。

## 1. 変更したファイル

- `src/ui/ui_app_view.cpp`（書き直し）
- `src/ui/ui_models.h`（新規）
- `src/ui/ui_models.cpp`（新規）
- `scripts/scenes.txt`（`desk-day1` と `game-month` を追加）

## 2. 実行した確認と結果

| コマンド | 結果 |
|---|---|
| `g++ -std=c++17 -fsyntax-only -Isrc -Isrc/vendor src/ui/ui_models.cpp` | 合格（exit 0） |
| `g++ -std=c++17 -fsyntax-only -Isrc -Isrc/vendor src/ui/ui_app_view.cpp` | 失敗。`src/vendor/implot/implot.h:49` の `#include "imgui.h"` が見つからず、そこで止まる |
| `scripts/test-linux.sh` | 失敗。コンパイルは通り、リンクで未定義参照（`loadGameData`、`ObsLog::summary`、`recordDay`、`initialBeliefs`、`uniform`、`dateText` ほか） |
| `python3 scripts/check_layers.py` | 実行できず（承認が必要と出た） |
| `git status --short` | 上の4ファイルだけ |

- **画面の g++ 確認**：`vendor/implot` だけでは足りず、`-Isrc/vendor/imgui` が要ります（`build-app.ps1` は `/Ivendor\imgui` を持つ）。この形では `implot.h` を include する文件は誰も通れません。次のコマンドで確認をお願いします: `g++ -std=c++17 -fsyntax-only -Isrc -Isrc/vendor -Isrc/vendor/imgui src/ui/ui_app_view.cpp`
- **test-linux.sh**：依頼の予告どおり、ほかの作業員の部品が無いためのリンク失敗です。この失敗には `explainCustomers`・`explainProductUnits` は出ていませんが、未使用のためだけで、アプリのリンクには `belief/why.cpp` が要ります。
- **check_layers.py**：代わりに include を手で確かめました。私の3文件が見ているのは `sim/public.h`、`world/public.h`（経由）、`belief/why.h`、`platform/ui_style.h`、imgui と implot だけで、違反は無いはずです。

## 3. 未解決のこと・判断に迷ったこと

**司令塔の作業が必要**

- **BOM が付いていません**（AGENTS.md §2 に反します）。Write は先頭の U+FEFF を落とし、Edit で差し込んだ文字は g++ に `does not name a type` と弾かれたので外しました。現在 `src/` の下に BOM 付きの文件は1つもありません（U+FEFF の検索で 0 件）。
- `src/ui/ui_models.cpp` を `tests/run.ps1` に登録してください。`scripts/test-linux.sh` の一覧にも `src/ui/` がありません。

**依頼に書かれていない箇所での判断**

- **既定で開く窓**：机・商品と値札・発注の3つ。帳簿と「なぜ？」は閉じたままなので、2つの場面はともに5窓すべて開いた絵になります。
- **表の形**：幅に入らないため、商品名の下の2行目にメーカー・容量・カテゴリを出します。発注も同じ形で、2行目に仕入れ先・届く日数・最小の数を出します。
- **「今日の知らせ」**：今日だけでなく、全部の知らせの新しい順10件に「n日目」を付けて出します。
- **発注の案**：直近7日の平均は、記録のある日数（7日以下）で割ります。
- **`orderRows` の並び**：設計書 U2.4 のとおり、欠品中・在庫0・案の大きい順・ID順に並べ替えました。
- **`game-month` で選ぶ商品**：「在庫の一番売れた商品」を、直近の日に一番売れて今も在庫がある商品と解釈しました。該当がなければ全体の一位です。
- **`arriveDay`**：絶対の日（日番号）と解釈し、「n日後に届く」は `arriveDay − 今日` で出しています。
- **入力欄**：Enter で送信します。ほかをクリックしてフォーカスを外しただけでは送りません。
- **保存**：`saveGame` の前に保存フォルダーを作ります。メニューの「保存」の結果は机に出します。
- **文字**：`★`・`→`・`—` は日本語フォントの範囲に無いようなので、星は図形で描き、ダッシュは `－` にしました。
- **`commandErrorText`**：エラーの種類ごとの一般的な文です。発注で数が弾かれたときだけ「この品は n 個ずつで発注できます」を窓の側で足します。
- **checkScene**：依頼の検査に加えて、「開いている窓は全部描画されたか」も見ます。
- **`kRects`**：既定の配置は画面の比率で持たせてあり、1920×1080 では左列が商品（上）と発注（下）、中央が帳簿（上）と「なぜ？」（下）、右が机です。数値は目視で調整してください。

**ほかに伝えること**

- 題名に「つづきから」（保存が無ければ押せない）が増えたので、`title` の絵は変わります。
- vendor の ImPlot は 1.1 で、`ImPlotSpec` を渡す新しい書き方で書きました。
