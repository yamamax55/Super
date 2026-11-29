# バグ一覧

積（頻度×深刻度）が 5 未満の不具合・指摘を置く（AGENTS.md §6）。マイルストーンの完了判定の前に見直す。

| ID | 見つけた日 | 内容 | 頻度×深刻度＝積 | 出どころ | 状態（直した版） |
|---|---|---|---|---|---|
| B1 | 2026-11-28 | 値段の敏感さ priceSens[s] が需要の式に入っていない（model/demand.cpp） | 3×2＝6 | tasks/mvp/checks.md M4 | 直した（m1-staff、e22bcb9） |
| B2 | 2026-11-28 | 前夜に廃棄した商品が当日の売れの行に無いと ProductDay::discarded に載らない（observe/record.cpp） | 3×1＝3 | tasks/mvp/checks.md M12 | 直した（m1-sweep） |
| B3 | 2026-11-28 | 乱数の鍵の重なりを数える D の試験が無い（ID に / や # が入ると衝突しうる） | 2×2＝4 | tasks/mvp/checks.md M14 | 持ち越し（M1 の後。tasks/m1-sweep/task.md） |
| B4 | 2026-11-28 | check_layers.py の正規化が先頭の . のパスにしか効かない（"belief/../world/state.h" を通す） | 1×4＝4 | tasks/mvp/checks.md M23 | 直した（m1-sweep） |
| B5 | 2026-11-29 | testCausalSaveResume の2回目の比べ合いの前に、150日目を越えたことを確かめていない（両方が 118〜120 日目に終わると囮の窓を回さずに合格しうる） | 1×3＝3 | tasks/m2/checks.md M15 | 直した（m1-sweep） |
| B6 | 2026-11-29 | 保存の読み手の、品出し・棚の足りなさの拒否（負の数・従業員超え・知らないカテゴリ・範囲外）に試験の行が無い | 1×4＝4 | tasks/m1-staff-ui/checks.md R2 | 直した（m1-sweep） |
| B7 | 2026-11-29 | データの検査の `secPerUnit < 0` と `startRegisters + startStockers` の超過に試験の行が無い | 1×3＝3 | tasks/m1-staff-ui/checks.md R3 | 直した（m1-sweep） |
| B8 | 2026-11-29 | 全部の時間帯でレジが 0 人の日でも、閉店前の見切りでは売れる | 1×3＝3 | tasks/m1-markdown/checks.md R4 | 直した（m1-sweep） |
| B9 | 2026-11-29 | 見切りの率が日の原因の表（観測）に残らない | 1×2＝2 | tasks/m1-markdown/checks.md R5 | 持ち越し（M1 の後。tasks/m1-sweep/task.md） |
| B10 | 2026-11-29 | 実験中の商品をチラシに載せると、チラシの値段が実験の値段を上書きし、実験の結果が汚れる | 1×4＝4 | tasks/m1-flyer/checks.md S1 | 直した（m1-sweep） |
| B11 | 2026-11-29 | 月の損益の列の名に年が無く、12か月を超えると同じ月の名が並ぶ | 2×2＝4 | tasks/m1-books/checks.md R4 | 直した（m1-sweep） |
| B12 | 2026-11-29 | `check_layers.py` に `books/` の規則（`world/`・`sim/` を読まない、`world/` が `books/` を読まない）が無い | 1×3＝3 | tasks/m1-books/checks.md R5 | 直した（m1-sweep） |
| B13 | 2026-11-29 | シナリオの検査（months<1・目標が負）に E の試験の行が無い | 1×3＝3 | tasks/m1-goals/checks.md R1 | 直した（m1-sweep） |
| B14 | 2026-11-29 | `ui_app_view.cpp` の `booksMonthFirst_`・`booksGoalsFirst_` の行のコメントが崩れている | 1×1＝1 | tasks/m1-goals/checks.md R2 | 直した（m1-sweep） |
| B15 | 2026-11-29 | 手で書き換えた保存で、終わりの印と締まった月の数が食い違っても拒まない（終わりの文が誤る） | 1×3＝3 | tasks/m1-goals/checks.md R3 | 直した（m1-sweep） |
| B16 | 2026-11-29 | 廃棄の率の目標が 0.7% のような値だと、ちょうどの値が浮動小数の誤差で未達になる（整数で比べれば直る） | 1×3＝3 | tasks/m1-goals/checks.md R4 | 直した（m1-sweep） |
| B17 | 2026-11-29 | 導きのデータの検査（未知の open・doneWhen）と、保存の読み手の導きの検査（長さ・型）に E の試験が無い。閉じた印を持った保存→再開の S も無い | 2×2＝4 | tasks/m1-guide/checks.md R1 | 直した（m1-sweep） |
| B18 | 2026-11-29 | 5枚目の札（1日進める）のボタンが「見た」になり、押すと日を進めずに済みになる | 3×1＝3 | tasks/m1-guide/checks.md R2 | 直した（m1-sweep） |
| B19 | 2026-11-29 | `tools/import_products.py` が products.json の secPerUnit・slots・startShelved を出さない（CI では使わない） | 1×3＝3 | tasks/m1-assort/progress.md | 未 |
| B20 | 2026-11-29 | 保存の読み手が「動いている実験の商品は棚にある」を確かめない（命令では作れない状態。書き換えた保存だけ） | 1×3＝3 | tasks/m1-assort/checks.md | 未 |
| B21 | 2026-11-29 | 因果のモードで、テレビの出来事が、プレイヤーが外した日配の品を引くと効果が消える（ヒントは出る） | 1×3＝3 | tasks/m1-assort/reviews/claude-20261129-0935-opus-rereview.md | 未 |
| B22 | 2026-11-29 | 競合の値段の丸めで、raw 99.5〜99.99 は 100 円、raw 100〜104.99 は 98 円になり、高い方が安く見える（表示だけ） | 2×1＝2 | tasks/m1-compprice/checks.md | 直した（m3-sweep） |
| B23 | 2026-11-29 | `ui_app_view.cpp` の `drawFlyer` の説明のコメントが `drawCompetitors` の上に残っている | 1×1＝1 | tasks/m1-compprice/checks.md | 直した（m3-sweep） |
| B24 | 2026-11-29 | 競合の重みの和が `exp(outsideAttraction)` にほぼ等しいデータでは、「家で済ませる」の重みが桁落ちし、初めの割合が M1 と 1e-12 を超えてずれうる（今のデータでは起きない） | 1×2＝2 | tasks/m3-compete/checks.md | 未 |
| B25 | 2026-11-29 | 開店の日の「なぜ？」で、開店（`comp.open`）の分が「その他」に入る（効果でないので入れ替えの対象にならない） | 1×3＝3 | tasks/m3-rivals/checks.md | 直した（m3-rivals B2） |
| B26 | 2026-11-29 | 払った原価が 0 円に丸まった発注は、届くと標準の原価のロットになる（倍率が 1 未満のデータだけ。今のデータでは起きない） | 1×3＝3 | tasks/m3-supply/checks.md | 直した（m3-sweep） |
| B27 | 2026-11-29 | 0 日目に始まる仕入れの出来事は知らせが出ない（今の予定は 60 日目から） | 1×2＝2 | tasks/m3-supply/checks.md | 未 |
| B28 | 2026-11-29 | 発注の窓の「案」の列は主な仕入れ先の最小の数のままで、入力の初めの数（選んだ仕入れ先の最小の数に切り上げ）と食い違う | 2×2＝4 | tasks/m3-supply/checks.md | 直した（m3-sweep） |
