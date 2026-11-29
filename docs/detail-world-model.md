# Super 詳細設計書：世界モデルと店の運営 v0.2

- 作成：2026-11-28。元：[基本設計](basic-design.md) B02・B04・B05・B06・B09・B10（M1 の分）。
- 対象：真の世界（`src/world/`）と、式だけを持つ層（`src/model/`）。観測と因果の道具は [detail-observation-belief.md](detail-observation-belief.md)、保存とデータの形は [detail-save-data.md](detail-save-data.md)。
- 数値はすべて仮の調整値。データ（`assets/*.json`）に置き、コードに書かない。

## 1 層と型

| 層 | 持つもの | 読んでよい層 |
|---|---|---|
| `model/` | 式だけの純粋な関数（効果の評価・来店・買い物・待ち・評判の動き）。係数は引数 `const Coefs&` で受ける。状態を持たない | `core/`・`ontology/` |
| `world/` | 本当の係数 `TrueParams`（隠す）、隠れた原因、`WorldState`（店・在庫・暦・評判）、1区間の進行 `advanceTick` | `model/`・`core/`・`ontology/`・`books/` |
| `observe/` | `ObsLog`（観測の記録） | `world/` の公開の見出し（`world/public.h`）と、作りの関数 `observe/record.cpp` だけが `world/state.h` |
| `sim/` | 進行のまとめ役（`advance`・区間の処理の順・命令の受付・知らせ）。`world/` の区間の処理を呼び、続けて観測の記録・実験の集計を呼ぶ | `world/`・`observe/`・`belief/`・`books/`（構成の詳細設計 §0 の UD-24） |
| `belief/` | 仮説の図・なぜ・もし・実験 | `model/`・`observe/`・`world/public.h` |

- `world/public.h` は、プレイヤーに見える店の状態 `VisibleStore`（在庫・値札・品揃え・人の配置・発注・チラシ・暦・資金・評判の**表示値**）と、効果の表の**構造**（ID・的・原因・形・`prior`・ラベル）だけを出す。隠れた効果（`observable: false`）の行は、聞き込みで明かされるまで出さない（観測と因果推論 §3）。世界の種も出さない（§3.5）。`TrueParams` と隠れた原因の値は `world/true_params.h` にあり、`world/` と `observe/` の作りの関数（`observe/record.cpp`）以外は include しない（`scripts/check_layers.py` で検める）。
- `Coefs` は「効果の ID → 係数」の表。`world/` は `TrueParams` から、`belief/` は見立てから作る。同じ `model/` の関数を通るので、式の食い違いが起きない。

## 2 時間と進行（B02）

### 2.1 暦

- `day` は 0 始まり。開始の日付はシナリオ（例：2027-04-01）。`tick = day*3 + phase`、`phase`：0 朝・1 営業・2 閉店。
- 営業の中の時間帯 `band`：0 午前・1 午後・2 夕方。既定の営業の時間 9:00〜21:00 のとき、午前 9〜12（3時間）・午後 12〜17（5時間）・夕方 17〜21（4時間）。開店・閉店の時刻を変えると、午前と夕方の長さが変わる（午後は固定）。時間帯の長さ `hours[band]` は 0 以上。長さ 0 の時間帯は来店 0。
- 曜日・祝日（`calendar.json` の実在の祝日の表）・給料日（25日。土日祝なら前の平日）・月・季節（`calendar.json` の月ごとの型）を `day` から決める。

### 2.2 進める操作

`sim::advance(Game&, AdvanceMode)`（`Game` は `WorldState`・`ObsLog`・`Beliefs`・帳簿をまとめたもの。`AdvanceMode` は `sim/public.h` に置く）：`OneDay`（次の朝まで）・`ToWeekEnd`（次の日曜の閉店の後の朝まで。日曜の朝に押したら、その日の閉店の後の朝まで＝1日）・`ToNextNotice`（止まる知らせが出た朝まで。最大 31 日で止める）。どれも内部では `advanceTick` を1回ずつ呼ぶ。止まる条件（基本設計 B02.2）は閉店の区間の終わりに判定し、成立したら次の朝で止める。

### 2.3 区間ごとの処理（固定の順）

