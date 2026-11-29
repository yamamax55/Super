# 保存・決定性・情報の壁のレビュー（Opus、観点3）

- 対象：`git diff 683d6c7...HEAD -- src tests assets`（始め ff5237c、終わり 671214b：間は司令塔のレビューの記録だけ）
- 下は報告そのまま。

---

## レビューの前後の値
- 始め：`git rev-parse HEAD` = `ff5237cb11c7bcdbc701f2615013f5ec203f2578`、`git diff | sha256sum` = `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`
- 終わり：`git rev-parse HEAD` = `671214b3d1f8f79cb8543e1554511bb6b3411ce0`、`git diff | sha256sum` = `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`
- HEAD の値が途中で変わりました。私は何も書き込んでいません（読み取りのコマンドだけを使いました）。`git log ff5237c..671214b` で調べると、増えたのはコミット 1 つ（`671214b Record the independent review of the goals stage`）だけでした。そのコミットが足したのは `tasks/m1-goals/reviews/claude-20261129-0600-independent.md`（+45 行）だけで、`src`・`tests`・`assets` には触れていません。このため、下の所見は新しい HEAD にもそのまま当てはまります。未コミットの差分は始めも終わりも空です。

Focus は観点3だけです（保存→再開、決定性と処理の順、情報の壁）。

### 指摘

- **[P1] 読み込み側は、作り直した終わりの理由が成り立つための条件を確かめていない**（状態：確認済み。起きるのは手で書き換えた保存だけ）
  - 対象：`src/sim/game.cpp:517`（`gameOver` を読む箇所）、`src/sim/game.cpp:368-372`（`gameEnd`）
  - 発生条件：照合の値（`stateHash`）を計算し直して、書き換えた保存を読み込むとき。たとえば `gameOver=true`・`cash>=0` で、締まった月の数が `scenario.months` より少ない保存。または `gameOver=false` で、締まった月の数がすでに `months` 以上の保存。
  - 影響：前者では、期限が来ていないのに `gameEnd` が Won か Lost を返します。そのため、目標のタブと朝の机に「期限に資金の目標に届きました。経営は成功です。」などの誤った文が出ます。後者では、期限を過ぎてもゲームが続き、次に月が締まるときに初めて終わります（`closeMonth` は `results.size() < months` のときだけ戻るため）。この段の前は `gameOver` に理由がなく、こうした保存はただ止まったゲームとして見えるだけでした。終わりの理由を作り直す作りにしたことで、`gameOver ⇔ (cash < 0 || 締まった月の数 >= months)` という不変条件が新しく生まれましたが、読み込み側はこれを確かめていません。
  - 根拠：`loadGame` は `g->world.gameOver = w.at("gameOver")` をそのまま入れています。日付の検査（`:586`）は `today.day` と `world.day` の関係だけを見ます。`gameEnd` は `gameOver` と `cash` と `targetCash` だけから理由を決めます。このプロジェクトでは、書き換えた保存を拒む検査をすでに入れています（m1-books の save review P1 の短い行、帳簿の費用の内訳の合計など）。
  - 確認方法：`testSaveRejectsMismatch` の `bad[]` に行を 1 つ足します（例：1 日だけ進めた保存で `j["world"]["gameOver"] = true` にする。cash は正で、締まった月は 0）。直した後はこの保存が拒まれることを確かめます。直し方の案：読み込みの最後に `gameOver == (world.cash < 0 || monthResults(*g).size() >= data.scenario.months)` を確かめ、成り立たなければ「保存の終わりが正しくありません」で拒みます。
  - 補足（点数づけの材料）：普通のプレイでは起きません。頻度はごく低く、深刻度は終わりの表示が誤る程度です。

上の 1 件を除くと、観点3で指摘はありません。確かめたことは次のとおりです。

