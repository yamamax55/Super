# Super 画面の詳細設計書 v0.2

- 作成：2026-11-28、元：基本設計 B12、状態：下書き（GLM の作業員、司令塔の確認前）。
- 元にした文書：[基本設計書](basic-design.md)（とくに B01・B02・B06〜B09・B12・B14）、[要件定義書](requirements.md) §4（F01〜F20）・§7。
- 扱う範囲：画面の一覧（`ui/ui_*_model`）と窓（`*_view.cpp`）、売り場図、導き（M1 の分）、確かめの場面（`--capture-ui`）。
- 扱わない範囲：世界モデル・観測・因果推論の式（`docs/detail-world-model.md`・`docs/detail-observation-belief.md` による）。保存の中身（B11）も触らない。
- 決めきれないことは U7 の表に置いた。本文で「仮」と書いた名前・数値・置き場所は、すべて U7 に対応する行がある。
- 取り込み元 g4exlike の作り（`ui_shell_view.cpp`・`ui_window_lists.h`・`ui_window_state.h`・`ui_layout_check.h`・`capture_ui.h`・`ui_desk_model.h`）は形を見ただけで、この文書では写していない。写すときは `docs/g4exlike-reuse.md` に書く。


## U0 司令塔の決定（v0.2）

下書きは GLM の作業員（`tasks/dd-ui/reports/glm-draft-20261128.md`）。司令塔が U1・U3・U7 を読み、未決事項を次のとおり決めた。本文と食い違うときはこの表を正とする。

| U | 決定 |
|---|---|
| U-01 | 店の見える状態の型 `VisibleStore` は `world/public.h`（隠れたものを持たない型だけ）、命令・`CommandReceipt`・`CommandError` は `sim/public.h`。`ui/` が include してよいのはこの2つと `observe/`・`belief/`・`books/`・`ontology/`・`core/`（構成の詳細設計 §0 の UD-24） |
| U-02 | 案A：閉店で止まらない。朝の机に昨日の要約を出す |
| U-03 | 案A：観測に「レジに並んだ人数の平均（時間帯ごと）」を足す（観測と因果推論の詳細設計 §2.1 の `waits` の表に欄を足す） |
| U-04 | 案のとおり。しきい値は `store.json` の `wasteWarnRate`（既定 0.15） |
| U-05 | `store.json` に置く：値札は基準の値段の 0.3〜3 倍（外は `BadValue`。3 倍を超える注意は世界モデル §4.7 のとおり）、カテゴリの % は 50〜200、見切りは **0〜90%**（世界モデル §5.4。U3 の表の「0〜100」は誤り）、チラシの品は 20 まで、実験は 7〜56 日・同時に 3 つまで |
| U-06 | 案A：人の配置の窓 |
| U-07 | 案のとおり。要件 §7.1 の「知らせ」は朝の机に含める |
| U-08 | 案A：朝の机の「調べる」の欄（アンケート・競合のチラシ・聞き込み） |
| U-09 | **進みは保存に入れる**（保存の詳細設計 §3.3 の `tutorial`。再開したときに同じ札から続けるため）。文と「済みにする命令」は `scenarios.json` |
| U-10・U-11・U-13〜U-17・U-20〜U-23・U-26・U-27 | 案のとおり（U-11 は案A、U-15 は朝の机とメニューの両方、U-16 は `assets/guide-terms.json` を保存・データの詳細設計 §2.1 に足す） |
| U-12 | 案B：文字の並びの格子と、文字→棚・カテゴリの対応表 |
| U-18 | 発注の案は `ui/` の一覧の関数が、観測（直近7日の売れた数の平均）と見える状態（在庫・発注の残り・届く日数）だけから出す：`max(0, 平均 × (届く日数 + 1) − 在庫 − 発注の残り)` を最小の数の倍数に切り上げ |
| U-19 | 見切りの対象は、期限の日が明日以下のロットだけ（世界モデル §5.4） |
| U-24 | 案B。ただし `--capture-ui` の場面では時刻を固定して描く（PNG を同じにする） |
| U-25 | 出さない語：SCM・交絡・係数・ロジット・効用・回帰・事前分布。事典の用語のデータに置く |
| 照合（`tasks/detailed-design/reports/claude-crosscheck-20261128.md`）で決めたこと | 下の行。本文の型・名前より優先する |
| 商品の ID | `product/u_001` の形（保存・データの詳細設計 §1.2）。本文の `product/4902220770199` の例は誤り |
| `AdvanceMode` | `OneDay`・`ToWeekEnd`・`ToNextNotice`。定義は `sim/public.h` に1か所 |
| 実験の型 | 観測と因果推論の詳細設計 §6.1 の `ExperimentPlan`（`Assignment`・`Unit`・`metric`・`covariates`・`startDay`）を正とし、`ExperimentDesign` は使わない。地区の単位はチラシの施策だけ。日数の下限は `max(7, k + 5)`（同 §6.1） |
| なぜ？の量 | 観測と因果推論 §4.1 の4つ（商品の売れた数・カテゴリの売上・客数・粗利）。`WhyMetric::Waste` は外す。`AnalyzeHistory` は同 §6.1 の `Metric` を使う |
| 仮説の図の行 | 一覧の型は `BeliefViewRow`（`belief/` の `BeliefRow` と名前を分ける）。状態は `BeliefRow::Stance`（`Effective`・`NotEffective`・`Unknown`）を使う。隠れた効果の行は、聞き込みで明かされたものだけを出し、`SetBeliefState` もそれだけを受け付ける |
| 売り場図の格子 | U4.1 の例（長方形の一覧）は案A。決定は U-12 の案B（文字の格子と対応表）。棚は売り場に属する |
| 発注の案 | U2.4 の「W による」は U-18 による |
| 命令の検査（U3.3 の直し） | `SetPrice`：基準の値段の 0.3〜3 倍、外は `BadValue`（`TooLarge` は使わない）。`PlaceOrder`：最小の数の倍数でなければ `BadValue`、発注の額が資金を超えれば `NoMoney`（仕入れは発注の日に払う。世界モデル §6）。`SetStaffing`：1人の1日の勤務が `maxHoursPerDay` を超える・同じ時間帯に2つの役は `TooLarge`。`SetBusinessHours`：開店 ≤ 12:00・閉店 ≥ 17:00・15分刻み、外は `BadValue`。`SetCategoryPrice`：50〜200%、カテゴリの全部の値札を上書きする |
| 導きの進み | U-09 のとおり保存に入れる。U5.2 の「入れない」は誤り |
| `game-month` | 方針は `keep`（ヘッドレスの既定。構成の詳細設計 §0）。資金が尽きて `game_over` になった場合も、検査は「終わりの判定を通らない負の資金が無い」 |
| 廃棄の多い棚 | 観測の `productSales` の閉店の行の廃棄の数から、売り場ごとに出す（観測と因果推論 §2.1） |

## U1 方針

### 1.1 画面とロジックの分離

```
 ② observe/ ・ ③ belief/ ・ 店の見える状態 ・ books/ ・ 知らせの台帳
        │  読む（隠れた係数は読まない）
        ▼
 ui/ui_<名前>_model.cpp   ← 一覧（ImGui を含まない普通の C++。試験できる）
        │  構造体を渡すだけ
        ▼
 ui/<名前>_view.cpp       ← 一覧だけを見て描く。判定を書かない
        │  プレイヤーの操作を「命令」として渡す
        ▼
 ロジック（world/・belief/）  ← 検査して、通らなければ理由を返す
```

- 一覧の構造体は ImGui・DirectX・`world/` の頭ファイルを含まない（g4exlike `ui_window_lists.h` と同じ作り）。文字列はすべて UTF-8。
- 窓は一覧の欄を並べるだけ。並び替え・絞り込み・タブの切り替え・入力の下書きは窓が持つ状態（UI の状態）で、保存に入れない（B11）。
- 一覧を作る関数は、状態を変えない（g4exlike `ui_desk_model.h` の「Nothing here changes the state or the rules」と同じ）。
- 窓に表示する内部の ID（`product/…`・`dept/…`）は描かない。構造体は ID を持つが、画面に出す名前は一覧の側で用意する（要件 §7.3）。

### 1.2 情報の壁（基本設計 B01.1）

- 一覧を作る関数が読んでよいもの：②の観測の記録（`observe/`）、③の仮説の図（`belief/`）、店の見える状態（在庫のロット・値札・品揃え・人の配置・発注の残り・チラシ・営業の時間）、帳簿（`books/`）、知らせの台帳、暦（`core/`）。
- 読まないもの：①の隠れた係数・隠れた原因の値・本当の見込み（期待値）。`ui/` と `belief/` は `world/` を include しない（B14。`scripts/check_layers.py` で検める）。
- 「もし〜なら」の見込みは `belief/` の出力だけを見る。真の世界を先に回した値は、構造体に欄を作らない（欄がなければ渡りようがない）。
- 売り場図の客の点は見た目だけ。点の位置をロジックは読まない（U4）。

### 1.3 窓の題と配置