| 区間 | 順 | 処理 | 関数 |
|---|---|---|---|
| 朝 | 1 | 届く日が今日の発注を、発注の番号の順に入荷（ロットを作る） | `receiveOrders` |
| | 2 | 期限の日 < 今日のロットを廃棄（廃棄の数と原価を記録） | `discardExpired` |
| | 3 | 今日の天気の確定、出来事の開始・終わり、隠れた原因の今日の値 | `resolveDay` |
| | — | **ここで止まり、プレイヤーが朝の机で決める**（命令は止まっている間だけ受け付け、検査して予約する） | — |
| | 4 | 進める操作の始めに、予約された値札・チラシ・品揃え・人の配置・営業の時間を適用し、届く日数 0 の発注（惣菜）を入荷する。机での決定は今日の営業に効く | `applyPlans` |
| 営業 | 1〜3 | 時間帯 0・1・2 の順に：レジの人数の確定（0 人ならその時間帯は買い物をしない。§5.3）→ 来店（§4.1）→ 買い物と在庫の減り（§4.2〜4.5、カテゴリの ID の順、その中の商品の ID の順）→ レジの待ち（§5.3） | `runBand` |
| 閉店 | 1 | 見切り（§5.4） | `runMarkdown` |
| | 2 | 評判と遅れて効く量の更新（§4.6） | `updateLagged` |
| | 3 | 観測の記録（`sim/` が `observe/record` を呼ぶ。`world/` は呼ばない） | `observe::record` |
| | 4 | 帳簿（§6） | `postBooks` |
| | 5 | 実験の日の集計（`sim/` が `belief/` を呼ぶ。観測から集計する） | `belief::tallyExperiments` |
| | 6 | 止まる条件・知らせ（`sim/` の知らせの台帳） | `sim::raiseNotices` |
| | 7 | 自動保存（呼び出し側。`world/` の外） | — |

## 3 効果の表（B04）

### 3.1 的（M1 は6つ）

| 的 | 添字 | 形 | 基準の値の置き場 |
|---|---|---|---|
| `visit_rate` | 客層 s・地区 d・時間帯 b | 対数（exp で掛け算） | `town.json` の `baseVisit[s][b]`（1世帯の1時間あたりの来店の見込み） |
| `store_attraction` | 客層 s・店 k（自店と競合） | 足し算（ロジットの効用） | `town.json` の店ごとの `baseAttraction` |
| `category_rate` | 客層 s・カテゴリ c | 対数 | `town.json` の `baseCategory[s][c]`（来た客がそのカテゴリを買う見込み） |
| `utility` | 客層 s・商品 p | 足し算（ロジット） | `products.json` の `baseUtility`（客層ごとの好みは `prefers` の関係の強さ） |
| `wait_tolerance` | 客層 s | 対数 | `town.json` の `baseWaitTolerance[s]`（分） |
| `reputation_delta` | 店 | 足し算 | 0 |

競合との取り合いを `visit_rate` から分けて `store_attraction` を足した（基本設計 v0.4 に反映済み）。

### 3.2 効果の行の形

```json
{ "id": "eff_rain_visit",
  "target": "visit_rate",
  "scope": {"seg": ["*"], "band": ["*"]},
  "source": "weather.rain",
  "form": "linear",
  "params": {},
  "prior": {"mean": -0.15, "sd": 0.08},
  "observable": true,
  "label": "雨の日は客が減る" }
```

| 形 | 値（`x` は原因の値、`β` は係数） | `params` |
|---|---|---|
| `linear` | `β·x` | — |
| `log` | `β·ln(max(x, 1e-6)/ref)` | `ref`（既定 1） |
| `saturate` | `β·(1 − exp(−x/scale))` | `scale` > 0 |
| `threshold` | `x ≥ line ? β : 0` | `line` |
| `lag` | `β·x(day − lagDays)`（まだ無い日は `x` の基準の値） | `lagDays` 1〜28 |
| `interaction` | `β·x·x2` | `source2` |

- 的の値 = 基準 + Σ（その的の、`scope` に当たる効果の値）。足す順は効果の ID の辞書順（決定性）。ほかの和（客層・地区・店・商品・時間帯）も、すべて ID の昇順で足す。
- `scope` の `"*"` は全部。同じ的・同じ原因・重なる `scope` の効果が2つあるのは、データの誤り（読み込みで拒む。試験 E）。

### 3.3 原因の名前（M1）

| 名前 | 値 | 見える |
|---|---|---|
| `weather.rain` | 雨なら 1、でなければ 0 | 〇 |
| `weather.temp` | 最高気温（℃）− 20 | 〇 |
| `cal.weekend` | 土日祝 1 | 〇 |
| `cal.payday` | 給料日とその翌日 1 | 〇 |
| `cal.month_season[c]` | カテゴリの季節の型の今月の値（`calendar.json`。m3-season の実装は `seasons.json` の `monthSeason`、年の平均が 0 の対数の差、仮の値） | 〇 |
| `cal.event_visit`・`cal.event_cat[c]` | その日の年の行事（`seasons.json` の `events`。正月・節分・ひな祭り・花見・こどもの日・土用の丑・お盆・敬老の日・ハロウィン・クリスマス・年末）の来店とカテゴリの値の和。効果 `eff_event_visit`・`eff_event_cat`（どちらも事前 1.0・0.3）。m3-season | 〇 |
| `price.ratio[p]` | 自店の値札 ÷ 基準の値段 | 〇 |
| `price.image` | 自店の主な商品（`products.json` の `keyItem`）の値段の比の平均 | 〇 |
| `comp.price_index[k]` | 競合の値段の指数（M1 は `competitors` の固定の値） | チラシを取った週だけ〇 |
| `comp.price_move[k]` | ln（競合の今の値段の指数 ÷ 初めの指数）。m3-compete で上の行の代わりに入れた。段A ではいつも 0 | 〇（M3 の計画 `tasks/m3/plan.md` の案ア） |
| `flyer.reach[d]` | その週のチラシを配った地区 1 | 〇 |
| `flyer.item[p]` | その週の特売の品 1 | 〇 |
| `promo.partner[p]` | `bought_with` の相手が特売なら 1 | 〇（関係は見えるが強さは隠す） |
| `stock.out_prev[p]` | 前の日に欠品した時間帯の数 ÷ 3 | 〇 |
| `stock.freshness[p]` | 棚の主なロットの（今日 − 入荷の日）÷ 期限の日数 | 〇 |
| `shelf.gap[c]` | 品出しの足りなさ（§5.2）0〜1 | 〇 |
| `wait.minutes[b]` | 前の日の同じ時間帯の平均の待ち（分） | 〇 |
| `store.hours[b]` | その日の時間帯の長さ（時間。営業の時間から。来店の式はこれを読む。m1-staff） | 〇 |
| `store.registers[b]` | その日の時間帯のレジの人数（m1-staff） | 〇 |
| `wait.over_rate` | その日に待ちすぎた客（レジ 0 人の時間帯の客を含む）÷ 来た客（m1-staff。同じ日の評判の動きに効く） | 〇 |
| `rep.level` | 評判 ÷ 1000 | 〇（表示は5段階） |
| `rep.gap` | 0.5 − 評判 ÷ 1000（町の並みとの差。m1-staff） | 〇（表示の5段階から作る） |
| `hidden.*` | 隠れた原因（出来事の表で決まる） | ✕ |

