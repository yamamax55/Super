# 検証記録：m2

版は `git rev-parse --short HEAD`。Actions の結果は run の番号も書く。

## 実行した確認
| 日時（UTC） | 版 | コマンド／方法 | 結果 | 備考 |
|---|---|---|---|---|
| 11-29 01:07 | b0e5a97 | `scripts/test-linux.sh` | 22件合格 | 司令塔の試験の誤り（7日・原因1つは k+5 に足りない）を直した後 |
| 11-29 01:07 | b0e5a97 | 手元の g++ でヘッドレス 365 日（因果 種2・4、基本 種1） | 全部 completed。基本の種1の最後の資金 15,024,489 円は MVP と同じ | — |
| 11-29 01:14 | b0e5a97 | Actions run 46209859328（`docs`・`logic-linux`・`build-test`） | 全部合格。場面 5つ（title・desk-day1・game-month・causal-day1・experiment-result）を撮影 | PNG を目視：因果の2場面は窓が重ならず、実験の結果・注意・取り込み・聞き込みで加わった行が出る。聞き込みの知らせの日付が1日ずれていた（M5） |
| 11-29 01:25 | 作業ツリー（M1〜M9 の直しの後） | `scripts/test-linux.sh` | 24件合格 | — |
| 11-29 01:28 | 同 | 手元の g++ でヘッドレス：基本 種1 を MVP（b36e478 の版）と日ごとに比べる | 365 日の day・customers・revenue・gross_margin・waste・cash_end が全部同じ（M10） | 因果 種2 も completed |
| 11-29 01:20 | 14cb3e3 | Actions（`docs`・`logic-linux`・`build-test`） | 全部合格 | PNG を目視：experiment-result の聞き込みの知らせの日付が正しい（M5 の直しの確認） |
| 11-29 01:34 | 作業ツリー（M11〜M14 の直しの後） | `scripts/test-linux.sh`・`check_docs.py`・`check_layers.py` | 24件合格・文書 0件・層 0件 | 直しを外した版（`loadGame` の `zeroDecoys` を消す／売れた数がどの日も同じの判定を消す）では `testCausalSaveResume`（2か所）と `testExperimentFindsPriceEffect`（3個の日）が落ちることを確かめ、戻した |
| 11-29 01:42 | 1678db7 | Actions run 46212031751（`docs`・`logic-linux`・`build-test`） | 全部合格（ビルド `/WX`・試験 24件・ヘッドレス 365日×種20（基本と因果を交互）・場面5つ EXIT=0） | PNG を目視：causal-day1（実験・仮説の図・もし〜なら・朝の机が重ならない）、experiment-result（結果・注意・知らせの日付） |