- 窓の題は `"題###不変の ID"`（AGENTS.md §2）。ID は半角の英数と `-` だけ。題の文が変わっても ID が同じなら配置は保たれる。
- 配置（位置・大きさ）と開閉・最小化は `imgui.ini`（利用者の設定のフォルダー）にだけ残す。g4exlike と同じく、ImGui の設定の書き込みに `[SuperShell][<ID>]` の `open=`・`minimized=` の行を足して復元する（`ui_shell_view.cpp` の `settingsOpen`・`settingsLine`・`settingsWrite` の形）。
- 「窓の配置を既定に戻す」で `imgui.ini` を消して、既定の位置に一度だけ描く（g4exlike `requestReset` の形）。
- 既定の位置は画面の大きさに対する割合で持つ（1920×1080 を基準、要件 §7.3）。整数ピクセルは `floor(割合 × 画面)` で出す（g4exlike `defaultRect` と同じ）。
- 画面の外に題の帯を出さない（g4exlike `keepTitleOnScreen` の形）。

既定の配置（仮。数値は目視で調整する）：

| 窓 | 位置と大きさ（左・上・幅・高さ。画面に対する割合） | 最初から開く |
|---|---|---|
| 売り場図 `###floor` | 0.005・0.035・0.560・0.620 | はい |
| 朝の机 `###desk` | 0.745・0.035・0.250・0.620 | はい |
| 日報と帳簿 `###books` | 0.005・0.665・0.560・0.320 | いいえ |
| 商品と値札 `###products`・事典 `###guide`・実験 `###experiments`・仮説の図 `###beliefs` | 0.195・0.090・0.540・0.600 | いいえ |
| 発注 `###orders`・チラシ `###flyer` | 0.245・0.110・0.440・0.560 | いいえ |
| 人の配置 `###staff` | 0.295・0.130・0.340・0.460 | いいえ |
| なぜ？ `###why`・もし〜なら `###whatif` | 0.245・0.110・0.440・0.560 | いいえ |

- 開いた窓は売り場図の上に重なる（売り場図は下地）。朝の机はどの窓が開いても隠さない（U6 の「重なり」の検査）。
- 窓の開閉は「窓」のメニューから。ショートカットのキーは M1-8 で決める（この文書では決めない）。

### 1.4 共通の型

一覧の構造体は `ui/ui_<名前>_model.h` に置く。名前空間は `sm`（B14）。どの窓でも同じ形の部品：

```cpp
namespace sm {
using Yen = std::int64_t;            // 円の整数（B09）
using Id = std::string;              // オントロジーの ID（"product/4902220770199"。画面に出さない）

enum class RowTone { Normal, Warn, Bad, Good, Muted };   // 行の色合い

// 「別の窓を開く」ボタン（g4exlike UiOpenTarget の形）。window は窓の ID（"products"）。
// tab は窓のタブ（-1 はそのまま）。target は開いてから選ぶもの（売り場・商品の ID。空ならなし）。label はボタンの文字。
struct OpenTarget { std::string window; int tab=-1; Id target; std::string label; };

// 命令の受け取り。error はロジックが返す列挙（U3.1）。reason は一覧の側で列挙から作る理由の文（空なら受理）。
struct CommandReceipt { bool accepted=false; CommandError error=CommandError::None; std::string reason; };
}
```

- 理由の文をロジックが持たず、一覧の側の関数 `commandErrorText(CommandError, const Command&)` で作る（g4exlike `uiOfferRefusalText`・`uiLoadChangeRefusalText` と同じ分け方）。ロジックには日本語の文を置かない。
- 受け取った命令の結果は、押した窓のいちばん下の1行に表示する（「決まりました」か、理由の文）。入力の下書きは現在の値に戻す。

### 1.5 境界の型（店の見える状態・命令）

- 一覧は「店の見える状態」（在庫のロット・値札・品揃え・人の配置・発注の残り・チラシ・営業の時間）と、命令の型（`SetPrice` など）・検査の結果の列挙（`CommandError`）を使う。ロジックも同じ型を使う。
- B14 では在庫と店の運営は `world/` にあり、`ui/` は include できない。だから上の3つ（見える状態・命令・結果の列挙）を「型だけの頭ファイル」として、`ui/` と `world/` の両方が include できる所に置く必要がある。置き場所は決めていない（U7 の U-01）。
- この文書では、その頭ファイルを「境界の頭ファイル」と呼び、店の見える状態の型を作業名 `VisibleStore` と呼ぶ。中身は `docs/detail-world-model.md` による。

## U2 窓ごとの設計（基本設計 B12.1 の12の窓）

各窓の節は (a) 一覧の構造体と欄、(b) 操作と命令、(c) 空のとき・在庫0・資金0のときの表示、(d) 段階、の順で書く。欄のうち「観測」と書いたものは②から、「見える状態」と書いたものは `VisibleStore` から読む。

一覧の構造体のうち、命令も使う列挙・構造体（`AdvanceMode`・`StaffRole`・`WhyMetric`・`WhatIfChange`・`SplitMethod`・`ExperimentDesign`・`BeliefState`）は境界の頭ファイルに定義を置き、一覧はそれをそのまま使う（U3.1）。下の節では窓ごとに併記している。

### 2.1 朝の机 `###desk`

朝の机が1日の入口（B01.2）。今日の知らせ・届いた荷・天気予報・今日決めること・導きの札・「進める」のボタンを置く。

(a) 一覧 `DeskModel`（`ui/ui_desk_model.h`）

```cpp
enum class NoticeKind { Cash, Stockout, Supplier, Complaint, Experiment, Month, Scenario, Guidance, Info };
enum class NoticeLevel { Info, Warn, Alarm };
enum class AdvanceMode { OneDay, Weekend, NextNotice };

struct NoticeRow {
    Id id;                         // 知らせの台帳の ID
    int day=0;                     // 起きた日
    NoticeKind kind=NoticeKind::Info;
    NoticeLevel level=NoticeLevel::Info;
    bool pinned=false;             // 止まる条件の知らせは先頭に置く
    std::string title, body;       // 見出しの1行と、詳細（空ならなし）
    OpenTarget open;               // 関係する窓（window が空ならボタンなし）
};
struct DeliveredRow { Id productId; std::string name; int units=0; };                    // 今日届いた荷（見える状態）
struct WeatherRow { std::string dayLabel; bool forecast=true; std::string sky; int tempMinC=0, tempMaxC=0; };  // 観測
struct DecisionRow { std::string id, title, note; bool done=false; OpenTarget open; };   // 今日決めること
struct AdvanceButton { std::string label; AdvanceMode mode; std::string blocked; };
struct YesterdayRow { std::string sales, customers, waste; OpenTarget open; };   // 昨日の日報の要約（帳簿）
struct DeskModel {
    int day=0; std::string dateLabel;          // 「4月1日（月）」（core/calendar）
    std::string cashLabel; bool cashAlarm=false;    // 「資金 1,234,567 円」
    std::optional<YesterdayRow> yesterday;          // 2日目以降だけ
    std::vector<NoticeRow> notices;            // 知らせの台帳（新しい方を上）
    std::vector<DeliveredRow> delivered;
    std::vector<WeatherRow> weather;
    std::vector<DecisionRow> decisions;
    std::vector<GuidanceCard> guidance;        // 1日目だけ（U5.1 に定義がある）
    std::vector<AdvanceButton> advance;        // 1日進める・週末まで・次の知らせまで
};
```

- 止まる条件の知らせ（B02.2：資金の警告、欠品が3日続いた商品、仕入れ先の欠品、実験の終わり、月の終わり、シナリオの節目）を先頭に置く。並びは台帳の順で、同じ台帳なら常に同じ並び。
- 「今日決めること」は、見える状態から機械的に出す（例：在庫が発注の点を下回る商品がある→「発注を決める」、今週のチラシが未決→「チラシを決める」、月の目標に遅れ→「帳簿を見る」）。出す規則の一覧は U7 の U-21。

(b) 操作と命令

| 操作 | 命令 | 備考 |
|---|---|---|
| 進めるボタン（3つ） | `Advance{mode}` | `blocked` に理由があるときは押せない。進めている間は画面の入力を止める |
| 知らせの「開く」 | なし（窓を開くだけ） | `NoticeRow::open` |
| 導きの札の「開く」「このままでよい」 | なし（UI の状態。U5） | |
| 「今日決めること」の「開く」 | なし | `DecisionRow::open` |

(c) 表示

- 知らせなし：「今日の知らせはありません」。届いた荷なし：「今日の届け物はありません」。
- 1日目：昨日の行を出さない。ゲームは閉店で止まらず翌朝まで進む（B02.2）ので、昨日の要約を机に出す。閉店で止めて日報を見せるかは U7 の U-02。
- 資金が 0 以下、または資金の警告の知らせがある：資金の行を赤（`RowTone::Bad`）。警告の知らせは先頭に置き、題の帯を警告色にする。
- 知らせが多い：窓の内側をスクロールする（行を畳まない。止まる条件の知らせを見落とさせないため）。

(d) 段階：M1（M1-8・導きは M1-8b）。観測の購入・聞き込みをこの窓に置くかは M2 で決める（U7 の U-08）。

### 2.2 売り場図 `###floor`

上から見た店。描き方は U4。