### 3.4 隠れた係数と隠れた原因

- 本当の係数：`β_true(e) = prior.mean + prior.sd × z`、`z = normalFromUniform(draw(seed, "coef", e.id, 0), draw(seed, "coef2", e.id, 0))`（ボックス＝ミュラー。`|z| ≤ 3` に切る）。読み込みのときに1回作り、保存しない。
- 隠れた原因（M2 の実装、`tasks/m2`）：工事は全地区に効く `hidden.construction`（設計の `[east]` から変えた）。確率の出来事は、開始が重なったら後の開始の品を採る（`src/world/hidden.h`）。品のくじは鍵 `hidden2`。以下は元の設計：`events.json` の `hidden` の行（例：`{"id":"hid_construction_east","source":"hidden.construction[east]","from":40,"to":70,"value":1}`、`{"id":"hid_tv_natto","source":"hidden.tv[u_xxx]","chance":0.01,"duration":3}`）。`chance` の行は、日ごとに `draw(seed, "hidden", id, day) < chance` で始まる（始まった日から `duration` 日続く。続いている間は新しく始まらない）。どの日の値も、その日までの `draw` から作り直せる（保存しない）。

### 3.5 決定的な乱数

- `std::uint32_t draw(std::uint64_t seed, std::string_view purpose, std::string_view key, int day)`：FNV-1a 64（g4exlike `fnv1a64`）で `seed`・`purpose`・`key`・`day` の順のバイト列を混ぜ、splitmix64 で仕上げた上位32ビット。一様の値 `u = (draw + 0.5) / 2^32`。
- 売れた数・来店の人数（整数）：`poissonDraw(λ, seed, purpose, key, day)`。λ < 30 は逆関数法（`u` を1つ）、λ ≥ 30 は正規近似（`u` を2つ、`key` に `"#2"` を足す）で、`max(0, round(λ + √λ·z))`。
- 世界の種 `seed` を持つのは `world/` と `sim/` だけ。`belief/`・`ui/` には `deriveSeed(seed, "belief")`（`draw` を2回使って64ビットを作る）だけを渡す。本当の係数の引き `("coef", …)` を `belief/` で作り直せないようにするため（情報の壁）。
- 鍵の表（同じ鍵を2回使わない。試験 D で、同じ日の (purpose, key) の重なりを数える）：

| purpose | key | day | 個数 | 使う所 |
|---|---|---|---|---|
| `coef`・`coef2` | 効果の ID | 0 | 各1 | 本当の係数（§3.4） |
| `hidden` | 隠れた出来事の ID | 日 | 1 | 隠れた出来事の始まり（§3.4） |
| `weather`・`weather2` | 地点の ID | 日 | 各1 | 雨・最高気温（`calendar.json` の平年から） |
| `visit`（`#2` つき） | `<s>/<d>/<b>` | 日 | 1〜2 | 来店（§4.1） |
| `sale`（`#2` つき） | `<s>/<p>/<b>` | 日 | 1〜2 | 売れ（§4.4） |
| `sale2`（`#2` つき） | `<p>/<b>` | 日 | 1〜2 | 取りこぼしの配り直し（§4.4） |
| `markdown`（`#2` つき） | `<p>` | 日 | 1〜2 | 見切り（§5.4） |
| `complaint`（`#2` つき） | `<s>/<kind>` | 日 | 1〜2 | 苦情（観測と因果推論 §2.2） |
| `forecast`・`forecast2` | `rain`・`temp` | 日 | 各1 | 予報（同） |
| `survey` | `<s>/<item>` | 週 | 1 | アンケートの揺れ（同） |
| `hint` | `""` と `<候補の番号>` | 日 | 2 | 聞き込み（同） |
| `exp` | `<実験 ID>/<単位>`（単位は日なら `d`、地区なら地区の ID） | 日（地区なら 0） | 1 | くじ（同 §6.1） |
| `whatif`・`whatif2` | `<効果の ID>/<k>` | 0 | 各1 | もし〜なら（同 §5。`belief/` の種で引く） |
| `policy` | 命令の種類 | 日 | 1 | ヘッドレスの `random` の方針 |
| `belief` | `""` | 0 | 2 | `deriveSeed` |

