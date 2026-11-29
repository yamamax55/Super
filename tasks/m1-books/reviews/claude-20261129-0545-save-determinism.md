# 保存・決定性・情報の壁のレビュー（Opus、観点3）

- 対象：`git diff 1fc002e...HEAD -- src tests`（始め 882306d、終わり fbef7d1：間は司令塔のレビューの記録だけのコミット）
- 下は報告そのまま。

---

## レビューの前後の版
- 始め：`git rev-parse HEAD` = `882306d52649caad14fe67b068d0d88c2536e919`、`git diff | sha256sum` = `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`（未コミットの変更なし）
- 終わり：`git rev-parse HEAD` = `fbef7d1a3034afa0de36331c2498cabc95ec84d1`、`git diff | sha256sum` = `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`
- **HEAD が途中で変わりました。** 私は何も書いていません。`git reflog` を見ると、レビューの最中に別のところからコミット `fbef7d1 Record the independent review of the books stage` が1つ入っています。変わったのは `tasks/m1-books/reviews/claude-20261129-0540-independent.md` の新規の1ファイル（+55行）だけで、`src`・`tests` は変わっていません。そのため下の所見は 882306d と fbef7d1 のどちらの `src`・`tests` にも当てはまります。予断を持たないよう、そのレビューの中身は読んでいません。

Focus：観点3（保存→再開、決定性、情報の壁）だけを見ました。

### 指摘

- **[P1] 保存→再開の試験は、家賃とチラシの欄を 0 のままでしか往復させていない**（状態：確認済み）
  - 対象：`tests/sim_tests.cpp:55-88`（`testSaveResumeSameAsContinuous`）、`src/sim/game.cpp:150,510-511`
  - 発生条件：書き手（`s.labor, s.utilities, s.rent, s.flyer`、13〜16番）と読み手（`d.labor = s[13]` … `d.flyer = s[16]`）の欄の対応がずれたとき。たとえば家賃とチラシを取り違えた場合。
  - 影響：今のコードの対応は正しいです（書き手と読み手を突き合わせて確かめました）。ただ、この2欄を取り違えても今の試験は通ります。読み手の検査は和だけを見るので、並べ替えを見分けられません。保存の試験が、この2欄を守る唯一の手段です。
  - 根拠：
    - 保存するのは playDays の 19+1 日の後で、記録にあるのは 0〜19 日です。
    - 家賃が付くのは月の最後の日だけです（`src/world/day.cpp:300`）。暦の始まりは 4月1日（`assets/calendar.json`）なので、家賃が初めて付くのは 29 日目です。
    - チラシの代金は、チラシの最初の日にだけ付きます（`day.cpp:301`）。`autoplay` はチラシを出しません。試験がチラシを出すのは 20 日目の「次の週」の分なので、保存の時点ではまだ払っていません。
    - したがって、往復する行の rent と flyer はすべて 0 です。`stateHash` は `saveBody` の hash なので新しい欄も含みますが、値が 0 同士では区別できません。
    - 再開した後の 10 日（家賃の付く 29 日目を含む）は、両方のゲームが新しく記録した行です。保存を往復した行ではありません。
    - 前例：同じ試験の 71 行目の注記「markdown review P1: a column of 0 only would not test them」。
  - 確認方法：S の試験で、保存の前に `observations(*a).days` に `rent > 0` の行と `flyer > 0` の行があることを `REQUIRE` してください。チラシを早めに出し、30 日目を越えてから保存すれば作れます。読み手の `s[15]` と `s[16]` を入れ替えた版で落ちることも確かめてください。

- **[P1] 日の行の読み手は欄の数を確かめず、短い行で範囲の外を読む**（状態：範囲の外を読むことは確認済み、落ちるかどうかは推測）
  - 対象：`src/sim/game.cpp:504-511`
  - 発生条件：手で書き換えて照合の値（FNV の hash）を計算し直した保存で、`obs.days` の行が17個より短いとき。版7の保存は版の検査で先に断られるので、この経路には来ません。頻度はごくまれです。
  - 影響：未定義の動作になります。MSVC の `/MT` リリースでは、ごみの値を読むか落ちます。`catch` では受け止められません。
  - 根拠：
    - `for (const auto& s : ...)` の `s` は const の参照です。
    - nlohmann/json 3.12 の const の `operator[](size_type)` は、配列のときに `m_value.array->operator[](idx)` をそのまま返し、範囲を確かめません（`src/vendor/json.hpp:22147-22152`）。
    - この型は既存の読み手全体（`s[0..12]`・lots・orders・products など）に共通です。この差分は同じ型で 13〜16 番を足しました。
    - `rewrittenSave` のとおり、照合の値は誰でも計算し直せます。
  - 確認方法：`s.size() != 17` なら断る1行を足すか、`s.at(i)` を使う。`testSaveRejectsMismatch` に、行を13個に切った保存を断ることを確かめる1行を足す。点数はごくまれ×落ちる、です。司令塔の採点で扱いを決めてください。