(a) 一覧 `FloorModel`（`ui/ui_floor_model.h`）

```cpp
enum class ShelfTone { Normal, Stockout, Waste };
struct FloorShelf { Id id, departmentId; std::string label; int x=0, y=0, w=0, h=0;   // 格子のマス単位
                    ShelfTone tone=ShelfTone::Normal; std::string stockoutLabel, wasteLabel; };
struct FloorRegister { Id id; int x=0, y=0; int queue=0; };    // queue の出どころは U7 の U-03
struct FloorDot { float x=0, y=0; };                          // 格子の座標（マス単位、小数あり）
struct FloorModel {
    int gridW=0, gridH=0;                                      // 格子の大きさ（マス）
    std::vector<FloorShelf> shelves;  std::vector<FloorRegister> registers;
    int entranceX=0, entranceY=0, entranceW=0;
    std::vector<FloorDot> dots;                                // 選んだ時間帯の客の点（上限 300）
    int visitors=0;                                            // その時間帯の来店数（観測）
    int band=0;                                                // 選んだ時間帯（0 午前・1 午後・2 夕方）
    int shownDay=0;                                            // 見ている日
    std::vector<std::string> legend;                           // 凡例の文
};
```

- 棚・レジ・入口の位置は `assets/store-layout.json` から（U4.1）。
- 棚の色は、その売り場の商品の、見ている日（既定は昨日）の記録から出す：欠品の記録が1つでもあれば `Stockout`、なければ廃棄がしきい値を超えていれば `Waste`（U4.3）。両方あるときは欠品を優先し、詳細の文に両方を出す。

(b) 操作と命令

| 操作 | 命令 | 備考 |
|---|---|---|
| 棚を押す | なし | 商品と値札の窓を開き、その売り場に絞る |
| レジを押す | なし | 人の配置の窓を開く |
| 時間帯（午前・午後・夕方）を切り替える | なし | 点と来店数が変わる（UI の状態） |

(c) 表示：営業がまだない（1日目の朝）か来店数 0 のときは点を描かず、「まだ客の記録はありません」と出す。

(d) 段階：M1。

### 2.3 商品と値札 `###products`

左に売り場の木（売り場→カテゴリ）、右に商品の表。値札・見切り・品揃え（置く・外す）を決める。

(a) 一覧 `ProductsModel`（`ui/ui_products_model.h`）

```cpp
struct ProductRow {
    Id productId, categoryId;
    std::string name, maker, capacity;      // 商品名・メーカー・容量（products.json）
    Yen basePrice=0, price=0;               // 基準の値段・今の値札
    int stock=0;                            // 在庫（ロットの合計）
    int daysToExpiry=-1;                    // 一番近い期限までの日数（-1 は期限なし、または在庫なし）
    int sold7=0;                            // 直近7日の売れた数（POS）
    bool shelved=false;                     // 棚に置いている
    bool stockout=false;                    // 昨日の欠品の記録
    bool onFlyer=false;                     // 今週のチラシの品
    RowTone tone=RowTone::Normal;
};
struct CategoryRow { Id categoryId, departmentId; std::string label; int percent=100; int productCount=0; };
struct DepartmentRow { Id departmentId; std::string label; int shelfSlots=0, shelfUsed=0; };   // 棚の枠
struct ProductsModel {
    std::vector<DepartmentRow> departments;  std::vector<CategoryRow> categories;
    std::vector<ProductRow> products;        // 品揃えにある商品と、置いていない商品の両方
    Id selected;                             // 選択中の商品
    int maxPriceYen=0;                       // 値札の上限（U3）
    CommandReceipt last;
};
```

(b) 操作と命令

| 操作 | 命令 | 備考 |
|---|---|---|
| 木で売り場・カテゴリを選ぶ | なし | 表を絞るだけ |
| 商品の値段を決める | `SetPrice{productId, yen}` | 決定のボタンか Enter で送る |
| カテゴリの「基準の値段の何%」を決める | `SetCategoryPrice{categoryId, percent}` | そのカテゴリの商品に一括（B06） |
| 見切りの率を決める | `SetMarkdown{targetId, percent}` | 売り場・カテゴリごと、商品ごと（B06） |
| 商品を棚に「置く」「外す」 | `SetShelved{productId, on}` | 枠に空きがなければ押せない |
| 欠品の行の「発注」 | なし | 発注の窓を開き、その商品を選ぶ |

- m1-assort の実装：枠は売り場でなくカテゴリごと（`products.json` の `slots`）。カテゴリを選ぶと「棚の枠 7 のうち 7 を使用」を出し、各行の右に「外す」「置く」（枠が満ちていれば「置く」は押せない）。外した行は淡色で、状態に「棚に無い」。発注の窓では棚に無い商品を最後に並べ、おまかせ発注は棚に無い商品を頼まない。チラシの品の候補は棚の商品だけ。場面 `assort-day2`。
- m1-markdown の実装：商品と値札の窓でカテゴリを選ぶと、その上に「見切り（期限が明日までの品を閉店前に）」の率を「−」「＋」で 10% ずつ変える欄と、昨日に見切りで売れた数を出す。場面 `markdown-week`。

(c) 表示

- 在庫 0：在庫の欄を赤にし、「欠品中」（昨日の欠品の記録があるとき）を出す。置いていない商品の行は淡色（`RowTone::Muted`）。
- 売り場の棚の枠が一杯：「置く」を押せなくし、「この売り場の棚は一杯です（枠 n）」と出す。
- 商品を置いていない売り場・カテゴリ：「まだ商品を置いていません」。
- 期限が今日のロットがある：「期限 今日」の印。
- 資金 0：値札を変えるのに金は要らないので、押せるまま。

(d) 段階：M1。M3 から仕入れ先の選択（F16）を足す。

### 2.4 発注 `###orders`

(a) 一覧 `OrdersModel`（`ui/ui_orders_model.h`）

```cpp
struct OrderRow {
    Id productId; std::string name;
    int stock=0;                    // 在庫（ロットの合計）
    int inbound=0;                  // 発注の残り（届く予定の数）
    std::string inboundLabel;       // 「2日後に12・4日後に24」（空ならなし）
    int leadDays=0;                 // 届く日数（仕入れ先）
    int minOrder=0;                 // 最小の発注
    int sold7=0;                    // 直近7日の売れた数（POS）
    bool stockout=false;            // 昨日の欠品の記録
    int suggest=0;                  // 発注の案（0 は案なし）
};
struct OrdersModel { std::vector<OrderRow> rows; std::string supplierNote; CommandReceipt last; };
```

- 行の並びは一覧で決める：欠品中の商品、在庫 0 の商品、案の大きい順、商品の ID の順。窓では並べ替えない（同じ状態なら常に同じ並び）。
- `suggest` の出し方は `docs/detail-world-model.md` による（U7 の U-18）。

(b) 操作と命令

| 操作 | 命令 | 備考 |
|---|---|---|
| 行の数を入れて「発注」 | `PlaceOrder{productId, units}` | 決定のボタンか Enter で送る |
| 「案を入れる」 | なし | 入力欄に `suggest` を入れるだけ |
| 行を押す | なし | 商品と値札の窓を開き、その商品を選ぶ |

(c) 表示

- 発注の残りなし：欄は「—」。
- 案なし：欄は「—」。
- 入力が最小の発注に満たない：決定を押せなくし、「この品は n 個から発注できます」と出す（ロジックの検査も同じ条件で拒む）。
- 資金 0：ロジックが拒み、理由の文を窓の下に出す。
- 仕入れ先の欠品の知らせ（M3）：その商品の行を押せなくし、理由を出す。

(d) 段階：M1。M3 から仕入れ先の選択（`supplierId`）と切り替えを足す。

### 2.5 人の配置 `###staff`

(a) 一覧 `StaffModel`（`ui/ui_staff_model.h`）

```cpp
enum class StaffRole { Register, Stocking, Deli };     // レジ・品出し・惣菜
struct StaffingCell { int count=0; std::string blocked; };
struct StaffRow { Id staffId; std::string name; StaffRole role; Yen hourlyWage=0; };
struct WaitNote { std::string bandLabel; int waitComplaints=0; };   // 時間帯ごとの待ちの苦情（観測）
struct StaffModel {
    std::string hoursLabel; int openMinute=0, closeMinute=0;        // 営業の時間（見える状態）
    StaffingCell cells[3][3];                                        // 時間帯 × 役
    int staffTotal=0;
    std::vector<StaffRow> staff;
    std::vector<WaitNote> wait;                                      // 昨日の分
    std::string laborLabel;                                          // 「今日の人件費の見込み ○円」（ロジックが出す額）
    CommandReceipt last;
};
```

(b) 操作と命令

| 操作 | 命令 | 備考 |
|---|---|---|
| セルの人数を変える | `SetStaffing{band, role, count}` | 決定のボタンか Enter で送る |
| 開店・閉店の時刻を変える | `SetBusinessHours{openMinute, closeMinute}` | どの窓に置くかは U7 の U-06（仮にこの窓） |

(c) 表示