## 4 客と需要（B05）

### 4.1 来店

```
V[s,d,b] = poissonDraw( H[s,d] × exp(visit_rate[s,d,b]) × hours[b] × share[s,d] )
share[s,d] = exp(A_self[s]) / ( exp(A_self[s]) + Σ_k near(k,d) × exp(A_k[s]) + exp(A_out) )
A_k[s]     = store_attraction[s,k] − distCoef[s] × dist(k,d)
```

- `H[s,d]`：地区 d の客層 s の世帯数（`town.json`。M1-9 で国勢調査から調律）。m3-town の実装：`town.json` の `changes`（決まった日の世帯の増減）の、その日までの和を原因 `town.homes[s@d]` にし、`H[s,d]` に足す（0 未満にはしない）。
- `A_out`：どの店にも来ない（家で済ませる）効用。`town.json` の定数。
- 競合の `store_attraction` は M1 では `baseAttraction` + 値段の指数の効果だけ（AI は M3）。
- m3-compete の実装（上の式から変えた所）：`exp(A_k[s,d]) = exp(baseAttraction_k − distCoef[s] × km(k,d)) × exp(comp_attraction の効果)`。距離は `competitors.json` の `districtKm`、`distCoef` は `town.json` の客層。効果 `eff_comp_price_attr`（的 `comp_attraction`、原因 `comp.price_move[k]` = ln（今の値段の指数 ÷ 初めの指数）、linear、事前 −2.0・0.8、客層の倍率 `priceSens`）。`A_out` は「家で済ませる」の重み `exp(outsideAttraction) − Σ_k exp(baseAttraction_k − distCoef × km)` に置き換え、原因がみな 0 のとき（初め）の分母が M1 の `exp(A_self) + exp(outsideAttraction)` とちょうど同じになるようにした。初めの割合が隠れた係数に依らないので、競合が値段を動かすまで世界の結果は M1 と同じ（30 日×種 10 の計測で一致。`tasks/m3-compete/checks.md`）。対数は原因の側で取る（記録に無い原因は 0＝動きなし）。重みの和が `exp(outsideAttraction)` 以上の地区・客層はデータの誤り。

### 4.2 カテゴリを買う人数

`B[s,c,b] = V[s,·,b] の地区の合計 × min(0.95, exp(category_rate[s,c]))`（期待値。整数にしない）。

### 4.3 商品の選び

- カテゴリ c の棚にある商品 p（在庫 > 0）と、「買わない」の選択肢 0（効用 `u0[c]`、`store.json`）で、ロジット `P(p) = exp(utility[s,p]) / (exp(u0) + Σ exp(utility))`。
- 欠品の商品は選択肢から外す（外れた分は、ほかの商品と「買わない」に配り直される。代わりの商品の流れはロジットの性質で自然に起きる）。
- m1-assort の実装：棚から外した商品（`WorldState.offShelf`）も選択肢に入らず、欠品にも数えず、見切りでも売れない。そのロットは裏に残り、期限で普通に廃棄になる。カテゴリの棚の枠は `products.json` の `slots`（7）で、置く命令 `setShelved` は枠が満ちていれば `NoRoom`。初めは各カテゴリの id が最後の1品を外す（`startShelved: false`、初めの在庫なし）。自由な経営の30日（おまかせ発注、種 1〜10 の平均）で、初めの品揃えの粗利は月 581 万円、全部を置くと 632 万円、各カテゴリの一番安い品と外した品を入れ替えると 640 万円（`tasks/m1-assort/checks.md`）。

### 4.4 売れた数と在庫

```
λ[s,p,b] = B[s,c,b] × P(p) × q[p]          // q：1人の買う個数（products.json）
want[p,b] = Σ_s poissonDraw(λ[s,p,b])
sold[p,b] = min(want[p,b], stock[p])
```

- 在庫は古いロットから減らす（先入れ先出し）。
- `want > stock` のとき（時間帯の途中で欠品）：取りこぼし `want − sold` のうち、割合 `π_sub` を同じカテゴリの残りの商品へ1回だけ配り直す（`P` を欠品の商品を外して作り直し、`λ' = 取りこぼし × π_sub × P'(p')`）。残りは失われた売上（真の世界だけが知る。観測には欠品の時間帯だけが残る）。`π_sub` は隠れた係数（効果 `eff_substitute_rate`）。
- その時間帯の欠品の記録：`sold == stock` かつ `want > stock` なら、その時間帯は欠品あり。

### 4.5 巻き添え

