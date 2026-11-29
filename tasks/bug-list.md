# バグ一覧

積（頻度×深刻度）が 5 未満の不具合・指摘を置く（AGENTS.md §6）。マイルストーンの完了判定の前に見直す。

| ID | 見つけた日 | 内容 | 頻度×深刻度＝積 | 出どころ | 状態（直した版） |
|---|---|---|---|---|---|
| B1 | 2026-11-28 | 値段の敏感さ priceSens[s] が需要の式に入っていない（model/demand.cpp） | 3×2＝6 | tasks/mvp/checks.md M4 | 未（MVP の後に設計どおり入れる） |
| B2 | 2026-11-28 | 前夜に廃棄した商品が当日の売れの行に無いと ProductDay::discarded に載らない（observe/record.cpp） | 3×1＝3 | tasks/mvp/checks.md M12 | 未 |
| B3 | 2026-11-28 | 乱数の鍵の重なりを数える D の試験が無い（ID に / や # が入ると衝突しうる） | 2×2＝4 | tasks/mvp/checks.md M14 | 未 |
| B4 | 2026-11-28 | check_layers.py の正規化が先頭の . のパスにしか効かない（"belief/../world/state.h" を通す） | 1×4＝4 | tasks/mvp/checks.md M23 | 未 |
| B5 | 2026-11-29 | testCausalSaveResume の2回目の比べ合いの前に、150日目を越えたことを確かめていない（両方が 118〜120 日目に終わると囮の窓を回さずに合格しうる） | 1×3＝3 | tasks/m2/checks.md M15 | 未 |
