# m1-assort：確認の記録

## 手元（Linux）
| 日時 | 版 | 確認 | 結果 |
|---|---|---|---|
| 2026-11-29 | 未コミット | `scripts/test-linux.sh`（全部） | 35 件・22,948 の確かめ、合格 |
| 2026-11-29 | 未コミット | 変異：営業の棚の絞りを外す → `testOffShelfNotSold` が落ちる | 3 か所で落ちた（戻した） |
| 2026-11-29 | 未コミット | 変異：読み手の枠の検査を緩める → `testSaveRejectsMismatch` が落ちる | `shelf-over.json` で落ちた（戻した） |
| 2026-11-29 | 未コミット | `check_docs.py`・`check_layers.py`・`ui_app_view.cpp` の構文 | 問題 0 |
| 2026-11-29 | 未コミット | 粗利の計測（30 日・おまかせ発注・種 1〜10 の平均） | 初めの品揃え 5,807,438／全部置く 6,317,351／一番安い品と入れ替え 6,397,675（月の粗利）。客数は変わらない（806 人／日） |

## 新しい試験の区分（AGENTS.md §3）
- `testShelvedBoundaries`（R）、`testOffShelfNotSold`（R）。S は既存の `testSaveResumeSameAsContinuous` に、E は `testDataValidationCollectsAll`、保存の拒みは `testSaveRejectsMismatch` に行を足した。

## レビュー指摘と対応（版 `6025f15`）
- 独立レビュー（Sonnet）：[`reviews/claude-20261129-091842-sonnet.md`](reviews/claude-20261129-091842-sonnet.md)
- 保存・決定性・情報の壁（Opus）：[`reviews/claude-20261129-091842-opus.md`](reviews/claude-20261129-091842-opus.md)
- 前後の `git rev-parse HEAD`（`6025f15`）と `git diff | sha256sum`（空）は、2本とも一致。

| 指摘 | 誰が | 頻度×深刻度＝積 | 扱い |
|---|---|---|---|
| チラシと品揃えがお互いを確かめない | 両方 | 2×3＝6 | 直した：`setFlyer` は棚に無い品を `Locked`、今週か来週のチラシの品を外すのも `Locked`。G は `testShelvedBoundaries` の行。S の試験のチラシの品を、棚にある外さない品にした |
| 「もしも」が全部の商品を棚にあるとして計算する（見込みが約1割低い） | Opus | 10×2＝20 | 直した：`whatIfPrice`・`expectedProductUnits` に今の `offShelf`（見える状態）を渡す。G は `testWhatIfDeterministic` の行。「なぜ」は前の日と今日の比で、在庫と同じく品揃えを説明に入れない作り（`why.cpp` のコメント）なので変えない |
| 「テレビ」の候補に初めから棚に無い `u_056` | Opus | 2×4＝8 | 直した：`events.json` の `hid_tv` の候補から `u_056` を除いた。`testHiddenEventsDeterministic` は初めに棚にある日配と比べる |
| 場面の名前が task.md と違う | Sonnet | 文書 | 直した（`assort-day2`） |
| 保存の読み手が「動いている実験の品は棚にある」を見ない | Opus | 1×3＝3 | バグ一覧 B20（命令では作れない状態） |

- 積が 8 以上の直し（「もしも」・「テレビ」）があるので、直した箇所に絞った再レビューを Opus に頼む。

## 直した後（手元）
| 日時 | 版 | 確認 | 結果 |
|---|---|---|---|
| 2026-11-29 | 未コミット | `scripts/test-linux.sh`（全部） | 35 件・22,954 の確かめ、合格（`testFlyerBoundaries` の20品の行と `testHiddenEventsDeterministic` を、初めに棚にある品に合わせた） |
| 2026-11-29 | 未コミット | 変異：見込みで棚を見ない → `testWhatIfDeterministic` が落ちる | 2 か所で落ちた（戻した） |
| 2026-11-29 | 未コミット | 変異：`setFlyer` の棚の確かめを外す → `testShelvedBoundaries` が落ちる | 落ちた（戻した） |

## Actions と目視
| 版 | run | 結果 |
|---|---|---|
| `6025f15`（PR #10 の初めの版） | 46246757432 | docs・logic-linux・build-test すべて成功。`assort-day2.png` を目視：キャベツの行が淡色で「棚に無い」、「置く」は押せない（枠 7/7）、ほかの行に「外す」、「棚の枠 7 のうち 7 を使用（空きなし。置くには先に外す）」。在庫0の赤は今までの2日目の朝と同じ |

## 再レビュー（Opus、版 `69ded82`）：[`reviews/claude-20261129-0935-opus-rereview.md`](reviews/claude-20261129-0935-opus-rereview.md)
| 指摘 | 頻度×深刻度＝積 | 扱い |
|---|---|---|
| 「もしも」の窓の結果の鍵に品揃えが入っていない | 3×3＝9 | 直した：鍵に `offShelf` を足した（画面だけ。試験の区分に当たらないので、変更の確認は差分と構文で） |
| 今週のチラシの品を外せないことを確かめる試験が無い | 検証の不足 | 足した：`testShelvedBoundaries` に、チラシの週の中は `Locked`、週の後は通る、の行。変異（今週の分岐を消す）で落ちることを確かめた |
| テレビの出来事が、遊ぶ中で外した日配の品を引きうる | 1×3＝3 | バグ一覧 B21 |
| `expectation.cpp` の冒頭のコメント | 文書 | 直した |
- 積 8 以上の直しは画面の鍵（9）だけで、保存・決定性に触れないので、再々レビューはしない。

## 最終の版（`023fdcb`、PR #10 の先頭）
| 版 | run | 結果 |
|---|---|---|
| `023fdcb` | 46248281935 | docs・logic-linux・build-test すべて成功。`assort-day2.png` を再び目視（`6025f15` と同じ見た目）。2026-11-29 09:42 UTC に main へマージ（`aebdf2c`） |
| `69ded82` | — | docs・logic-linux・build-test すべて成功（途中の版） |
