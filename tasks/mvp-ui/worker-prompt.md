# 作業：MVP の画面（src/ui）

- 背景：Super（スーパーの経営シミュレーション）の MVP。画面は `sim/public.h` だけを通してゲームを見る（情報の壁。`world/state.h`・`world/true_params.h` を include しない。`scripts/check_layers.py` が検める）。描画は Dear ImGui v1.92（`vendor/imgui/imgui.h`）と ImPlot（`vendor/implot/implot.h`）。
- 読むもの：`src/ui/ui_app.h`・`src/ui/ui_app_view.cpp`（今は題名の画面だけ）・`src/sim/public.h`・`src/sim/autoplay.h`・`src/world/public.h`・`src/observe/obs_log.h`・`src/belief/why.h`・`src/core/game_data.h`・`src/platform/ui_style.h`・`src/platform/app_main.cpp`（frame と prepareScene の呼ばれ方）、`docs/detail-ui.md` の U0・U1・U2.1・2.3・2.4・2.7・2.9。
- 担当ファイル：`src/ui/ui_app_view.cpp`（書き直す）、`src/ui/ui_models.h`・`src/ui/ui_models.cpp`（新規。一覧を作る純粋な関数。ImGui を include しない）。`scripts/scenes.txt`（場面の名前を足す）。
- やること：
  1. 一覧（ui_models）：`commandErrorText(CommandError)`（日本語の理由の文）、`productRows(data, store, obs, categoryId)`（名前・メーカー・容量・カテゴリ名・値札・基準の値段・在庫・昨日売れた数・欠品の印。categoryId が空なら全部）、`orderRows(...)`（商品ごとの仕入れ先・届く日数・最小の数・在庫・発注の残り・発注の案 = max(0, 直近7日の平均 × (届く日数+1) − 在庫 − 発注の残り) を最小の数の倍数に切り上げ）、`booksModel(obs)`（日ごとの売上・粗利・廃棄・資金の配列と、直近7日の合計）、`whyModel(data, beliefs, obs, day, productId)`（`explainCustomers` と、productId があれば `explainProductUnits` の結果を、表示用の行（ラベル・%・符号）にする。「その他」の行を最後に。%は (exp(寄与) − 1) × 100）。
  2. 画面（ui_app_view.cpp、UTF-8 BOM 付き）：題名（はじめる＝種を時刻から、つづきから＝保存 `<saveDir>/auto.json` があれば `loadGame`、終わる）→ ゲームの画面。ゲームの画面はメニューバー（「窓」で5つの窓の開閉、「保存」「題名へ」）と5つの窓：
     - 朝の机 `朝の机###desk`：日付・資金・評判（★の数）・今日の知らせ（新しい順に10件）・「1日進める」「週末まで」「次の知らせまで」・「おまかせ発注」（`autoMorning(game, false, beliefSeed(game))`）・終わったときは「経営は終わりです」と題名へのボタン。進めたら `<saveDir>/auto.json` に自動で保存し、失敗したら机に理由を出す。
     - 商品と値札 `商品と値札###products`：カテゴリの選び・表（productRows）・行ごとに値札の入力と「決める」（`setPrice`。結果は窓の下の1行に、通らなければ commandErrorText）。
     - 発注 `発注###orders`：表（orderRows）・数の入力（既定は発注の案）と「発注」（`placeOrder`）・発注の残りの一覧。
     - 帳簿 `帳簿###books`：ImPlot の折れ線（売上・粗利・資金）と、直近7日の表。
     - なぜ？ `なぜ？###why`：直近の日の客数の前日比の内訳（横棒か表）と、商品を選ぶとその商品の売れた数の内訳。available が偽なら「比べる前の日がありません」。
     既定の配置は 1920×1080 で重ならないように（机は右、商品と発注は左上と左下、帳簿と「なぜ？」は中央の上下）。窓の配置は `imgui.ini` に任せ、`SetNextWindowPos(…, ImGuiCond_FirstUseEver)`。
  3. 場面（prepareScene と uiSceneNames、checkScene）：`title`（題名）、`desk-day1`（種 1 の新しいゲームの朝。5つの窓を開く）、`game-month`（種 1 で `autoMorning(game, false, 1)` と `advance(OneDay)` を30回。帳簿と「なぜ？」を開き、「なぜ？」は在庫の一番売れた商品を選んだ状態）。checkScene：`desk-day1` は visibleStore の day が 0、`game-month` は observations の days が 30 件で、whyModel の客数の結果が available。保存は場面では書かない（config.saveDir に書いてよいのは画面の操作のときだけ）。`scripts/scenes.txt` に `desk-day1` と `game-month` を足す。
  4. データの場所：`makeUiApp` で `loadGameData(config.assetsDir の UTF-8)` を読み、問題があれば error に最初の問題を入れて nullptr。
- 確認：`python3 scripts/check_layers.py` が 0 件。`g++ -std=c++17 -fsyntax-only -Isrc -Isrc/vendor src/ui/ui_app_view.cpp` と `g++ -std=c++17 -fsyntax-only -Isrc -Isrc/vendor src/ui/ui_models.cpp` が通る（Windows のビルドは司令塔が Actions で行う）。`scripts/test-linux.sh` は、ほかの作業員の部品がまだ無いのでリンクで落ちることがある。その場合は落ちてよい（報告に書く）。
- 共通の決まり：C++17、名前空間 `sm`。日本語の文字列を含むファイルは UTF-8 BOM 付き。窓の題は `"題###ID"`。判定を画面に書かない（値札の検査などは `setPrice`・`placeOrder` が返す）。
- やらないこと：担当外のファイルを変えない。コミットしない。試験は書かない（画面の文言と並びは目視で見る）。
- 進め方：15ターン以内に書き始める。ターンが尽きても書いた分は残す。迷ったら推測で埋めず報告に書く。
