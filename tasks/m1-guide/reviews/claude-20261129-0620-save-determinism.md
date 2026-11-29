# 保存・決定性・情報の壁のレビュー（Opus、観点3）

- 対象：`git diff f6f2e32...HEAD -- src tests assets`（始め 4d22952、終わり ed17175：間は司令塔のレビューの記録だけ）
- 下は報告そのまま。

---

## 保存・決定性・情報の壁のレビュー（m1-guide、観点3だけ）

- 始め：`git rev-parse HEAD` = `4d22952896f46139a429f83bfe024fa76adb510a`、`git diff | sha256sum` = `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`
- 終わり：`git rev-parse HEAD` = `ed17175d2c345ed1707377d9db25d87e81ee46c6`、`git diff | sha256sum` = `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`
- HEAD が変わったが、私は何も書いていない。レビューの間にコミット `ed17175`（"Record the independent review of the guide stage"）が入っていた。足されたのは `tasks/m1-guide/reviews/claude-20261129-0615-independent.md` の1ファイルだけで、`src`・`tests`・`assets` は変わっていない（`git diff 4d22952 ed17175 -- src tests assets` は空）。なので、見た対象の差分は同じ。作業ツリーの未コミットの差分は、始めも終わりも空。

### 指摘

- **[P2] 導きの保存の欄のうち、読み手の検査と `guideClosed=true` の保存→再開を確かめる試験がない**（状態：確認済み）
  - 対象：`src/sim/game.cpp:617-619`、`tests/guide_tests.cpp:53-60`、`tests/sim_tests.cpp:246-265`（`testSaveRejectsMismatch` の `bad[]` の表）
  - 発生条件：(a) `guide` の長さが違う保存、`guide` の要素が bool でない保存、`guideClosed` が bool でない保存（どれも書き換えて照合の値を計算し直したもの）。(b) 0日目に「導きを閉じる」を押してから保存し、再開する。
  - 影響：(a) 今の読み手は正しく断る。`get<std::vector<bool>>()` と bool への変換は型が違うと例外を投げ、それを catch して「中身が正しくありません」を返す。長さが違えば「保存の導きが正しくありません」を返す。ただ、この断る動きを守る試験がない。(b) `guideTests` の保存は `closeGuide` の前なので、`guideClosed` が保存されるのは `false` だけ。もし `guideClosed` を読み落とすような退行が入っても（いつも false で読む、など）、`stateHash(*b)==stateHash(*g)` は通ってしまう。そうなると、閉じた札が再開の後に出てくる。起きるのは0日目に閉じて保存したときだけで、印は世界の進みに効かない。点数の案：頻度 2 × 深刻度 2 = 4（バグ一覧に入れる程度）。
  - 根拠：`scenarios.json` は `kFiles` に入っていて、`rulesFingerprint` にも入る（`src/core/game_data.cpp:26`、`:510-516`）。だから札の数を変えたデータで作った保存は、指紋の段階で断られる。長さの検査に届くのは、手で書き換えた保存だけ。`testSaveRejectsMismatch` の `bad[]` に、導きの行はない。
  - 確認方法：`bad[]` に `{"guide-length.json", [](json& j){ j["guide"].push_back(false); }}` と `{"guide-type.json", [](json& j){ j["guideClosed"] = 1; }}` を足す。`testGuideProgress` では、`closeGuide(*b)` の後に、もう一度保存→再開して `guide(...).visible == false` と hash が一致することを見る（1つのケースの中に足す）。

ほかに、観点3で指摘はない。確かめたことは次のとおり。
- **保存の欄**：`saveBody` に `guide`（済みの bool の配列）と `guideClosed` を足し、`kSaveVersion` を 9 に上げた。`docs/versions.md:15` にも行がある。どちらの欄も `stateHash`（= `hashOf(saveBody)`）と、保存の照合の値に入る。読み手は版・指紋・照合の値を検査した後で、`.at` を使って読む（欄が無ければ例外で断る）。
- **保存→再開**：`newGame` では、札の数どおりの `false` を `initialStock` の後に入れる。`initialStock` は命令を通らないので、印は付かない。どちらにしても、その時点で `guideDone` は空だから、`markGuide` は何もしない。`loadGame` は札の数との一致を見る。再開のときに命令を流し直すことはないので、印が二重に付くこともない。
- **決定性**：`markGuide` は `guideDone` を書くだけで、乱数・世界の状態・処理の順には触れない。`advance` の中の `markGuide(g,"advance")` は、毎日 `closeMonth` の後に同じ位置で呼ばれるので、続けて遊んだ道と保存→再開した道で同じになる。`autoplay.cpp:29,34`（ヘッドレス）の `placeOrder`・`setPrice` も印を付けるが、どちらも決定的。`stateHash` の値は版 8 から変わるが、決め打ちの hash を比べている所（`.github`・`scripts`・`tools`）はないことを grep で確かめた。今ある D の試験と S の試験（`testAdvanceSameSeedSameHash`、`testSaveResumeSameAsContinuous`、causal・flyer の S）は、どれも同じ命令の列を比べているので、印が入っても成り立つ。1日目より後の札は見えなくなるが、印は付き続ける。それでも、保存と hash に入って決定的なので問題はない。
- **情報の壁**：`guide()` が読むのは、`data.scenario.guidance`（公開のデータ）、`world.day`・`world.gameOver`（`visibleStore` でもともと見えるもの）、`guideDone`・`guideClosed` だけ。`GuideView`・`GuideCard` に、真の世界の係数や隠れた原因は入らない。`GuideStep` は `core/game_data.h` にあり、UI は `sim/public.h` の公開の関数だけを呼ぶ。`ui_app_view.cpp` から `world/` は include していない。

### 完成条件ごとの所見（観点3に関わるものだけ）
- 進みを持ったまま保存→再開で同じ（S）：満たしている。0日目に "11010" を保存→再開して、印と hash が一致する。ただし `guideClosed=true` と読み手の検査は試験されていない（上の P2）。
- 命令と済みの印（R）、札5枚の目視、Actions：観点外なので判断していない。

### 未検証事項
- ビルドと試験は実行していない（依頼のとおり読むだけ）。`testGuideProgress` が合格するかは、まだ確かめていない。
- nlohmann の `get<std::vector<bool>>` と bool への変換が、型の違う値に例外を投げることは、ライブラリの仕様として判断した。実際に動かしては確かめていない。
- 観点1・2・4（UI の挙動、「おまかせ発注」で発注の札が済むか、など）は、担当の範囲の外として見ていない。