- レジが 0 人の時間帯：そのセルを赤にし、「レジが0人の時間帯があります。客が並びます」と出す（止めはしない。B15 の境界「レジ 0 人」）。
- 従業員が 0 人：すべてのセルを押せなくし、「従業員がいません」と出す。
- 待ちの苦情 0：「待ちの苦情はありません」。1日目：待ちの行を出さない。
- 人数が従業員の数を超える：押せなくし、「従業員は n 人までです」と出す。

(d) 段階：M1。

(e) m1-staff-ui の実装（最小限）：役はレジと品出し（惣菜は後）。人数は「−」「＋」で1人ずつ変え、その場で命令を送る（決定のボタンは置かない）。営業の時間は 15 分刻みの選び箱。表示は、この配置に要る人数（`minStaffNeeded`）・今日の人件費の見込み・昨日の時間帯ごとの平均の待ち・待ちきれなかった客の数・品出しが追いつかなかった売り場（％）。苦情の文は後。場面 `staff-day2`（2日目の朝）。

### 2.6 チラシ `###flyer`

(a) 一覧 `FlyerModel`（`ui/ui_flyer_model.h`）

```cpp
struct FlyerItemRow { Id productId; std::string name; Yen regularPrice=0, salePrice=0; bool shelved=true; };
struct DistrictRow { Id districtId; std::string label; int households=0; bool selected=false; };
struct FlyerModel {
    std::string weekLabel;                       // 「4月1日の週」
    bool editable=true; std::string lockedLabel; // 出した後は読むだけ
    std::vector<FlyerItemRow> items; int maxItems=0;
    std::vector<DistrictRow> districts;
    Yen cost=0;                                  // 費用の見込み（ロジックが出す額）
    std::string note;                            // 「配る世帯 ○」
    CommandReceipt last;
};
```

(b) 操作と命令

| 操作 | 命令 | 備考 |
|---|---|---|
| 特売の品を足す・外す、値段を変える、地区に印を付ける | なし | 下書き（UI の状態） |
| 「この内容で出す」 | `SetFlyer{weekStartDay, items, districts}` | 週の計画をまるごと置き換える |
| 「やめる」 | `SetFlyer{weekStartDay, {}, {}}` | 品なし＝出さない |

(c) 表示

- 特売の品なし：「特売の品はまだありません」。
- 地区が1つも選ばれていない：「出す」を押せなくし、「配る地区を選んでください」と出す。
- 品数が上限：「品を足せません（1週間に n 品まで）」。
- 資金 0：ロジックが拒み、理由の文を窓の下に出す。
- 出した後：入力をすべて読むだけにし、配られる週を出す。

(d) 段階：M1。

(e) m1-flyer の実装：窓は発注の窓の場所（朝の机の「チラシ」で開くと発注の窓を閉じる）。上に今週と次の週のチラシの1行。下書きは、売り場→品→特売の値段で「足す」、行ごとに「外す」。次の週の計画があれば、それを下書きの初めにする。地区は世帯数つきの印。費用の見込みはロジックの `flyerCost`。「この内容で出す」「やめる」。場面 `flyer-week`。

### 2.7 日報と帳簿 `###books`

タブ：日報・週報・月の損益・推移・目標。

(a) 一覧 `BooksModel`（`ui/ui_books_model.h`）

```cpp
struct ReportRow { std::string label, value, diff; RowTone tone=RowTone::Normal; OpenTarget open; };   // 売上・客数・粗利・廃棄・欠品・苦情
struct BooksRow { std::string label; std::vector<Yen> cells; bool total=false; RowTone tone=RowTone::Normal; };
struct BooksTable { std::string title; std::vector<std::string> columns; std::vector<BooksRow> rows; };
struct TrendSeries { std::string label; std::vector<double> values; };
struct TrendPlot { std::string title, empty; std::vector<double> days; std::vector<TrendSeries> series; };
struct GoalRow { std::string label, target, current; bool done=false; };
struct BooksModel {
    int day=0;
    std::string cashLabel; bool cashAlarm=false; std::string cashWarning;   // 資金の警告の文（空ならなし）
    std::vector<ReportRow> dayReport;      // 日報
    BooksTable week, month;                // 週報・月の損益
    std::vector<TrendPlot> trends;         // ImPlot で描く
    std::vector<GoalRow> goals;            // 月の目標（粗利・客数・廃棄率・評判から、シナリオが選ぶ）
    std::vector<OpenTarget> why;           // M2：「なぜ？」へのボタン
};
```

- 科目と集計は `books/ledger`（B09）による。一覧は帳簿の値を並べるだけで、足し算をしない。
- 推移の系列には NaN・無限大を入れない（値がない日はその日を series に入れない。ImPlot は NaN の点を飛ばすが、検査で見つけやすくするため）。

(b) 操作と命令：タブの切り替え（UI の状態）。「なぜ？」のボタンで窓を開く（M2）。借入のボタンは U7 の U-10。

(c) 表示

- 1日目：「まだ日報はありません」。推移は2日目から出す（点が1つのときは点だけを描く）。
- 月の損益：月の途中は「今月のこれまで」、月が終わった朝に「○月の損益」を出す。
- 目標がシナリオに無い：目標のタブを出さない。
- 資金の警告：警告の文を赤で、タブの題に印を付ける。

(d) 段階：M1（日報・週報・月の損益・推移・目標）。

(e) m1-books の実装：タブは週報・月の損益・日報（推移は日報のタブの中）。週報は直近7日とその前の7日、月の損益は暦の月ごとの列（締まっていない月は「○月（これまで）」）。行は日数・客数・売上・原価・粗利・廃棄・人件費・光熱費・家賃・チラシ・営業の利益。合計は `books/ledger` が出し、窓は並べるだけ。目標のタブは段C2。

(f) m1-goals の実装：「目標」のタブに、シナリオの名・期限・資金と目標、今月のこれまでの3つ（粗利・1日の客数・廃棄の率）と目安、締まった月の ○×。結果は sim の `monthResults`・`monthSoFar`（観測の記録から作る）。朝の机の終わりの文に、勝ち・負け・資金が尽きた、を出す。場面 `goals-month`。

### 2.8 事典 `###guide`

タブ：用語・つながり・出典。

(a) 一覧 `GuideModel`（`ui/ui_guide_model.h`）

```cpp
struct GuideEntry { std::string id, title, category, summary; std::vector<std::string> paragraphs; std::vector<OpenTarget> related; };
struct TermTag { std::string id, word; };                         // ほかの窓の語 → 事典の項目
struct RelationLine { std::string relation, targetLabel; OpenTarget open; };   // 「代わりになる：○○」
struct EffectLine { std::string label, state; OpenTarget open; };// 仮説の網の1行（M2）
struct ThingCard { Id key; std::string label, kind; std::vector<RelationLine> relations; std::vector<EffectLine> effects; };
struct SourceRow { std::string name, table, date, terms; };       // 出典（assets/data-sources.json）
struct GuideModel {
    std::vector<GuideEntry> entries;  std::vector<TermTag> terms;
    std::vector<ThingCard> things;    std::vector<SourceRow> sources;
};
```

- 「つながり」に出す関係は、売り場の木・仕入れ・地区・`substitutes`・`bought_with`（あることだけ、強さは出さない）と、仮説の網（B03.2）。真の網は作らない。
- 強さの欄を持たない（持たなければ出しようがない）。

(b) 操作と命令：検索の欄、項目を選ぶ、リンクを押して窓を開く。ロジックへの命令は無い。

(c) 表示：該当がなければ「見つかりません」。出典の記録が無ければ「まだ出典の記録はありません」。つながりが無ければ「つながりはありません」。

(d) 段階：M1（用語・出典・見える関係）。M2（仮説の網）。用語の文をどこに置くかは U7 の U-16。

### 2.9 なぜ？ `###why`

(a) 一覧 `WhyModel`（`ui/ui_why_model.h`）

```cpp
enum class WhyMetric { Sales, Customers, GrossMargin, Waste };   // F10
enum class WhyPeriod { PrevDay, PrevWeek };
struct WhyRow { std::string label, change; RowTone tone=RowTone::Normal; OpenTarget open; };   // 観測できる原因ごと
struct WhyTable {
    std::string title;                      // 「売上の前日比」
    std::string before, after, change;      // 整形済み
    std::vector<WhyRow> rows;
    std::string other;                      // 「その他」の分
    std::string note;                       // 「見立てで説明できない減りが 12% あります」
};
struct WhyModel { std::vector<WhyTable> tables; std::vector<std::string> unavailable; };
```

- 表の中身（どの原因にどれだけ分けるか）は `belief/why` が作る（B08.2）。分け方は `docs/detail-observation-belief.md` による。一覧は並べるだけ。

(b) 操作と命令：対象（売上・客数・粗利・廃棄）と期間（前日・前週）を選ぶ（UI の状態）。行のリンクから仮説の図・実験・事典を開く。状態を変える命令は無い。

(c) 表示

- 1日目：「昨日の記録がありません（2日目から）」。前週比は8日目から（それまでは選べない）。
- 変化なし：「前日と変わりません」。
- 観測できた原因がどれも動いていない：行は空で、変化はすべて「その他」。

(d) 段階：M2。