特売の商品 p が `bought_with` の相手 p2 を持つとき、p2 の効用に `β(eff_partner_util) × weight(p,p2) × promo.partner[p2]` が足される。`weight` は `products.json` の組ごとの倍率（真の世界のデータ。`world/public.h` に出さない。プレイヤーに見えるのは組があることだけ）。

### 4.6 評判と遅れて効く量

- 評判 `rep` は 0〜1000 の整数。閉店で `x = carry + 1000 × reputation_delta`、`rep += trunc(x)`（切り詰め 0〜1000）、`carry = x − trunc(x)`（1点に満たない動きを翌日に持ち越す。保存する。m1-staff：毎日丸めると小さな動きが全部消えていた）。`reputation_delta` の効果は、欠品の率・待ちの超過・鮮度・値段の印象・苦情と、町の並み（500）へ戻る `eff_rep_return`（m1-staff：下げる効果しかないと評判は戻らない）。
- 翌日の来店に `rep.level` で効く（`lag` ではなく、状態として持つ）。

### 4.7 境界の表

| 場合 | 振る舞い |
|---|---|
| 世帯数 0 | 来店 0 |
| 時間帯の長さ 0 | 来店 0、その時間帯の売れ 0、待ち 0 |
| レジ 0 人の時間帯 | 買い物をしない（在庫は減らない）。来た客は全員取りこぼし |
| カテゴリの棚が全部欠品 | 選択肢は「買わない」だけ。売れ 0、欠品の記録 |
| 在庫ちょうど = 欲しい数 | 全部売れる。欠品の記録なし（欲しい > 在庫のときだけ欠品） |
| 値札 0 円 | 命令の検査で拒む（1円以上） |
| 値段の比が 0.3 未満・3 を超える | 命令の検査で拒む（`BadValue`） |
| 値段の比が 2 を超える | 命令は通すが、注意の知らせを出す |

## 5 店の運営（B06）

### 5.1 在庫・発注

- ロット `{productId, qty, receivedDay, expiryDay, unitCost}`。`expiryDay = receivedDay + shelfLifeDays`（0 は期限なし＝ `INT_MAX`）。
- 発注 `{orderNo, productId, supplierId, qty, placedDay, arriveDay}`。`arriveDay = placedDay + leadDays[supplier]`（`store.json`）。`qty` は仕入れ先の最小の数以上、その倍数。朝の区間でだけ受け付ける。`leadDays` が 0 の仕入れ先（自店の惣菜）は、その朝に入荷する。
- 原価：`unitCost = round(basePrice × costRate × supplierPriceIndex)`（円の整数）。
- 惣菜の作る数は、惣菜の人数 × 1人の時間あたりの作れる数 × 朝と午前の時間の上限で切る。

### 5.2 人の配置

- 従業員 `{staffId, role, wage, maxHoursPerDay}` を `store.json` に。時間帯ごとに役割（レジ・品出し・惣菜）へ割り当てる。1人が同じ時間帯に2つの役割は持てない。
- m1-staff（段A1）の実装：従業員は人数 `staffCount`・レジの時給 `wagePerHour`・`maxHoursPerDay` だけ（名前と個別の時給は持たない）。役はレジだけ（品出しは A2）。時間帯ごとのレジの人数を、1人が1日に `maxHoursPerDay` 以内で、働く時間帯は丸ごと受け持つとして組めるか（`minStaffNeeded ≤ staffCount`）で検める。人件費 = ほかの人 `laborPerHour` × 営業の時間 + `wagePerHour` × レジの人の時間。
- 品出しの足りなさ：`need[c,b] = sold[c,b] × secPerUnit[c]`、`cap[b] = 品出しの人数 × hours[b] × 3600`。`shelf.gap[c]`（翌日の原因）= `max(0, 1 − cap/need)` をカテゴリの売れの比で配る。
- m1-staff-ui（段A2）の実装：役はレジと品出し。時間帯の人数はレジ＋品出しで数えて `minStaffNeeded` で検める。`secPerUnit` はカテゴリごと（`products.json` の `categories`、9〜21 秒）。時間帯の足りなさ `r[b] = max(0, 1 − cap[b]/Σ_c need[c,b])` を、カテゴリの need の比で配る（`model/stocking.cpp`）。0 より大きい値だけを `WorldState::shelfGapPrev` に持ち、翌日の原因 `shelf.gap[c]` と `eff_gap_util` に渡す。人件費はレジと品出しの人の時間 × `wagePerHour`。初めは従業員 10 人、レジ 2・3・2、品出し 1・2・1。
- 1日の勤務が `maxHoursPerDay`（既定 8）を超える割り当て、同じ時間帯に2つの役の割り当ては、命令の検査で拒む（要件 §2.5 の労働の線を、最適な手にしないために「選べない」ようにする）。
- 営業の時間：開店は 12:00 以前、閉店は 17:00 以後、15 分刻み（午後の時間帯を固定にしているため。外は `BadValue`）。
- カテゴリの一括の値付け（基準の値段の 50〜200%）は、そのカテゴリの全部の商品の値札を上書きする（商品ごとに直した値札も）。

