# 保存・決定性・情報の壁のレビュー（Opus、観点3）

- 対象：`git diff fddb83c...HEAD -- src tests assets`（8e81dab）
- 前後の版・差分の値は一致（報告の先頭）
- 下は報告そのまま。

---

- 始め：`git rev-parse HEAD` = `8e81dab9811a1f159455a23bfbe903b6bc6050c8`、`git diff | sha256sum` = `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`
- 終わり：`git rev-parse HEAD` = `8e81dab9811a1f159455a23bfbe903b6bc6050c8`、`git diff | sha256sum` = `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`（一致。ファイルは変えていません）

対象：`git diff fddb83c...HEAD -- src tests assets`。見たのは観点3（保存→再開、決定性、情報の壁）だけです。

### 指摘

- **[P2] 保存→再開の試験は「今週のチラシが効いている間」に保存する場合を通っていない**（状態：確認済み。テストが通らない経路であること。コードは読んだ限り正しい）
  - 対象：`tests/sim_tests.cpp:69-70,85`
  - 発生条件：保存するのは 20 日目の朝。0 日目が木曜なので 20 日目は水曜で、`nextFlyerStart` = 25 です。このため保存のときの `flyerNow` は空の `Flyer{}` で、試験で戻るのは `flyerNext` だけです。`flyerNow` が中身を持ったまま保存→再開する形は、どの試験も通りません。とくに月曜の朝（`startMorning` で切り替えた後、`startDay == day` の閉店で費用を払う前）に保存する形が抜けています。
  - 影響：今のコードなら、月曜の朝の保存でも結果は同じになります（下の根拠）。ただ、切り替えを朝から閉店へ移すなど後で変えたとき、二重払いや払い漏れ、再開で特売の値段が戻らないことを、S の試験で見つけられません。
  - 根拠：切り替えは `src/world/day.cpp:116-121` の `startMorning` の中にあり、保存は朝だけに行います（`advance` が `beginDay` の後で返り、UI の `saveGame` は `ui_app_view.cpp:438`）。読み込みでは `startMorning` を走らせず、`flyerNow`/`flyerNext` は `flyerFrom`（`src/sim/game.cpp:114-127`）で切り替えた後の状態のまま戻ります。閉店の払い（`day.cpp:301`、`w.flyerNow.startDay == day`）、値段（`priceOf`、`day.cpp:32-35`）、原因（`day.cpp:97-101`）は、どれも `w.day` と `w.flyerNow` だけで決まります。両方とも `saveBody` と `stateHash` に入っています。
  - 確認方法：同じ S のケースの中に1行足します。チラシを置いた後、4日目の朝（月曜。種 5 なら `testFlyerBoundaries` と同じ暦）か、効いている週の中ほどまで進めて保存→再開し、`stateHash` が一致すること、7日進めた後も一致することを見ます。月曜の朝は `visibleStore(*b).flyerNow.startDay == day` も確かめます。

上の1件のほかに、観点3の指摘はありません。確かめた範囲は次のとおりです。

- **朝の切り替えと保存の時点**
  - 切り替え（先週の分を消す、`flyerNext` を `flyerNow` へ移す）は `startMorning` の中だけで行い、読み込みでは繰り返しません。保存は朝だけなので、再開しても切り替えが二重に起きたり抜けたりしません。
  - 今週のチラシの間に次の週を置いても、`nextFlyerStart` は今日より後の月曜です（`weekday` 0＝月曜、`isWeekend` が 5・6）。このため `flyerNext.startDay` は必ず `flyerNow.startDay + 7` 以上になり、週が重なりません。
  - 資金が尽きた終わりの日（`beginDay` が呼ばれない）に古い `flyerNow` が残っても、続けた場合も再開した場合も同じ内容が保存されます。画面には `on(day)` で絞って渡しています。
- **決定性**
  - 新しい引きはありません。`makeTrueParams` は効果の ID を鍵にした引き（`normal(seed,"coef",e.id,0)`）なので、効果を2つ足してもほかの係数は変わりません。
  - `targetSum` は効果の ID の順に足します。チラシの無い日は x=0 なので、linear も saturate も 0（または -0.0）を足すだけで、ほかの和の値は変わりません。
  - 原因は `std::map` に入るので、並びは決まっています。`flyerCost` は地区の順に `double` を足してから `llround` します（入力の順は命令の並びのとおり）。
  - 日の費用に `result.flyer` を足し（`record.cpp:33`）、それが観測の記録と保存に入るので、続けた場合と再開した場合で同じです。
- **情報の壁**
  - `VisibleStore` に足したのは、プレイヤーが置いた計画（品、値段、地区、費用）だけです。
  - 観測の原因 `flyer.item[p]`・`flyer.reach[d]` は自分の手の値で、効果は `observable: true` です。
  - 世帯数は `town.json` の公開のデータで、隠れた係数ではありません。
  - `belief/why.cpp` は `[d]` を含む源の名前を `"now:"` で付け替え、`expectedVisits` から地区を渡す形で働きます。ここに真の係数は入りません。
  - `world/state.h` が `world/public.h` を読むのは許された向きです。`ui/` は `world/public.h` だけを使っています（`Flyer` は `sim/public.h` 経由）。

### 完成条件ごとの所見（観点3に関わるものだけ）
- 次の週のチラシを持ったまま保存→再開で同じ（S）：満たしています。`testSaveResumeSameAsContinuous` が `flyerNext` を持ったまま保存し、再開の直後と10日後に `stateHash` が一致することを見ます。再開した後の25日目の切り替えと払いも、この比べ合いに入っています。今週の分を持ったままの保存は上の P2 です。
- 決定性：引きを足さないという制約を満たしています。
- ほかの完成条件（境界、`[d]` の置き換え、窓、Actions、客が増える計測）は範囲の外です。

### 未検証事項
- ビルドと試験は動かしていません（読んで確かめただけです）。Actions の結果は見ていません。
- `belief/experiment.cpp`・`belief/whatif.cpp` は、チラシの週の観測の原因（`flyer.*`=1、`price.ratio` が特売の値段）を受け取ったときの振る舞いだけを見ました。結果が正しいかは見ていません。チラシの値段が実験の値段を上書きする件は、既知の B10 です。
- `scripts/check_layers.py` は実行していません。`docs/versions.md` の save 7 の行は見ていません。
- 範囲の外の観点1・2・4（UI の下書きの初期化、`flyerError_` を新しいゲームで戻すこと、窓が表示する世帯数の丸めと `flyerCost` の `llround` の差、見切りがチラシの値段に重なること、など）は見ていません。
