## 報告：決定的な乱数と暦（src/core）

### 1. 変更したファイル（すべて新規）

- `src/core/rng.cpp`（ASCII のみ、BOM なし）
- `src/core/calendar.cpp`（日本語の文字列があるので BOM 付き）
- `tests/rng_tests.cpp`（ASCII のみ、BOM なし）
- `tests/calendar_tests.cpp`（日本語の文字列があるので BOM 付き）

追記したコメントも含め、依頼のとおりの実装・試験内容です。見出し（`.h`）は変更していません。コミットはしていません。

### 2. 実行した確認と結果

| コマンド | 結果 |
|---|---|
| `scripts/test-linux.sh testDrawIndependentOfOrder` | 合格（1 件、assertion 15） |
| `scripts/test-linux.sh testCalendarPayday` | 合格（1 件、assertion 110） |
| `scripts/test-linux.sh` | 合格（3 件、assertion 127、失敗 0） |
| `python3 scripts/check_docs.py` | 0 problem(s) |
| `git status --short` | 上の4ファイルが `??` のみ |
| `git diff` | 出力なし（既存ファイルの変更なし） |

`testCalendarPayday` の最初の実行は assertion 2 件で失敗しました。実装ではなく試験の期待値の誤り（2000 年の閏日までの日数を1日数え間違い）だったので、期待値を直してから合格にしました。

### 3. 未解決のこと・判断に迷ったこと

1. **`deriveSeed` の鍵が設計書の表と食い違う**: 依頼のとおり2回目は key `"lo"` にしました（`src/core/rng.cpp:98`）。`docs/detail-world-model.md` §3.5 の鍵の表は `belief` の key を `""`（個数 2）と書いています。key を両方 `""` にすると2つの引きが同値になり、上位と下位が同じになります。表のほうを直す必要があると思います。
2. **`paydayOfMonth` が月の日数を超えるか 1 未満のときは仕様にありません**: その月の最終日（下限は 1 日）に詰めて、どの月にも給料日があるようにしました（`src/core/calendar.cpp:83`）。データの検証で弾く想定なら教えてください。
3. **祝日のある給料日は前の月にまたがり得ます**: 給料日を前の平日へ戻す処理は月をまたいでも戻します（`calendar.cpp:85`）。既定の 25 日では起きません。
4. **直接の試験がない関数**: 依頼の試験内容に含まれていなかったため、`normal` の [-3, 3] への切断、`deriveSeed`、逆関数法の上限 200、λ≥30 の `max(0, …)` には assertion を書いていません。`normal` は λ=50 の平均から間接的に通るだけです。足すなら指針をお願いします。
5. **`normal` の値は OS 間で最後の桁が違い得ます**: `std::log`・`std::cos`・`std::sqrt` を使うため、Linux（glibc）と Windows（UCRT）で `normal` を通った結果が一致する保証はありません。同じ機体内の保存→再開には影響せず、平均の試験の ±5% には十分収まります。D の試験で `normal` 由来の値を Linux と Windows で比べる場合は注意が必要です。
6. **BOM の直接確認はできていません**: 2つのファイルは内容の先頭に U+FEFF を置いて書きました。ツールが U+FEFF を保持することは確かめましたが（ファイル中に一時に入れて Grep で確認し、除去も確認）、先頭の3バイトそのものは使えるコマンドでは見られませんでした。バイト列での確認をお願いします。
7. **MSVC でのビルドは未検証**: この環境では動かないため、`/W4 /WX` が通るかは Actions で確かめてください。`tests/run.ps1` の一覧に新しい `.cpp` を登録する必要があるかは、担当外のため読まずに確認していません（`test-linux.sh` は自動で拾いました）。
8. **日付の換算の出自の記録**: 換算は Howard Hinnant の `days_from_civil` / `civil_from_days`（3月始まり・400年単位）を覚えていた形で書き、符号付き64ビットと切り捨て除算に置き換えています（`calendar.cpp:11-51`）。ファイルは写していません。OSS-First の記録（`progress.md` の「判断と理由」）に入れるなら、出典とライセンスの確認をお願いします。