### 5.3 レジの待ち

- 待ち行列 M/M/c の平均の待ち（アーラン C）：到着 `λ = 時間帯の買い物の人数 / (hours×60)`（人/分）、1台の処理 `μ = 1 / serviceMin`（`store.json`、既定 1.2 分）、台数 `c` = レジの人数。`ρ = λ/(cμ)`。
- `ρ ≥ 1`（あふれ）：待ちを上限 `maxWaitMin`（30分）とする（売れは減らさない）。**レジ 0 人の時間帯は、買い物の前に判定して買い物をしない**（在庫を減らさない。来た客は全員取りこぼし。苦情の大きな原因）。時間帯の長さ 0 は待ち 0。
- 待ちが `wait_tolerance[s]` を超えた客層の割合が、満足と評判と苦情に効く。
- m1-staff の実装：我慢 `t_s = baseWaitTolerance[s] × exp(wait_tolerance の効果)`。待ちすぎた客の数 = `min(来た客, poissonDraw(来た客 × P(Wq > t_s), seed, "wait", "<客層>//<時間帯>", day))`、`P(Wq > t) = C × exp(−(cμ − λ) t)`（あふれは 1）。レジ 0 人の時間帯は来た客の全部。式は Octave の queueing（`erlangc.m`）・Rust の poolsim-core・Wolfram の ErlangC の説明で確かめた標準の形（Erlang B の漸化式から C）を自分で書いた（`tasks/m1-staff/progress.md`）。
- アーラン C の式は OSS-First で既存の実装を確かめてから写す（標準の式。`progress.md` に出典）。

### 5.4 見切り

閉店の前（夕方の時間帯の後）に、期限の日が明日以下のロットに、カテゴリの見切りの率 `m`（0〜100%）をかける。売れる数 = `poissonDraw(残り × σ(m))`、`σ(m) = 1 − exp(−m/markdownScale)`（`markdownScale` は隠れた係数）。売上は `値札 × (1 − m)`。`m = 100%` は無料の配布になるので、命令の検査で 90% までに切る。

- m1-markdown の実装（`world/day.cpp` の `sellMarkdown`）：率はカテゴリごと（`setMarkdown`、0〜90%、0 は無し）。商品ごとに、期限が明日以下のロットの残りの合計 n から `min(n, poissonDraw(n × σ(m), seed, "markdown", 商品, 日))` 個を古い順に売る。1個の値段は `round(値札 × (1 − m/100))` 円。`markdownScale` は `effects.json` の `eff_markdown_scale`（的 `markdown_scale`、事前 30・10、真の値は 5 以上に切る）。売れた数は観測の商品の行の `markdownSold`。品出しの need には入れない（棚にある品なので）。

### 5.5 チラシ

週の始め（月曜の朝）に適用。`{week, items: [{productId, price}], districts: [d]}`。費用 = 地区の世帯数 × 単価（`store.json`）。特売の値段は値札を上書きする（その週だけ）。

- m3-supply の実装（§5.1 の発注に足した）：仕入れ先に `costFactor`、商品に2つ目の仕入れ先 `altSupplier`（生鮮4カテゴリは `s05` 市場の仲卸、加工食品6カテゴリは `s06` 問屋）。`assets/supply.json` の予定の出来事（60〜120 日目 `s01` の値上げ 1.15、200〜203 日目 `s03` の欠品、280〜330 日目 `s02` の値上げ 1.10）。発注の原価 = round（基準の値段 × 原価の率 × 仕入れ先の倍率 × その日の値上げの倍率）を発注の日に払い、発注に持たせ、届いたロットはその原価のまま。欠品の仕入れ先への発注は `NoSupply`（前に出した発注は届く）。おまかせ発注は主な仕入れ先が欠品なら2つ目へ。出来事の初日と終わった翌日に知らせ。保存の版 12。
- m1-flyer の実装：命令 `setFlyer` は次の月曜から7日の計画を置き換える（品も地区も空なら取りやめ）。品は `flyerMaxItems`（20）まで、値段は基準の 0.3〜3 倍、費用は今の資金まで。費用は `flyerCostPerHousehold`（3 円、8 円では全地区に配ると損だった）× 配る地区の世帯数で、初日の閉店で払う（日の費用に入る）。月曜の朝に次の計画が今週のチラシになり、7日の間、原因 `flyer.item[p]`・`flyer.reach[d]` が 1 になり、特売の値段が値札を上書きする。効果の原因の `[d]` は、来店の式で地区の ID に置き換える（`model/effects.cpp`）。巻き添え（`eff_partner_util`）は組のデータが無いので入れていない。

## 6 帳簿（B09）