### 2.10 もし〜なら `###whatif`

(a) 一覧 `WhatIfModel`（`ui/ui_whatif_model.h`）

```cpp
struct WhatIfChange { std::string kind; Id target; std::string before, after;   // 値段・発注・人数・チラシ（F11）
                      bool valid=true; std::string invalidLabel; };
struct WhatIfResult { std::string metric; std::string now, low, mid, high; };    // 今の見込みと、変えたときの見込み（10〜90% の幅）
struct WhatIfModel {
    std::string horizonLabel;                 // 「明日」「1週間」
    std::vector<WhatIfChange> changes;        // 仮の変更（下書き）
    bool computed=false;                      // 計算済みか（変更をしたら false に戻す）
    std::vector<WhatIfResult> results;
    std::string note;                         // 「幅が広い：確からしさが低い」
    std::vector<std::string> warnings;
};
```

- 見込みと幅は `belief/whatif` が出す（B08.3。係数の組を32本引く）。一覧は並べるだけ。

(b) 操作と命令

| 操作 | 命令 | 備考 |
|---|---|---|
| 変更を足す・外す・値を変える | なし | 下書き（UI の状態） |
| 「計算する」 | `RunWhatIf{changes, horizonDays}` | 状態を変えない。同じ入力なら同じ結果 |
| 「この変更を実際に決める」 | 変更の種類ごとの命令（`SetPrice` など） | 朝の区間だけ。各命令をそのまま送る |

(c) 表示：変更が無ければ「変更を足すと見込みが出ます」。計算前は結果を出さない。朝の区間でなければ「実際に決める」を押せなくする。

(d) 段階：M2。

### 2.11 実験 `###experiments`

(a) 一覧 `ExperimentsModel`（`ui/ui_experiments_model.h`）

```cpp
enum class SplitMethod { AlternateDays, Weekday, District };      // 日を交互に／曜日で／地区で
enum class ExperimentState { Running, Finished, Cancelled };
struct ExperimentRow { Id experimentId; std::string title; ExperimentState state; std::string progress; OpenTarget open; };
struct ExperimentDesign {
    std::string action; Id target;           // 施策の種類と対象（商品・売り場・地区）。種類の一覧は docs/detail-observation-belief.md による
    SplitMethod split=SplitMethod::AlternateDays;
    int days=0; bool drawLots=true;          // 「くじで決める」
    std::string blocked;                     // 始められない理由（空なら始められる）
};
struct ExperimentResult {
    std::string diff, range, chance;         // 差・幅（95%）・「10回に1回は偶然でもこのくらいの差が出ます」
    std::vector<std::string> warnings;       // 群の偏り・日数の不足・同時に別の施策を変えた
    bool decided=false; std::string blocked;
};
struct ExperimentsModel { std::vector<ExperimentRow> experiments; Id selected; ExperimentDesign design;
                          std::optional<ExperimentResult> result; CommandReceipt last; };
```

- 差・幅・見込み・注意の文は `belief/experiment` が出す（B08.4）。専門用語を使わない文はロジックの列挙を一覧の側で文にする。

(b) 操作と命令

| 操作 | 命令 | 備考 |
|---|---|---|
| 設計を埋めて「始める」 | `StartExperiment{design}` | |
| 「やめる」 | `CancelExperiment{experimentId}` | |
| 結果の「推定を採る」「採らない」 | `AdoptEstimate{experimentId}` / `DiscardEstimate{experimentId}` | 仮説の図を更新する（B08.1） |
| 「過去の記録を調べる」 | `AnalyzeHistory{metric, causes}` | 観測できる原因を最大6つ。結果の横に、入れていない原因と混ざって外れうる注意を出す（B08.4） |

(c) 表示：実験が無ければ「実験はまだありません」。進行中は「あと n 日」だけを出し、結果を出さない。終わりは朝の机に知らせが出る。採否の後は「採りました」「採りませんでした」。

(d) 段階：M2。

### 2.12 仮説の図 `###beliefs`

点と線の図にはしない。効果の行の表にする（B12.1）。

(a) 一覧 `BeliefsModel`（`ui/ui_beliefs_model.h`）

```cpp
enum class BeliefState { Works, NotWorks, Unknown };    // 効く／効かないと思う／分からない
struct BeliefRow {
    Id effectId;
    std::string label;                        // 「雨の日は客が減る」（effects.json の label）
    std::string cause, target;                // 原因の名前・結果の名前（事典へのリンク）
    std::string meanLabel, sdLabel;           // 見立て（易しい言葉で整形済み）
    std::string certaintyLabel;               // 確からしさ（幅で出す）
    BeliefState state=BeliefState::Unknown;
    int updates=0;                            // 更新の回数
    OpenTarget evidence;                      // 根拠の実験（window が空ならなし）
};
struct BeliefsModel { std::vector<BeliefRow> rows; std::string note; CommandReceipt last; };
```

(b) 操作と命令

| 操作 | 命令 | 備考 |
|---|---|---|
| 状態を切り替える | `SetBeliefState{effectId, state}` | 見込みから外す（B08.1） |
| 並べ替え・絞り込み（結果の種類ごと） | なし | UI の状態 |
| 根拠のリンク | なし | 実験の窓を開く |

(c) 表示：更新が0回の行は「まだ実験で確かめていません」。「分からない」の行があるときは、窓の上に「確かめていない原因があるため、見込みの幅が広くなっています」と出す。

(d) 段階：M2。見立ての数値を手で直せるかは U7 の U-13。

## U3 命令の一覧

### 3.1 形

- 画面からロジックへの命令は、次の構造体を1つの `std::variant` にまとめた `Command` で渡す。窓は命令を作って渡すだけで、検査をしない。
- 命令の構造体と、その中で使う列挙・構造体（`StaffRole`・`ExperimentDesign`・`WhatIfChange` など）は境界の頭ファイルに置く（U1.5）。`world/` が `ui/` を include しないためである。
- `CommandKind` は命令の種類を表す列挙（`Advance`・`SetPrice`・…。命令の構造体と1対1に対応。どの命令でもないことを表す `None` を持つ）。導きの「済みにする命令の種類」（U5）など、命令の中身を見ずに種類だけを比べるときに使う。
- 受け取りは `CommandReceipt`（U1.4）。`accepted` が false のとき、`error` と理由の文を返す。

```cpp
enum class CommandError { None, NotMorning, BadValue, TooSmall, TooLarge, NoRoom, NoMoney, Locked, Unknown };

struct Advance          { AdvanceMode mode; };
struct SetPrice         { Id productId; Yen yen; };
struct SetCategoryPrice { Id categoryId; int percent; };
struct SetMarkdown      { Id targetId; int percent; };
struct SetShelved       { Id productId; bool on; };
struct PlaceOrder       { Id productId; int units; };
struct SetStaffing      { int band; StaffRole role; int count; };
struct SetBusinessHours { int openMinute; int closeMinute; };
struct SetFlyer         { int weekStartDay; std::vector<Id> productIds; std::vector<Yen> salePrices; std::vector<Id> districts; };
struct StartExperiment  { ExperimentDesign design; };
struct CancelExperiment { Id experimentId; };
struct AdoptEstimate    { Id experimentId; };
struct DiscardEstimate  { Id experimentId; };
struct AnalyzeHistory   { WhyMetric metric; std::vector<std::string> causes; };
struct SetBeliefState   { Id effectId; BeliefState state; };
struct RunWhatIf        { std::vector<WhatIfChange> changes; int horizonDays; };
```

### 3.2 規則

- 命令は朝の区間でだけ受け付ける。朝でなければ `NotMorning`（「営業が始まると変更できません」）。
- 検査はロジックが行う。窓は同じ条件で前もってボタンを押せなくするが、それは見た目だけ（ロジックの検査を前提にしない）。
- 窓は検査の結果を見て状態を直さない。現在の値は次のフレームで一覧から読み直す。
- 通らなかった命令は何も変えない（一部だけ適用することがない。`SetFlyer` は全体を1つの命令として検査する）。

### 3.3 表

