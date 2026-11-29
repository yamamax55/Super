# 保存・決定性・情報の壁のレビュー（Opus、観点3）

- 対象：`git diff 170104b...HEAD -- src tests assets`（始め 7835ed6、終わり efcbf79：間は司令塔のレビューの記録だけのコミット）
- 下は報告そのまま。

---

## レビュー担当の確認値
- 始め：`git rev-parse HEAD` = `7835ed659022d4cf54d4edaacb827c21a74da7b9`、`git diff | sha256sum` = `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`
- 終わり：`git rev-parse HEAD` = `efcbf799376c39656670bff96c5addc5053bc7b6`、`git diff | sha256sum` = `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`
- HEAD が一致しません。私は何も書き込んでいません。レビュー中に `efcbf79 Record the independent review of the markdown stage` というコミットが外から入りました。中身は `tasks/m1-markdown/reviews/claude-20261129-0440-independent.md` の新規1ファイル（+63行）だけです。`git diff 7835ed6 efcbf79 -- src tests assets` は空なので、レビューした範囲（`170104b...HEAD -- src tests assets`）は始めと終わりで同じです。作業ツリーの未コミットの差分は空のまま変わっていません。

Focus：観点3だけ（保存→再開、決定性、`eff_markdown_scale` の情報の壁）

### 指摘

- **[P1] S の試験が、観測の商品の行の新しい欄 `markdownSold` を、0 でない値で保存→再開に通していない**（状態：確認済み。試験が足りないこと。製品のコードは正しく読み書きしています）
  - 対象：`tests/sim_tests.cpp:68`（`setMarkdown(*a, "vegetable", 30)` を保存の直前に呼んでいる）。対応する製品の行は `src/sim/game.cpp:131`（書く `p.markdownSold`）と `src/sim/game.cpp:442`（読む `p[6]`）
  - 発生条件：見切りは保存の直前（20日目の朝）に初めて設定されます。そのため保存の時点で、`obs.products` のどの行も `markdownSold == 0` です。
  - 影響：`p[6]` の読み書きが壊れても（読み落とす、0 にする、添字がずれるなど）、直後の `stateHash(*a) == stateHash(*b)` は両方とも 0 なので一致し、試験が通ってしまいます。保存の後の10日は両方とも新しく作った行を比べるだけです。今回変えた保存の経路（観測の行の第7要素）を S の試験が守れていません。
  - 根拠：`stateHash` は `hashOf(saveBody(g))`（`game.cpp:240`）で、`obs.products` を含みます。保存より前に見切りで売れる経路はありません。`sellMarkdown` は `w.markdown` が空なら何もしません（`day.cpp:114`）。
  - 確認方法：`setMarkdown(*a, "vegetable", 30)` を `playDays(*a, 1, 11)`（`sim_tests.cpp:61`）より前に移し、保存の直前に次を足す。
    `REQUIRE(std::any_of(observations(*a).products..., [](auto& r){ return r.markdownSold > 0; }))`
    そのうえで、`game.cpp:442` の `p[6]` を一時的に `0` に変えると落ちることを確かめる。

### 確かめて問題がなかったこと（観点3）

**決定性**
- 引きは `poissonDraw(λ, seed, "markdown", p.id, day)` の鍵つきです。目的の名前 `"markdown"` はほかの引きと重なりません（`src` の目的の名前を全部数えて確かめた）。λ ≥ 30 の正規近似では鍵が `p.id + "#2"` になるだけで、引く順には依りません。
- 商品は `data.products`（id の順）で回し、率は `std::map` から引きます。ロットは `w.lots` の並び（同じ商品なら入荷の日の順で、保存も配列の順のまま）で古い順に減らします。浮動小数は `1 - exp(-m/scale)` を1回計算するだけで、足す順の問題はありません。
- `sellMarkdown` は夕方の帯の後、棚の足りなさ・評判・欠品の数・現金より前に1回だけ呼ばれます（`day.cpp:243`）。昼の `"sale"` の引きにも欠品の判定にも触れません。
- 真の係数は `normal(seed, "coef", e.id, 0)` で効果の ID ごとに引きます（`true_params.cpp:12`）。効果を1行足しても、ほかの係数は変わりません。仮説の側の what-if の引き（`whatif.cpp:51`、`row.effectId + "/k"` の鍵）も同じで、行が増えてもほかの組は変わりません。

**保存→再開**
- `world.markdown` は `saveBody` に入っていて、`stateHash` にも入ります。`std::map` は JSON でキーの順に並ぶので、書く順は決まっています。
- 読むときは、カテゴリが既知で率が 1..90 であることを確かめます（`game.cpp:415`）。書き手は 0 の率を消す（`setMarkdown`）ので、書き手と読み手が食い違うことはありません。保存の版は 6 に上がり、`docs/versions.md` に行があります。
- `stateHash` は保存の本文全体（`obs` を含む）の hash なので、`markdownSold` も入ります。

**情報の壁**
- `eff_markdown_scale` の真の値を読むのは `world/day.cpp` の `sellMarkdown` だけです。
- `belief/` には事前の 30±10 だけが行として入ります（`beliefs.cpp:12-15`）。`why.cpp` の `effectUses` は `markdown_scale` を拾わず、`targetSum` も的 `markdown_scale` では呼ばれません。
- `VisibleStore` に渡るのは遊び手が決めた率（`markdown`）だけです。観測の記録に渡るのは売れた数 `markdownSold` だけです（`record.cpp:46`）。どちらにも縮尺の値はありません。
- `ui_models.cpp` の `markdownSoldLastDay` が読むのは `ObsLog` だけです。`ui_app_view.cpp` が新たに呼ぶのも `sim/public.h` の関数だけで、`world/` の内部を include していません。
- 聞き込みの事件は観測できる効果を拒むので（`game.cpp:491`）、`eff_markdown_scale` が囮になって真の値が 0 に書き換わることもありません。

### 完成条件ごとの所見（観点3に関わるものだけ）
- 見切りの率を持ったまま保存→再開で同じ（S）：一部不足。率そのものの保存→再開は確かめられています。観測の行の `markdownSold` を 0 でない値で通す部分が足りません（上の P1）。
- 境界（R）・窓・Actions・廃棄の計測：観点1・2・4の担当なので判断していません。

### 未検証事項
- 試験・ビルド・preview は実行していません（読むだけの規則のため）。保存の後の10日で実際に見切りの売れが起きるかどうか（`sim_tests` の種 11 で野菜に明日までのロットがあるか）は確かめていません。
- `experiment.cpp`・`regression.cpp`・`expectation.cpp` は、効果の ID と売上・売れた数を使う箇所を検索しただけで、全文は読んでいません。
- 観点3の外ですが気づいたこと（採否は任せます）：
  - `eff_markdown_scale` の原因 `markdown.rate[c]` は、日ごとの原因の表（`dayCauses`）に書かれません。そのため観測の記録には、その日の見切りの率が残りません。
  - すべての帯でレジが0人の日でも、見切りでは売れます。