- 円の整数（`int64`）。日ごとの行：売上・原価（売れた分のロットの `unitCost`）・廃棄（廃棄したロットの `unitCost`）・人件費（割り当て × 時給）・チラシ・観測の購入・光熱費（営業の時間 × 時間あたり）。月の末に家賃。
- 資金 = 前の日の資金 + 売上 − 現金で払う費用。**仕入れは発注の日に払う**（命令の検査で、発注の額が資金を超えれば `NoMoney`）。資金が負になるのは、閉店の帳簿（人件費・光熱費・家賃）の後だけ。
- 資金の見込みの警告：観測の直近28日の平均の粗利・確定した固定費・発注の残りから、0 を下回る日を出し、7日以内なら知らせ（情報の壁：真の世界を先に回さない）。資金が 0 を下回った閉店でシナリオの終わり（`game_over`。立て直しの手は M1 では「借入」1回だけ：資金 +3,000,000、月の利払い）。ヘッドレスでは `game_over` は設計どおりの終わりで終了コード 0、`end: game_over`。終わりの判定を通らずに資金が負のまま次の日に進んだら、検査の失敗（終了コード 12）。

## 7 競合（B10 の M1 の分）

- `assets-src/competitors.csv` の5店。M1 は値段の指数を固定し、`store_attraction` の基準の値と距離だけで取り合う。チラシと AI は M3。
- `comp.price_index[k]` は真の世界では毎日あるが、観測に出るのは「競合のチラシ」を買った週だけ。
- m1-compprice の実装（上の2行から変えた）：M1 は競合を真の世界に入れない。来店の式は今までどおり「外の店」の1本（`outsideAttraction`）。表が固定のうちは、5店に分けても定数が増えるだけで遊びが変わらないため（`tasks/m1-compprice/progress.md` の比べ）。M1 の競合は `assets/competitors.json` の値段の表だけで、商品の値段 = 基準の値段 × 店の指数 × カテゴリの指数を、100 円未満は円に、100 円以上は 10 円に丸めて 2 円引いたもの（扱わないカテゴリは売らない）。表は見えるデータで、見るのに費用はかからない（観測の購入・見た日の記録は M3）。M3 で値段が動くときに、上の2行のとおり来店の取り合いと `comp.price_index[k]` を入れる。
- m3-rivals の実装：毎週月曜の朝（自店のチラシの切り替えの後）に、各店が方針（`competitors.json` の `policy`）で値段の指数（千分率の整数、`minIndex`〜初めの指数）と今週の特売のカテゴリを決める（`world/rivals.cpp` の `decideRival`。引きは `draw(seed, "rival"/"rival2", 店, 日)` だけ）。方針の表は `tasks/m3-rivals/task.md`。原因は `comp.open[k]`・`comp.price_move[k]`・`comp.sale[k]`・`comp.sale_cat[c]`（見える）、効果は `eff_comp_sale_attr`（特売の週はその店の重みが上がる）と `eff_comp_sale_cat`（特売のカテゴリは自店で売れにくい）。開店の前の店（`openDay`）は取り合いに入らず、「家で済ませる」の重みは初めから開いている店だけで合わせる。6店目 c06 は 150 日目に開店し、14 日前と当日に知らせる。保存の版 11（`world.rivals`）。m3-close：店の `closeDay`（その日から閉店）。星城石井（c04）が 300 日目に閉店し、14 日前と当日に知らせる。

## 8 M1 の効果の表（初めの案）

| ID | 的 | 原因 | 形 | prior（平均, sd） | 見える |
|---|---|---|---|---|---|
| eff_rain_visit | visit_rate | weather.rain | linear | −0.15, 0.08 | 〇 |
| eff_temp_visit | visit_rate | weather.temp | linear | −0.005, 0.004 | 〇 |
| eff_weekend_visit | visit_rate（午前・午後） | cal.weekend | linear | 0.20, 0.08 | 〇 |
| eff_payday_visit | visit_rate | cal.payday | linear | 0.10, 0.06 | 〇 |
| eff_flyer_visit | visit_rate | flyer.reach[d] | saturate（scale 1） | 0.25, 0.12 | 〇 |
| eff_rep_attr | store_attraction | rep.level | linear | 1.5, 0.5 | 〇 |
| eff_price_image_attr | store_attraction | price.image | log | −2.0, 0.8 | 〇 |
| eff_comp_price_attr | store_attraction（競合） | comp.price_index[k] | log | −2.0, 0.8 | 〇 |
| eff_season_cat | category_rate | cal.month_season[c] | linear | 1.0, 0.3 | 〇 |
| eff_hot_cat | category_rate（飲料・冷凍の氷菓） | weather.temp | linear | 0.03, 0.015 | 〇 |
| eff_cold_cat | category_rate（鍋の材料：野菜・鮮魚・日配） | weather.temp | linear | −0.015, 0.01 | 〇 |
| eff_payday_cat | category_rate（精肉・鮮魚） | cal.payday | linear | 0.15, 0.08 | 〇 |
| eff_price_util | utility | price.ratio[p] | log | −2.5, 0.8（客層ごとに倍率 `priceSens[s]`。`effects.json` の `"segmentScale": "priceSens"`。B1 で入れた） | 〇 |
| eff_flyer_util | utility | flyer.item[p] | linear | 0.6, 0.3 | 〇 |
| eff_partner_util | utility | promo.partner[p] | linear | 0.3, 0.2 | 〇 |
| eff_fresh_util | utility（生鮮・日配・惣菜） | stock.freshness[p] | linear | −1.2, 0.5 | 〇 |
| eff_gap_util | utility | shelf.gap[c] | linear | −1.0, 0.5 | 〇 |
| eff_substitute_rate | （取りこぼしの配り直しの割合 π_sub） | — | — | 0.4, 0.15（0〜1 に切る） | — |
| eff_markdown_scale | （見切りの markdownScale） | — | — | 30, 10（%） | — |
| eff_wait_tol | wait_tolerance | cal.weekend | linear | 0.15, 0.1 | 〇 |
| eff_stockout_rep | reputation_delta | stock.out_prev の店の平均 | linear | −0.004, 0.002 | 〇 |
| eff_wait_rep | reputation_delta | wait.over_rate | linear | −0.03, 0.01（m1-staff で −0.006 から。小さすぎて評判が動かなかった） | 〇 |
| eff_rep_return | reputation_delta | rep.gap | linear | 0.02, 0.005（m1-staff） | 〇 |
| eff_fresh_rep | reputation_delta | 鮮度の平均 | linear | −0.002, 0.001 | 〇 |
| eff_construction_visit | visit_rate（地区 east） | hidden.construction[east] | linear | −0.25, 0.08 | ✕（M2 から） |
| eff_tv_util | utility（その商品） | hidden.tv[p] | linear | 0.8, 0.3 | ✕（M2 から） |
| eff_parking_visit | visit_rate | hidden.parking | linear | −0.2, 0.1（囮。本当の係数は 0） | ✕（M2 から） |
| eff_school_cat | category_rate（snack） | hidden.school | linear | 0.3, 0.1（囮。本当の係数は 0） | ✕（M2 から） |