| 命令 | 欄 | どの窓から | 検査（不正な値の扱い） |
|---|---|---|---|
| `Advance` | `mode`：1日・週末まで・次の知らせまで | 朝の机（U7 の U-15） | 朝に限る。ゲームが終わっていれば `Locked` |
| `SetPrice` | 商品の ID・円 | 商品と値札 | 朝に限る。1 円以上・上限以下（0・負は `BadValue`、上限超は `TooLarge`）。品揃えに無い商品は `Unknown` |
| `SetCategoryPrice` | カテゴリの ID・基準の値段の何% | 商品と値札 | 朝に限る。範囲内（U7 の U-05）。範囲外は `BadValue` |
| `SetMarkdown` | 売り場・カテゴリ・商品の ID・率（%） | 商品と値札 | 朝に限る。0〜90（世界モデル §5.4）。範囲外は `BadValue` |
| `SetShelved` | 商品の ID・置く／外す | 商品と値札 | 朝に限る。置くとき売り場の枠に空きが無ければ `NoRoom`。外すのはいつでも可 |
| `PlaceOrder` | 商品の ID・数 | 発注 | 朝に限る。0・負は `BadValue`。最小の発注未満は `TooSmall`。資金が足りなければ `NoMoney`（出費の時点は B09） |
| `SetStaffing` | 時間帯・役・人数 | 人の配置 | 朝に限る。負は `BadValue`。従業員の数を超えれば `TooLarge`。0 は可（B15 の「レジ 0 人」） |
| `SetBusinessHours` | 開店・閉店の時刻（分） | 人の配置（U7 の U-06） | 朝に限る。開店が閉店以前なら `BadValue`。刻みは 15 分 |
| `SetFlyer` | 週の始まりの日・特売の品と値段の一覧・地区の一覧 | チラシ | 朝に限る。品数の上限（`TooLarge`）。値段は1円以上。地区は1つ以上（`BadValue`）。出した後は `Locked`。資金が足りなければ `NoMoney` |
| `RunWhatIf` | 変更の一覧・日数 | もし〜なら | 状態を変えないので朝に限らない。変更は各命令と同じ検査 |
| `StartExperiment` | 施策・対象・群の分け方・日数・くじ | 実験 | 朝に限る。日数の下限（U7 の U-05）。対象が無ければ `Unknown` |
| `CancelExperiment` | 実験の ID | 実験 | 進行中のものだけ。それ以外は `Locked` |
| `AdoptEstimate`・`DiscardEstimate` | 実験の ID | 実験 | 終わっていて、まだ採否していないものだけ。それ以外は `Locked` |
| `AnalyzeHistory` | 対象・原因の一覧（最大6つ） | 実験 | 原因は観測できるものだけ（`observable: false` は `Unknown`）。日数が足りなければ理由を返す |
| `SetBeliefState` | 効果の ID・状態 | 仮説の図 | 効果の表にある行だけ（`Unknown`）。朝に限るかは U7 の U-23 |

- 上限・下限の数値（値札の上限・率の範囲・チラシの品数・実験の日数）は調整値で、この文書では決めない（U7 の U-05）。一覧は `maxPriceYen`・`maxItems` のように上限を欄として持つので、窓に数値を書かない。
- 「週末まで」を日曜の朝に押したときに1日進めるか7日進めるかは、`docs/detail-world-model.md` による。

## U4 売り場図（基本設計 B12.2）

### 4.1 格子（`assets/store-layout.json`）

- 1マス＝1m。格子の大きさ（`gridW`・`gridH`）と、棚・レジ・入口の位置（マス単位の長方形）で書く。
- 通路は「棚・レジに当たらないマス」。格子の外側は壁（描かない）。客の点は通路にだけ置く。
- 書式（仮。U7 の U-12）：

```json
{ "gridW": 30, "gridH": 20,
  "shelves":   [ { "id": "shelf/dairy/1", "department": "dept/dairy", "x": 2,  "y": 2,  "w": 8, "h": 1 } ],
  "registers": [ { "id": "reg/1", "x": 12, "y": 17, "w": 1, "h": 1 } ],
  "entrance":  { "x": 15, "y": 19, "w": 3, "h": 1 } }
```

- 読み込みの検査（B13。試験 E に登録）：長方形が格子の中にある。棚・レジ・入口どうしが重ならない。入口は1つで格子の端に接する。棚の売り場の ID がオントロジーにある。入口から全ての棚とレジに通路で届く。
- 格子の大きさと店の型は `assets/store.json` による（B13）。M1 は1つの型だけ。

### 4.2 描き方（`floor_view.cpp`）

- DirectXTK の `SpriteBatch` で描く（要件 §7.2）。窓の内容の大きさの描き先（オフスクリーンのテクスチャー）を1つ持ち、そこに描いてから `ImGui::Image` で貼る（U7 の U-11 の案A）。こうすると売り場図は普通の ImGui の窓になり、他の窓の下に重なって隠れる。
- 一覧が変わったとき（見ている日・時間帯・格子）だけ描き直す。それ以外のフレームは貼るだけ。
- 描く順は固定：①床（通路）②棚 ③レジ ④入口 ⑤レジの列 ⑥客の点。
- 絵は置かない。白い1×1 の画像をコードで1つ作り、色を付けて伸ばして描く（素材を取らない）。矩形はマス単位で描く。M5 で絵に差し替える（B16b）。
- 点・棚・レジの位置は、格子の座標（マス単位）から描く先のピクセルに一括で換算する。縦横の倍率は同じ（格子が縦長・横長に歪まないように、余白を窓の側に残す）。

### 4.3 色の決まり

| もの | 色 | 決め方 |
|---|---|---|
| 床・通路 | 薄い灰 | |
| 棚 | 灰青 | |
| 欠品の棚 | 赤 | その売り場の商品のうち、見ている日に欠品の記録があるものが1つでもある（観測） |
| 廃棄の多い棚 | 茶 | その売り場の廃棄がしきい値を超える（U7 の U-04） |
| レジ | 青 | |
| 入口 | 緑 | |
| レジの列 | 小さい点（青） | 点の数は `FloorRegister::queue` |
| 客の点 | 濃い灰の小さい点 | 数は来店数から（4.4） |

- 欠品と廃棄の両方に当たる棚は赤を優先する。
- 色だけに頼らない：マウスを乗せた棚・レジ・入口の詳細（売り場の名前・欠品・廃棄・来店数）をツールチップに出し、窓の下に凡例（`FloorModel::legend`）を出す。
- 色の値は `ui_style` のパレットに名前で足す（g4exlike から写したものを流用）。数値は PNG を見て決める。赤と茶は並べて見分けがつくようにする。

### 4.4 客の点

- 点の数：`min(来店数, 300)`。来店数はその時間帯の観測（B07。正確）。300 を超える分は間引く（1点が複数人を表す。何人かは凡例に出す）。
- 位置：鍵つきの1回引き `draw(seed, "ui_floor", key, i)`（B04.3）で決める。`key` は見ている日と時間帯から作り、`i` は点の番号。点ごとに、通路のマスを1つ選び、そのマスの中の位置を決める。引きは点の番号ごとに独立なので、引く順に依らない。
- 同じ日・同じ時間帯・同じ種なら、常に同じ点の並びになる。保存には入れない（見れば作り直せる）。
- 点は一覧の関数 `uiFloorDots(layout, visitors, seed, key)`（`ui/ui_floor_model.cpp`）で作り、`FloorModel::dots` に入れる。`floor_view.cpp` は点を描くだけ。
- ロジックは点を読まない。点の構造体は `ui/` の外に出さない（U1.5 の境界の頭ファイルに入れない）。
- 分布は通路のマス一律（売り場ごとの人気で重みを付けない。重みには隠れた係数が要るため）。点を動かすかは U7 の U-24。

### 4.5 押したときの動き

- マウスの位置を画像の中の格子の座標に換算して、どの棚・レジ・入口の上かを調べる（換算は窓が持つ関数）。
- 棚を押す：商品と値札の窓を開き、その売り場に絞る（`OpenTarget{"products", -1, departmentId, ""}`）。
- レジを押す：人の配置の窓を開く。
- 入口を押す：何もしない（来店数は窓の下に出す）。
- 窓の上に時間帯の切り替え（午前・午後・夕方）と「見ている日」を出す。

### 4.6 60fps の目標（要件 §10）

- 毎フレームの仕事は `ImGui::Image` 1つ（頂点4つ）と、窓の上の小さな部品だけ。
- 描き直しは一覧が変わったときだけ。1回の描き直しは、白い画像1つにまとめたスプライト（マスの数＋点 300 以下＋レジの列）で、1回の描画にまとまる。
- 時間は Actions の WARP では測らない（ソフトウェアの描画なので当てにならない）。`floor-busy` の場面では点の数とスプライトの数の上限を検査する（U6）。60fps そのものは実機で司令塔が確かめる。

## U5 導き（M1）

要件 F18（最初の20分で1日を一巡できる）の M1 の分。朝の机に「今日の手順」の札を出す（M1-8b）。導きのシナリオ（M2）はここでは決めない。

### 5.1 札の形

```cpp
struct GuidanceCard {
    int step=0;                          // 1 から順に
    std::string title, body;             // 「発注を決める」「届いた荷と売れ行きを見て、足りない品を発注します」
    std::vector<OpenTarget> open;        // 「開く」ボタン
    bool done=false;                     // 済みの印
    std::string doneLabel;               // 「決まりました」「このままでよいことにしました」
};
// 導きの進み（UI の状態）。札の数と同じ長さ。doneWhen は札ごとに「済みにする命令の種類」（None なら命令では済まない）。
struct GuidanceProgress { std::vector<bool> acknowledged; std::vector<CommandKind> doneWhen; };
```

- 札は1日目の朝にだけ出す（シナリオが `guidance` を持つとき。`assets/scenarios.json`）。2日目以降は出さない。
- 札の文と順番、および「済みにする命令の種類」はシナリオのデータに置く（コードに書かない）。`CommandKind` は命令の種類を表す列挙で、境界の頭ファイルに置く。
- 手順（案。5つ）：