- **保存→再開**
  - `monthResults` は `monthLedgers(calendar, obs)` の `complete` だけから作ります。`complete` は `log.summary(lastDay) != nullptr` で、観測の記録だけに依ります。`world.day` には依りません。
  - `obs.days` は全部が保存され、同じ順で読まれます（`game.cpp:164-166, 555-563`）。記録の窓を切り詰めるコードもありません。したがって、記録が一致すれば月の結果も一致します。
  - `gameEnd` が使う `cash` と `gameOver` は保存されます。`targetCash` は `scenarios.json` にあり、`kFiles` に入っているので規則の指紋で守られます（`game_data.cpp:26, 486-500`）。
  - 月の知らせ（`notices`）は保存されます。`closeMonth` は `advance` の中でしか動かないので、読み込んだ後に同じ知らせがもう一度付くことはありません。
  - 期限で終わった保存は、`beginDay` を通らないので `today.day == world.day - 1` になります。読み込みの検査（`:586`）はこれを受け付け、形は資金が尽きた終わりと同じです（そちらは `testSaveRejectsMismatch` で保存→再開を試しています）。
- **決定性・処理の順**
  - 1 日の処理は、閉店（`runBusinessAndClose`。ここで `cash < 0` なら `gameOver`）→実験の終わりの知らせ→`recordDay`→`raiseNotices`（「月が替わりました」）→`closeMonth`（月の目標、期限なら終わりと知らせ）の順に、毎回同じに進みます。
  - 資金が尽きた日が期限と重なった場合、`closeMonth` は月の知らせを付けた後に `gameOver` を見て戻ります。そのため、資金が尽きた終わりが先に取られます。`gameEnd` も `cash < 0` を先に見るので、この扱いと一致します。期限の終わりは `cash >= 0` のときにしか起きないので、Won/Lost と CashOut が食い違うことはありません。
  - 乱数は使っていません。浮動小数は割り算 1 回と掛け算 1 回で、足す順の問題もありません。
  - 終わった後は、資金を動かす命令がすべて `Locked` を返します（`:229, 309, 321, 345, 399, 430, 624, 647`）。このため、`gameEnd` を後から作り直しても値は変わりません。
  - `ToNextNotice` と `ToWeekEnd` で止まる判定は、`closeMonth` の知らせ（`stop=true`）も `noticesBefore` 以降の範囲に含めて数えます。
- **情報の壁**
  - `books/goals.h` が include するのは `books/ledger.h`（`observe/obs_log.h`・`core/calendar.h`）だけです。
  - `ui_models` の `goalsModel` が使うのは `sim/public.h` の関数（`gameData`・`visibleStore`・`monthSoFar`・`monthResults`・`gameEnd`）だけで、`world/` の内部は include していません。
  - 判定に使う値は、観測の記録（客数・売上・粗利・廃棄）と、見える資金と、シナリオのデータだけです。`TrueParams` と隠れた原因には触れていません。

### 完成条件ごとの所見（観点3に関わる範囲だけ）
- 月の結果を持ったまま保存→再開で同じ（S）：満たしています。根拠：`testSaveResumeSameAsContinuous` は、4 月が締まった 31 日目に保存し、`stateHash`（記録と知らせを含む）の一致を見ています。結果は記録だけから作るので、記録が一致すれば結果も一致します。ただし、読み込んだ後に月が締まる場合と、期限で終わった保存の読み込みは直接は試していません（未検証事項）。
- そのほかの完成条件：Focus の外なので見ていません。

### 未検証事項
- 試験・ビルド・ヘッドレスは実行していません（レビュー担当なので読むだけ）。
- 次の 2 つは試験で直接確かめていません。どちらも作りの上では記録と資金から決まるので、同じになるはずです。
  - 読み込んだ後に月が締まる場合（S の試験は 31 日目から 41 日目までで、その間に月は締まりません）。
  - 期限で終わった保存を読み込み、`gameEnd` が同じ値になること。
- 観点2の範囲（Focus の外）で気づいた点を参考として書きます。`checkGoals` の廃棄の率は `waste / revenue * 100.0` で計算しています。目標が 1.0% ならちょうどの値で達成になりますが、0.7% のような目標では、ちょうどの値が達成になりません。手元の Python で `7/1000*100` を計算すると `0.7000000000000001` で、`<= 0.7` は偽でした。いまのデータの目標は 1.0% なので、この問題は起きません。
- 暦の始まりが月の途中の場合（いまは 4 月 1 日）に、最初の月を期限の月数に数えることが要件どおりかは見ていません。