## レビュー指摘と対応
| ID | 内容 | 頻度×深刻度＝積 | 判断 | 対応 |
|---|---|---|---|---|
| M1 | 実験が終わった翌朝に手で付けた値札が、次の営業の前に基準の値段へ戻される（独立・保存の両レビュー P1） | 5×5＝25 | 直す | 基準の値段への戻しを最終日の閉店の後に移した（`restoreEndedExperiments`）。G の試験 `testCausalCommandBoundaries`（元の版で2件落ちることを確かめた） |
| M2 | 因果の命令の境界の試験が無い（独立 P1） | 3×3＝9 | 直す | `testCausalCommandBoundaries` の表（聞き込みの2回目・試す値段の範囲とちょうど・同じ値段・日数・k+5・未完の取り込み・二重の取り込み・別の商品の値札） |
| M3 | 全日売れなかった実験が「1万回に1回より少ない」と出て、取り込みは効かない（独立 P2・保存の Focus 外） | 2×4＝8 | 直す | se が 0 なら解析できない扱い（ok=false。取り込みは Locked） |
| M4 | 壊れた events.json で因果モードが黙って出来事 0 件になる（独立 P2・保存 P2） | 2×3＝6 | 直す | `causalDataProblems`。題名とヘッドレスが因果モードを断る。E の試験 `testCausalDataProblems` |
| M5 | 聞き込みの知らせの日付が1日ずれる（司令塔の目視） | 10×1＝10 | 直す | 知らせの日をその朝の日に |
| M6 | 手がかりの出方（本物は出来事の間だけ、囮は無い間だけ）で本物と囮を見分けられ、本物の手がかりが隠れた原因の値を漏らす（保存 P1） | 8×4＝32 | 直す | 囮も events.json の出来事（窓・確率、`decoy: true`）にし、続いている出来事から同じ手順で引く。設計書（観測 §2.2）を直した。E の試験に「手がかりはその日に続いている出来事の効果だけ」の行 |
| M7 | 囮かどうかが効果の ID の頭 `eff_decoy_` で分かる（保存 P1） | 10×3＝30 | 直す | 囮の印を events.json に移し（`zeroDecoys`、sim/ が呼ぶ）、ID を `eff_parking_visit`・`eff_school_cat` に替えた |
| M8 | S の試験が作り直す値を確かめていない（保存 P1） | 2×5＝10 | 直す | 工事の期間の中で保存し、見立て（bit で）・実験の結果・工事の後の状態を比べる形にした |
| M9 | 台帳に保存の版3が無い（保存のその他） | — | 直す | `docs/versions.md` |
| M10 | 基本モードが MVP と同じことの根拠が目視だけ（保存 P2） | — | 採る | 手元のヘッドレスで、365 日の日ごとの記録が MVP と同じことを確かめた（上の表） |
| M11 | 売れた数がどの日も同じで 0 でない実験は、丸めで se が 0 にならず ok のまま。取り込むと値段の効きの見立てが残りの試合ずっと動かなくなる（再レビュー P1、推測→実行で確かめた） | 2×6＝12 | 直す | 期間の売れた数（整数）がどれも同じなら解析できない扱い。G の試験を `testExperimentFindsPriceEffect` の (c) に足した（0個と3個。M3 の G も兼ねる） |
| M12 | 強めた S の試験が、取り込みと手がかりがあることを確かめず、再開での囮の係数の作り直しを確実には見ない（再レビュー P1） | 3×4＝12 | 直す | 取り込みの受け付けと手がかりの有無を REQUIRE。駐車場の囮の窓の前（118日目）でもう一度保存し、152日目まで比べる |
| M13 | events.json の行と効果の表の照合が無い（効果が無い・source が違う・同じ効果に本物と囮が混ざる。再レビュー P2） | 1×5＝5 | 直す | `causalDataProblems` に3つの検査と、観測できる効果を指す行の検査。E の行を `testCausalDataProblems` に |
| M14 | 設計書に古い `eff_decoy_*` の行が残る（再レビューの文書の所見） | — | 直す | `detail-world-model.md` の効果の表、`detail-observation-belief.md` の `hints` の行 |
| M15 | 2回目の保存→再開の比べ合いの前に、150日目を越えたことを確かめていない（両方が 118〜120 日目に終わると、囮の窓を回さずに合格しうる。確認 P2、推測） | 1×3＝3 | バグ一覧へ | `tasks/bug-list.md` B5。なお `loadGame` の `zeroDecoys` を外した版で、この試験が2か所で落ちることは実行で確かめた（上の表） |

## 独立レビュー
| 日時（UTC） | 版 | 対象 | 結果 |
|---|---|---|---|
| 11-29 01:10 | b0e5a97 | `git diff b36e478 b0e5a97`、観点1・2・4（Sonnet） | P1 2件・P2 2件。`reviews/claude-20261129-0110-independent.md`。前後の版は一致 |
| 11-29 01:15 | b0e5a97（終わりは 82f923f：間は司令塔のコミット） | 同じ差分の src・tests、観点3（Opus） | P1 4件・P2 2件。`reviews/claude-20261129-0115-save-determinism.md` |
| 11-29 01:30 | 14cb3e3 | `git diff b0e5a97 14cb3e3` の直した所、観点3（Opus。M1・M6〜M8 が保存・決定性・情報の壁に触れるため） | P1 2件・P2 1件（M11〜M13）。`reviews/claude-20261129-0130-save-determinism-recheck.md`。前後の版は一致。M11・M12 は積 8 以上なので、その直しに絞ってもう一度頼む（下の行） |
| 11-29 01:40 | 2211e44 | `git diff 14cb3e3 2211e44 -- src tests`、M11・M12 の直しに絞った観点3（Opus） | P2 1件（M15、積3）。`reviews/claude-20261129-0140-save-determinism-recheck2.md`。前後の版は一致 |

## 未検証事項
- なし（Windows の実機の GPU での表示は見ていない。WARP の撮影だけ）。
