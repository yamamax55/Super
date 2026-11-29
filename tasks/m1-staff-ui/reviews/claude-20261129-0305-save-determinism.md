# 保存・決定性・情報の壁のレビュー（Opus、観点3）

- 対象：`git diff 59579a5...HEAD -- src tests assets`（1ead517）
- 前後の版・差分の値は一致（報告の先頭）
- 下は報告そのまま。

---

## レビュー：m1-staff-ui の観点3（保存→再開・決定性・情報の壁）だけ

- 始め：`git rev-parse HEAD` = `1ead517d10175ca2d94473f5c02eb3aa229fffab`、`git diff | sha256sum` = `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`
- 終わり：`git rev-parse HEAD` = `1ead517d10175ca2d94473f5c02eb3aa229fffab`、`git diff | sha256sum` = `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`（一致。ファイルは変更していない）
- 対象：`git diff 59579a5...HEAD -- src tests assets`（19ファイル）

### 指摘

- **[P1] 保存→再開の S の試験で、空でない `shelfGapPrev` が保存を通っていない恐れがある**（状態：推測）
  - 対象：`tests/sim_tests.cpp:62`（`setStockers(*a, 1, 1)` の行とそのコメント）、`src/sim/game.cpp:117`・`:395`・`:400`
  - 発生条件：`setStockers(*a, 1, 1)` は朝に人数を変えるだけです。棚の足りなさは次の閉店（`src/world/day.cpp:211-214`）まで生まれません。保存の時点の `shelfGapPrev` は、20日目を初めの配置（品出し 1・2・1）で回した結果です。checks.md の計測では、初めの配置の足りなさの平均は 0.005 で、0 の日も多いと見られます。この日が空なら、保存と再開を通るのは `{}` だけです。
  - 影響：コメントは「the shelf gaps of the save day carry over」ですが、空でない地図（double の値つき）の書き出し、読み戻し、`stateHash` の一致、読み手の検査（`data.category(...) && gap > 0.0 && gap <= 1.0`）は、試験で確かめられていない恐れがあります。実装自体は、読んだ範囲では正しく見えます。nlohmann は double を往復できる形で書き、読み手の範囲の検査も書き手と合っています。それでも、今回足した保存の欄（変更した経路）で、S の試験が中身を確かめていない形になります。
  - 根拠：保存の前に1日進める行がありません（`sim_tests.cpp:56-64`）。足りなさの算出は閉店の中だけです（`day.cpp:204-214`）。
  - 確認方法：`saveGame` の前に `REQUIRE_FALSE(visibleStore(*a).shelfGaps.empty())` を足して試験を回す。落ちるなら、品出しを減らして1日 `advance` してから保存する形に直す。直した後は、再開した直後の `stateHash` の一致と、10日後の一致がどちらも保たれることを確かめる。

ほかに指摘はありません。次の範囲を見て、問題は見つかりませんでした。

### 見た範囲（観点3）
- **保存の欄と作り直す欄**
  - `stockers` と `shelfGapPrev` は `saveBody` に入り、`stateHash`（正準の本文の FNV）の対象になっている。
  - `loadGame` は2つとも読み戻す。負の人数、時間帯の合計が `staffCount` を超えるもの、`minStaffNeeded` で組めない配置、知らないカテゴリ、範囲外の足りなさ（0 以下か 1 超）を拒む。
  - 書き手は 0 より大きい値だけを書く。値が 1 を超えないことも確かめた：r ≤ 1 の積と和は need の和を超えない（丸めの単調性による）。r がすべて 1 のときはちょうど 1.0 になる。
  - 保存の版は 5 に上がり、`docs/versions.md` に行がある。データが変わるので規則の指紋も変わる。
- **処理の順**
  - `dayCauses` は営業の初めに前の日の `shelfGapPrev` を読む（`day.cpp:119`）。上書きはその後、閉店の処理の中だけ（`day.cpp:211`）。`dayCauses` を呼ぶのはここだけ。
  - 品出しの人数を変えられるのは朝だけ（`setRole` が phase を検める）。
  - 保存→再開と、続けて回す場合とで、同じ値が使われる。
- **決定性**
  - `shelfGaps` は引きを使わない。
  - カテゴリの和は `std::map` の ID の順で、時間帯の和は 0→2 の順で足す。`soldByCategory` の値は 0 で始まる。
  - 真の係数は効果の ID を鍵にして引くので（`true_params.cpp:12`）、`eff_gap_util` を足しても、ほかの係数の引きはずれない。
  - autoplay は人の配置を変えない。
- **情報の壁**
  - `shelf.gap[c]` は、観測される売れた数（`ProductDay.sold` と同じ `sold`）、公開のデータ `secPerUnit`、店長が決める `stockers` だけから決まる。隠れた係数や `hidden.*` は入らない。
  - 設計書では観測される原因になっている（`detail-world-model.md:108`、`detail-observation-belief.md:29`）。
  - `record.cpp` は `hidden.*` だけを除き、`shelf.gap` と `store.stockers[b]` を記録に残す。`belief/`（`targetSum`・`why.split`）は、欠けた鍵を 0 として扱い、扱いがそろっている。
  - `VisibleStore.shelfGaps` と `stockers` は `sim/` を通して渡る。`ui_models` が include するのは `sim/public.h` と `belief/` だけで、`world/state.h` などの内部を読まない。
  - 窓の人件費の見込みは、公開のデータ（`laborPerHour`・`wagePerHour`）だけから計算している。

### 完成条件ごとの所見（観点3に関わるものだけ）
- 品出しの人数を変えて保存→再開して同じ（S）：不足（推測）。人数（`stockers`）の往復は確かめられている。空でない `shelfGapPrev` の往復は、上の P1 のとおり確かめられていない恐れがある。
- そのほかの完成条件は、観点1・2・4の担当が見るので判断していない。

### 未検証事項
- 試験・ビルドは実行していない（レビュー担当の決まり）。そのため、seed 11 の 20 日目に `shelfGapPrev` が空かどうかは確かめていない。
- Windows（MSVC `/fp:precise`）と Linux（g++）で、足りなさの値と `stateHash` がビット単位で一致するかは確かめていない。
- `src/ui/ui_app_view.cpp` の描画の詳細と、`tests/stocking_tests.cpp` の境界の表の中身は、観点3に関係する範囲（include と命令の呼び方）だけを見た。
