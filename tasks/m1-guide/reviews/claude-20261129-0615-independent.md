# 独立レビュー（Sonnet、観点1・2・4）

- 対象：`git diff f6f2e32...HEAD`（4d22952）
- 前後の版・差分の値は一致（報告の先頭）
- 下は報告そのまま。

---

## 実行前後の確認
- 始め・終わりとも `git rev-parse HEAD` = 4d22952896f46139a429f83bfe024fa76adb510a
- 始め・終わりとも `git diff | sha256sum` = e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855（差分なし。ファイルは変更していない）

### 指摘
- **[P2] 導きのデータ検証と保存の読み手の検査に E の試験がない**（状態：確認済み）
  - 対象：`src/core/game_data.cpp:411-420`、`src/sim/game.cpp:617-619`、`tests/guide_tests.cpp`
  - 発生条件：`open` や `doneWhen` に未知の語を書いたシナリオを読む。または札の枚数が合わない保存を読む。
  - 影響：検査が壊れても CI で気づけない。ただし通常のデータでは起きない。
  - 根拠：`collectProblems` の新しい検査と、`loadGame` の「保存の導きが正しくありません」の拒否は、どの試験にも通っていない。`testGuideProgress` は正常系の R と S だけを見る。
  - 確認方法：`testGuideProgress` のケースの中の表で、未知の `doneWhen` を持つ `GameData` が `collectProblems` に検出されること、`guide` 配列の長さを変えた保存が拒まれることを確かめる。新しいケースは足さない（段のケース数の上限 3 件に収まる）。
  - 重さ：頻度1×深刻度3＝3。バグ一覧に載せ、その回では直さない。

- **[P2] 5枚目の札（`advance`）のボタンが「見た」になる**（状態：確認済み）
  - 対象：`src/ui/ui_app_view.cpp` の `drawGuide`（`card.open.empty() ? "見た" : ...`）
  - 発生条件：札5「1日進める」が現在の札のとき。
  - 影響：「見た」を押すと、日を進めずに札が済みになる。強制しない設計なので動作は正しい。表示が札の内容と合わないだけ。
  - 重さ：頻度3×深刻度1＝3。この指摘は体裁寄りなので、直さなくてよい。

上の2件はどちらも積が5未満。P0・P1 はありません。

### 完成条件ごとの所見
- **命令と済みの印（R）：満たしている。**
  - `markGuide` は `setRole`・`setPrice`・`placeOrder`・`setBusinessHours`・`advance` の、通った経路の末尾だけで呼ばれる。拒否では `return` が先に走るので印は付かない。
  - 同じ種類の札が複数あれば `markGuide` がループで全部済みにする。
  - 札の番号は 0 未満と札の数以上で `BadValue`。見えない間は `Locked`。済みの札を再度押しても済みのまま。
  - これらは `testGuideProgress` が確かめている。
- **保存→再開（S）：満たしている。**
  - `saveBody` に `guide` と `guideClosed` が入り、`stateHash` も `saveBody` から作るので、ハッシュに反映される。
  - `loadGame` は札の枚数の不一致を拒む。保存の版は 9 に上がり、`docs/versions.md` に行がある。
  - 試験は0日目に保存→再開し、`stateHash` の一致まで見ている。
- **1日目の朝の机に札が5枚：コード上は満たしている。**
  - 場面 `desk-day1` の検査に札5枚の確認がある。
  - PNG の目視と Actions の結果は未確認で、checks.md にも「このあと」と書いてある。
- **Windows のビルド・試験・ヘッドレス 365日×種 20：判断不可。** Actions 待ち。新しい `tests/guide_tests.cpp` は `tests/run.ps1` が `tests/*.cpp` をまとめて拾うので、登録漏れはない。
- 制約（札の文はデータ、強制しない）：満たしている。文は `scenarios.json` にあり、どの札も飛ばして進められる。

### 未検証事項
- ビルドと試験は実行していません（レビューでは禁止）。checks.md の Linux の33件合格は未再現です。
- `loadGame` の `json::get<vector<bool>>` が型不一致で例外を投げた場合、周りの try/catch に捕まるかは確かめていません。
- 情報の壁・決定性は別の担当の範囲なので見ていません。
- ImGui の描画（`desk-day1` の PNG と窓の重なり）は見ていません。