隠れた効果の行（✕）は、データには M1 から置くが、囮かどうかは `events.json` の `decoy: true` だけに書き、効果の表の ID や形では分けない（真の世界の側が係数を 0 にする）。`events.json` の隠れた出来事は M2 から起こす（基本設計 B10）。

## 9 試験の骨組み（M1）

| 区分 | `TEST_CASE` | 確かめること |
|---|---|---|
| D | `testDrawIndependentOfOrder` | 同じ (seed, purpose, key, day) は、ほかの引きの前後に関わらず同じ値。鍵が1字違えば違う値 |
| D | `testAdvanceSameSeedSameHash` | 同じ種・同じ命令の列で 30 日回した `WorldState` のハッシュが2回とも同じ。`ToWeekEnd` でまとめて進めても1日ずつと同じ |
| R | `testSaleBoundaries` | 表：在庫 0／在庫ちょうど／欲しい > 在庫（欠品の記録・配り直し1回）／時間帯の長さ 0／レジ 0 人（売れ 0） |
| R | `testLotsExpiryAndFifo` | 期限ちょうどの日は売れる、翌朝に廃棄。古いロットから減る。期限なし（0）は廃棄しない |
| R | `testOrderValidation` | 最小の数未満・倍数でない・0 円の値札・勤務の上限超え・見切り 90% 超えを拒み、理由の文を返す |
| R | `testErlangCBoundaries` | ρ < 1 の既知の値（OSS の実装と同じ値）、ρ ≥ 1 と c = 0 で上限の待ち |
| P | `testHeadlessYearNoStall` | 365 日 × 種 20 で、落ちない・負の在庫なし・止まる知らせのたびに進められる（行き止まりなし） |
| E | `testEffectTableValidation` | 重なる scope・知らない原因・知らない形・`lagDays` の範囲外・`saturate` の scale ≤ 0 を拒む |

## 10 未決事項

| ID | 内容 | 案 |
|---|---|---|
| W1 | 客層ごとの値段の敏感さ `priceSens[s]` を隠れた係数にするか | M1 はデータの固定値、M2 で隠す |
| W2 | 来店の人数を客層×地区×時間帯で引くと 72 回の引き。地区を合わせて引くか | 72 回のまま（性能は十分） |
| W3 | 借入の条件（M1 は1回だけ） | M3 で銀行の規則を作る |

## 更新履歴

- v0.1（2026-11-28）：作成。
- v0.3（2026-11-29）：M2 の隠れた出来事の実装に合わせた（§3.4）。
- v0.2（2026-11-28）：進行のまとめ役の層 `sim/` を足した（構成の詳細設計 §0 の UD-24）。`world/` は観測の記録・実験の集計を呼ばない。
- v0.4（2026-11-29）：品揃え（§4.3、m1-assort）。
- v0.5（2026-11-29）：M1 の競合は値段の表だけにした（§7、m1-compprice）。
- v0.6（2026-11-29）：競合の取り合いの式（§4.1・§3.3、m3-compete）。
- v0.7（2026-11-29）：競合の週の判断（§7、m3-rivals）。
- v0.8（2026-11-29）：季節と年の行事（§3.3、m3-season）。
- v0.9（2026-11-29）：仕入れ先の値上げ・欠品・2つ目の仕入れ先（§5、m3-supply）。
- v0.10（2026-11-29）：客層の移り変わり（§4.1、m3-town）。