| 手順 | 札の題 | 「済み」になるとき | 開く窓 |
|---|---|---|---|
| 1 | 今日の知らせを見る | 知らせをすべて開いた、または「見た」を押した | なし（机の上） |
| 2 | 発注を決める | 発注の命令が1つ通った、または「今日は発注しない」を押した | 発注 |
| 3 | 値札を決める | 値札の命令が1つ通った、または「今日はこのままでよい」を押した | 商品と値札 |
| 4 | 人の配置を決める | 配置の命令が1つ通った、または「今日はこのままでよい」を押した | 人の配置 |
| 5 | 1日進める | 日が進んだ（2日目の朝になった） | なし（机の「1日進める」） |

- チラシは1日目には入れない（最初の週はシナリオの初期状態で決まっている。U7 の U-09）。

### 5.2 進み方

- いちばん上の「済み」でない札を強調して見せる。済みの札は印を付けて薄くする。
- 「済み」は、その手順の窓から出した命令が通ったとき（`CommandReceipt::accepted`）か、札の「今日はこのままでよい」を押したときに付く。
- 判定は一覧の関数 `uiGuidanceNote(GuidanceProgress&, const CommandReceipt&, const Command&)`（`ui/ui_desk_model.cpp`）で行う。窓は呼ぶだけ。試験できる（命令が通ったら対応する手札が済みになる。通らなければ済みにならない。違う手順の命令では済みにならない）。
- 全部の札が済むか、「導きを閉じる」を押すと札を畳む（UI の状態）。
- 導きは強制しない。どの手順も飛ばして「1日進める」を押せる。
- 導きの進みを保存に入れるかは U7 の U-09（案：入れない。1日目の朝に保存して再開すると札は戻るが、遊びに支障はない）。
- m1-guide の実装：U-09 の決定（入れる）に従い、進み（札ごとの済みと閉じた印）は sim が持って保存に入れる（保存の版 9）。済みの判定は sim の命令の中で行う（`uiGuidanceNote` は置かない。命令が通ったところで印を付けるので、窓は呼ぶだけ）。札の文・開く窓・済みにする命令の種類は `assets/scenarios.json` の `guidance`。机には済みでない一番上の札だけ本文とボタン（「開く」「見た」か「今日はこのままでよい」）を出し、済みの札は薄く「（済み）」を付ける。日が進めば済む札（`doneWhen` が `advance`）のボタンは「1日進める」で、押すと日を進める（m1-sweep B18）。

## U6 確かめの場面（`--capture-ui`。基本設計 B12.3）

### 6.1 共通の作り

- 起動：`super.exe --capture-ui <場面> --out <フォルダー> --dump-ui-tree`（`scripts/run-preview.ps1 -Name <場面>` が呼ぶ。WARP で 1920×1080）。
- 成果物：`<場面>.png` と `<場面>.ui.json`（窓の一覧。g4exlike `uiTreeJson` の形：窓の ID・題・位置・開閉・表の行数・項目の一覧）。
- 窓は画面に表示しない。入力は台本で決め、フレームごとに固定する（g4exlike `capture_ui.h` と同じ）。時間で変わる見た目（点の動き）は、場面では固定の時刻で描く。
- 場面の一覧は `capture_ui` の `captureSceneNames()` と `run-preview.ps1` の `$scenes` の2か所に置く。そろっていない名前は `run-preview.ps1` が拒む（g4exlike と同じ）。
- モックの場面（`title`・`desk-day1`・`floor-busy`・`books-month`・`why-rain-promo`・`experiment-result`）は、一覧の構造体に直接値を入れて描く。ロジックを回さない。`game-month` だけ本物のロジックを回す。
- 場面ごとの「期待する表」（開く窓・行の数）は、その場面の定義のそばに書く。

### 6.2 共通の検査

`platform/ui_layout_check` の `checkUiLayout` に窓の一覧を渡す。g4exlike と同じ規則：

| 規則 | 見つけるもの |
|---|---|
| `EmptySize` | 大きさが 0 以下の窓 |
| `OutsideScreen` | 画面から出ている窓 |
| `TitleBarOffScreen` | 題の帯が画面の外にある窓 |
| `CoversProtected` | 保護する領域（朝の机・画面の上の帯）を隠している窓 |
| `TextOverflow` | 入る幅を超えた文字（ボタン・表の見出し） |
| `DuplicateId` | 同じ ID の窓が2つ以上 |

Super で足す規則（g4exlike に無い。写した後に足し、`docs/g4exlike-reuse.md` に書く）：

| 規則 | 見つけるもの |
|---|---|
| `OverlapsWindow` | 開いている窓どうしの重なり（面積が正）。売り場図の上に開く窓は除く（下地のため） |
| `InternalIdShown` | 描かれた文字が内部の ID の形（`product/`・`dept/`・`cat/`・`seg/`・`district/`・`comp/`・`supplier/`・`staff/`・`action/`・`event/`・`exp/` で始まる）。要件 §7.3 |
| `ForbiddenWord` | 描かれた文字に、画面に出さない語の一覧（データ）に当たるものがある（案。語の一覧は U7 の U-25） |

- 行の数は `.ui.json` の `tableRows` と、一覧のサイズ（例：`DeskModel::guidance.size()`）を比べる。
- 検査そのものが失敗を出せることを確かめるために、g4exlike と同じ2つの場面（`selftest-overflow`・`selftest-fail`。どちらも終了コード 12 になるはず）を M0 から入れる。

### 6.3 場面

| 場面 | 何日目・どんな状態を作るか | 開く窓 | 場面の中の検査 | 段階 |
|---|---|---|---|---|
| `title` | 題名の画面。保存が無い状態 | 題名だけ | 文字のはみ出し無し。「はじめる」は押せる。「続きから」は押せない（保存が無い） | M0 |
| `desk-day1` | 1日目（4月1日・月）の朝。知らせ3件（開店・導き・天気）、届いた荷＝初仕入れ、今日の予報、今日決めること3件、導きの札5枚。昨日の行は無し | 朝の机・売り場図 | 窓の数2。重なり無し。はみ出し無し。知らせの行3以上。届いた荷の行＝モックの件数。導きの札の行＝5。昨日の行なし。進めるボタン3つとも押せる | M1 |
| `floor-busy` | 月の中ごろ（14日目）の朝。売り場図は前日の夕方を見る。来店数650、欠品の売り場2、廃棄の多い売り場1、レジ3つ（列4・2・0） | 売り場図・朝の机 | 点の数＝300（来店数が300を超える）。点はすべて通路の中。赤の棚2以上、茶の棚1以上。スプライトの数が上限以下（マスの数＋300＋列の点）。窓の数2。重なり無し | M1 |
| `books-month` | 30日目（月末）の朝。帳簿に30日分のモック。月の損益のタブを開く | 日報と帳簿・売り場図・朝の机 | 窓の数3。重なり無し。はみ出し無し。月の損益の表の行数＝科目の数。目標の行＝3。推移の系列に NaN が無い | M1 |
| `why-rain-promo` | 8日目以降。雨の日に特売を打った週の後。「なぜ？」は売上の前週比。雨と特売の行と、大きな「その他」 | なぜ？・売り場図・朝の机 | 窓の数3。重なり無し（なぜ？の窓は朝の机を隠さない）。はみ出し無し。表の行2以上（雨・特売）と「その他」。「その他」が0より大きい。注記の文がある。行のリンクが押せる | M2 |
| `experiment-result` | 実験が1つ終わった朝（晴れの日と雨の日に分けた特売、14日間）。差・幅・見込みあり。注意の文1つ | 実験・売り場図・朝の机 | 窓の数3。重なり無し（実験の窓は朝の机を隠さない）。はみ出し無し。差・幅・見込みの3欄とも空でない。「採る」「採らない」が押せる。実験の一覧の行＝1 | M2 |
| `game-month` | 本物のロジック。新しいゲーム（種は固定）から、既定の方針で30日進めて月の損益まで | 日報と帳簿（月の損益）・売り場図・朝の机 | 窓の数3。重なり無し。はみ出し無し。落ちない・止まらない・負の在庫が無い・負の資金が無い。日数＝30。月の損益の表がある。目標の行＝3 | M1 |

- モックの値（知らせの文・来店数・科目の数）は場面の定義に置き、データの JSON は使わない（データが変わっても場面の検査が動かないようにする）。`store-layout.json` だけ本物を読む（`floor-busy`）。
- `game-month` の方針（どの命令で30日進めるか）と、ヘッドレス（`--headless --days 30 --seed S`）の結果と比べるかは、U7 の U-14。

### 6.4 終了コード

| 終了コード | 意味 |
|---|---|
| 0 | 場面の検査が全部合格 |
| 12 | 検査が1つでも失敗（PNG は書けるときは書く）。標準出力に `CHECK FAILED <規則> <窓の ID> <詳細>` の行を出す |
| 2 | 場面の名前を知らない |

- `run-preview.ps1` の終了コードは同じ（0 合格・12 失敗。AGENTS.md §2）。
- PNG の目視は司令塔が行う（CLAUDE.md）。検査に通っても、PNG を見るまでは UI の完成条件を完了にしない。

## U7 未決事項

決めきれないこと。本文で「仮」と書いたものは、ここに対応する行がある。案が複数あるものは並べて書いた（どれにするかは司令塔が決める）。