- **[P2] `books/` の include の向きが設計書と食い違い、情報の壁の検査も `books/` を見ていない**（状態：確認済み。今のところ壁を越えた所はない）
  - 対象：`src/books/ledger.h:6`（`#include "observe/obs_log.h"`）、`scripts/check_layers.py:14-27`、`docs/detail-build-test.md:137,144`
  - 発生条件：今後、`world/` が `books/ledger.h` を include したとき。設計書（`detail-build-test.md:23`、`detail-world-model.md:12`）は、`world/` が `books/` を読むことを認めています。`books/` に真の世界を読むコードが足された場合も同じです。
  - 影響：
    - `world/` から `books/ledger.h` を読むと、間接に `observe/` を読みます。`world/` が `observe/` を読むことは規則で禁じていますが、`check_layers.py` は直接の include しか見ません。
    - `check_layers.py` には `books/` の規則がありません。そのため `books/` が `world/` や `observe/record.h` を include しても検査は通ります。帳簿を観測の記録だけから作る、という task.md の制約が検査で守られていません。
  - 根拠：
    - `detail-build-test.md` §1.2 の表では、`books/` が include してよいのは `core/` だけで、禁止は（未決）です。
    - 144行目は、UD-24（`books/` を `world/` と `observe/` のどちら側に付けるか）が決まるまで検査しない、としています。
    - この差分は、UD-24 を `observe/` の側に事実上決めました。しかし設計書の表も UD-24 も更新されていません（docs の差分は `detail-ui.md` と `versions.md` だけ）。
  - 確認方法：UD-24 の決定を設計書に書き、`check_layers.py` の RULES に `("books","world/",…)`・`("books","sim/",…)`・`("books","observe/record.h",…)` を足してください。あわせて、`world/` が `books/` を読まないか、`books/` を観測に依らない部品に分けるかを決めてください。

### 観点3で確かめて問題がなかったこと
- **情報の壁**
  - 費用の内訳はすべて公開のデータから作られています（`day.cpp:290-301`）。使っているのは `store.laborPerHour`・`wagePerHour`・`utilitiesPerHour`・`rentPerMonth`、営業の時間、レジと品出しの人数、チラシの代金で、隠れた係数は入っていません。
  - これまでも合計（`costs`）と `cashEnd` は観測にありました。画面も `laborToday` を公開のデータから計算しています（`ui_models.cpp:381`）。内訳を足しても、新しく漏れるものはありません。
  - `ledgerTotals`・`monthLedgers` が読むのは `ObsLog` と `Calendar` だけです。`weekTable`・`monthTable` も `ObsLog` と `data.calendar` だけ、`drawBooks` は `const ObsLog&` だけを受け取り、場面の検査は `observations(*game_)` を読みます。`ui` から `world/` の内部への include は増えていません。
- **決定性**
  - 帳簿は int64 を決まった順に足すだけで、乱数も浮動小数も使いません。
  - `booksMonthFirst_` は画面の一時の状態です。保存にも hash にも入りません。
  - `stateHash` は `saveBody` の hash なので新しい欄を含み、D の試験（`testAdvanceSameSeedSameHash`）の対象に入ります。
- **保存**
  - 書き手と読み手の欄の順は一致しています。
  - 内訳の和が費用に合わない保存は断られます（`game.cpp:511`）。`testSaveRejectsMismatch` の `cost-parts.json` で確かめられます。
  - この試験の前に `advance(*h, OneDay)` を足しても、既存の過去の発注・日付のずれの行は断られたままです（arriveDay -1 < 1、today 7 ≠ 1）。
  - 保存の版は 8 で、`docs/versions.md` に予約の行があります（origin/main は 7）。
  - `ObsLog::summary` は線形の探索で、日の順に依りません。

### 完成条件ごとの所見
- 範囲の合計・月の区切り（R）：対象外です（観点1・2・4。別の担当）。
- 費用の内訳を持ったまま保存→再開で同じになり、和の合わない保存は拒む（S・E）：不足があります。拒む方は満たしています。保存→再開は家賃とチラシの欄が 0 のときしか確かめていません（指摘1）。
- 帳簿の窓のタブ（目視）：対象外です。
- Windows のビルド・試験・ヘッドレス：判断できません（Actions の結果を見ていません）。

### 未検証事項
- ビルドと試験は実行していません（読むだけの担当のため）。
- 落ちるかどうか（指摘2）は試していません。
- 途中で入った `fbef7d1` のレビュー記録は読んでいません。
- 画面の振る舞い（タブ・`BeginTabBar` の失敗時の `End` の対応）は観点3の外なので見ていません。
- 帳簿の科目の正しさ（営業の利益に廃棄を引くことと粗利・資金の関係）は観点2の範囲なので見ていません。
- 観測の日の行の日付の順と範囲（偽の保存での極端な日の値）を読み手が確かめないことは、`monthLedgers` の前提（先頭と末尾が最小と最大）に関わります。ただし手で書き換えた保存だけの話なので、深くは追っていません。