| ID | 決めること | 案 | 関係 |
|---|---|---|---|
| U-01 | 境界の頭ファイル（店の見える状態・命令・`CommandError`）をどこに置くか。B14 のままでは在庫と店の運営は `world/` にあり、`ui/` が値札・在庫を読めない | 案A：`core/` に型だけの頭ファイルを置く（B14 の `core/` の説明に「画面との境界の型」を足す）。案B：見える状態と命令を置く新しいフォルダーを作り、`world/` がそれを読み書きする。案C：`platform/app_main` が仲介し、`ui/` は `app` から渡された構造体だけを見る（境界の型は `platform/` に置く） | B01・B14・`docs/detail-world-model.md` |
| U-02 | 閉店で止まって日報を見せるか。B01.2 は「閉店の日報」を流れに書き、B02.2 は「1日進める→次の朝」 | 案A：止まらない（B02.2 に従う）。朝の机に昨日の要約を出し、日報と帳簿の窓で詳しく見る。案B：閉店で1回止めて日報の窓を開く（命令は朝だけ受け付けるので、閉店では「次の朝へ」だけ押せる） | B01.2・B02.2 |
| U-03 | 売り場図のレジの列の長さの出どころ。B07 の観測に「レジに並んだ人数」が無い（待ちは苦情とアンケートにだけ現れる） | 案A：B07 に「レジに並んだ人数（時間帯ごと）」を観測として足す（店長には見えている量なので壁に触れない）。案B：列は見せず、レジの色だけで混みを表す。案C：来店数とレジの人数から見た目だけの長さを出す（本当の待ちとは違う値を見せることになる） | B07・B12.2 |
| U-04 | 「廃棄の多い棚」のしきい値と、廃棄の売り場ごとの内訳があるか | 案：廃棄率（廃棄した数 ÷（売れた数 ＋ 廃棄した数））がしきい値（調整値）を超えたら茶にする。内訳は帳簿か見える状態から出す | B09・B12.2 |
| U-05 | 上限・下限の数値：値札の上限、カテゴリの%の範囲、チラシの品数と締め切り・実験の最小日数・同時に走らせる実験の数 | 調整値。`docs/detail-world-model.md` とデータで決める。一覧は上限を欄として持つので、窓に数値を書かない | B06・B08.4 |
| U-06 | 営業の時間（開店・閉店）をどの窓で決めるか。B12.1 の窓の中身に無い | 案A：人の配置（人件費に関わるため）。案B：朝の机。案C：「店の運営」の窓を別に作る（窓が13個になる） | B06・B12.1 |
| U-07 | 要件 §7.1 の「知らせ」の窓。B12.1 には無い（朝の机に統合されている） | 案：窓にはしない（B12.1 に従う）。要件 §7.1 を直す | 要件 §7.1・B12.1 |
| U-08 | 観測の購入（アンケート・競合のチラシ）と聞き込みを、どの窓で頼むか。B12.1 に無い | 案A：朝の机の「今日決めること」。案B：「なぜ？」の窓に「調べる」の欄。案C：「調べる」の窓を別に作る | B07・B12.1 |
| U-09 | 導き：進みを保存に入れるか。手順の文の置き場所。チラシの手順を入れるか | 案：保存に入れない（UI の状態）。文と「済みにする命令の種類」は `scenarios.json`。チラシは1日目に入れない | B11・B13・F18 |
| U-10 | 借入（立て直しの手）をどの窓で出すか、M1 で作るか | 案：日報と帳簿の「目標」のタブに、資金の警告と一緒に出す。段階は F17（M1）に合わせる | B09・F17 |
| U-11 | 売り場図の描き方 | 案A：オフスクリーンに SpriteBatch で描いて `ImGui::Image` で貼る（窓の1つになり、他の窓の下に隠れる）。案B：バックバッファーに直接描く（ImGui の窓の背後。窓として動かせない）。案C：ImGui の描画リストだけで描く（SpriteBatch を使わない。要件 §7.2 に反する） | 要件 §7.2・B12.2 |
| U-12 | 格子の書式 | 案A：長方形の一覧（通路は暗黙）。案B：文字の並びで格子を書く（`#` は壁、`.` は通路、英字は棚）。案B は人の目で確かめやすいが、棚と売り場の対応を別に書く要がある | B13 |
| U-13 | 仮説の図で、見立ての数値（平均・幅）を手で直せるか。B08.1 は「効かないと思う」にできることだけを書く | 案：M2 では直せない（状態の切り替えと実験による更新だけ） | B08.1 |
| U-14 | `game-month` の方針と、ヘッドレスの結果との照合 | 案：`--policy` の既定の方針と同じ命令で進める。同じ種の `--headless --days 30` と日報の合計・資金が同じことを Actions で確かめる（試験 D に含めるかは司令塔） | B15・F20 |
| U-15 | 進めるボタン（1日・週末まで・次の知らせまで）の置き場所 | 案：朝の机に置く。机を閉じていても進めるように、メニューバーの「進める」にも同じ3つを置く（同じ命令・同じ `blocked`） | B02.2 |
| U-16 | 事典の用語の文をどこに置くか。B13 のファイル一覧に無い | 案：g4exlike の `guide_terms` の形で `assets/guide-terms.json`（語・読み・説明・関連の項目）を作り、B13 に足す | B12.1・B13・要件 §7.3 |
| U-17 | 題名の画面の中身（製品名は要件 D1 で未定） | 案：M0 は作業名「Super」と「はじめる」だけ。M5 で仕上げる（B16b）。名前はデータから出す | 要件 D1・B16b |
| U-18 | 発注の案の出し方（何日分を補充するか）と、出す場所 | 案：ロジックが出す（見える状態と POS だけから計算するので壁に触れない）。規則は `docs/detail-world-model.md` | B12.1 |
| U-19 | 見切りの対象：期限が近いロットだけか、売り場・商品の全部か | B06「閉店の前の値引き率（カテゴリごと。商品ごとに直せる）」。規則は `docs/detail-world-model.md`。一覧は率と対象の ID を渡すだけ | B06・B15 |
| U-20 | 客の点の分布 | 案：通路のマス一律（売り場ごとの重みは隠れた係数が要るので付けない） | B12.2 |
| U-21 | 「今日決めること」を出す規則の一覧 | 案（M1）：在庫が発注の点を下回る商品がある／今週のチラシが未決／月の目標に遅れがある／資金の警告がある。（M2）実験が終わった | B12.1 |
| U-22 | `ui/` が `ontology/` を include してよいか。B14 は `world/` だけを禁じる | 案：よい。ただし `ontology/` が真の網（隠れた係数）を持たないことを条件にする（`check_layers.py` に、`ontology/` が `world/` を include しない検査を足す） | B03.2・B14 |
| U-23 | 見立ての変更（`SetBeliefState`・推定の採否）を朝だけに限るか | 案：限る（「命令は朝の区間でだけ受け付ける」に合わせる。ゲームが止まるのは朝だけなので、実質の差は無い） | B08.1 |
| U-24 | 客の点を動かすか。B05・B12.2 は「動きは見た目だけ」と書く | 案A：動かさない（場面の PNG が常に同じ）。案B：点の基準位置を鍵つきの乱数で決め、その周りに小さな往復の動きを付ける（フレームの時刻だけに依存し、ロジックは読まない。場面では固定の時刻で描く） | B05・B12.2 |
| U-25 | 画面に出さない語の一覧（`ForbiddenWord`） | 案：事典の用語のデータと一緒に置く。要件 §7.3 の例（SCM・交絡）のほかに、係数・ロジット・効用を含めるか | 要件 §7.3 |
| U-26 | カテゴリの「基準の値段の何%」を変えたとき、商品ごとに直した値札を上書きするか | 規則は `docs/detail-world-model.md`。一覧は命令を渡すだけ。上書きするときは窓に「商品ごとの値札はやり直されます」と出す | B06 |
| U-27 | 既定の配置の数値（U1.3 の表） | 案：表の値から始め、場面の PNG を見て調整する。場面の検査（重なり・はみ出し）に通ることを条件にする | B12.1・要件 §7.3 |

## 更新履歴

- v0.1（2026-11-28）：下書き（GLM の作業員）。U1〜U7 を作った。司令塔の確認前。
- v0.2（2026-11-28）：司令塔が U0 で未決事項を決め、見切りの範囲を直した。
- v0.3（2026-11-29）：品揃えの実装（U2.3、m1-assort）。
- v0.5（2026-11-29）：発注の窓に仕入れ先の選び（m3-supply）。行の説明に選んだ仕入れ先・届く日数・最小の数・今日の原価・欠品中を出し、2つ目の仕入れ先がある商品は「仕入れ先を替える」で切り替える。場面 `supply-day61`。
- v0.4（2026-11-29）：競合の値段の窓 `###competitors`（m1-compprice）。朝の机の「競合の値段」で開き、発注・チラシと同じ場所（商品と値札の下）に出る。カテゴリを選ぶと、棚にある商品ごとに自店の値札と5店の値段を並べ、自店より安い値段を琥珀色にする。下に各店の方針を1行ずつ。場面 `competitors-day1`。
