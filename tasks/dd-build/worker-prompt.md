# 作業：構成・試験・M0 の手順の詳細設計書の下書きを書く

- 背景：Super（スーパーマーケット経営シミュレーション）の基本設計 B14（実装構成）・B15（試験と検証）・B16（作業の分け方）を、実装できる粒度の詳細設計書にする。土台は g4exlike から「写す」（要件 D2）。検証は GitHub Actions の Windows（`windows-latest` は Visual Studio 2026・MSVC 19.52・Windows SDK 10.0.26100.0 を確認済み）。
- 読むもの：
  - `docs/basic-design.md`（全部）、`docs/g4exlike-reuse.md`（全部）、`AGENTS.md`（全部）、`.github/workflows/check.yml`
  - g4exlike（読むだけ）：`/home/user/g4exlike/prototypes/dxlib-title/build-app.ps1`、`/home/user/g4exlike/tests/run.ps1`、`/home/user/g4exlike/scripts/run-preview.ps1`、`/home/user/g4exlike/scripts/pch.ps1`、`/home/user/g4exlike/prototypes/dxlib-title/vendor/VERSIONS.md`、`/home/user/g4exlike/prototypes/dxlib-title/g4ex_pch.h`。長いファイルは先頭から必要な所まで。
- 担当ファイル：`docs/detail-build-test.md`（新規）だけ。
- やること：次の節で書く（日本語。体裁は `docs/basic-design.md` に合わせる。先頭に「作成：2026-11-28、元：基本設計 B14〜B16、状態：下書き（GLM の作業員、司令塔の確認前）」）。
  1. 置き場所：基本設計 B14 の木を、ファイル名の単位まで（`src/platform/`・`core/`・`ontology/`・`model/`・`world/`・`observe/`・`belief/`・`books/`・`ui/`・`vendor/`、`tests/`、`tools/`、`scripts/`、`assets/`、`assets-src/`）。注意：司令塔の決定で、式だけを持つ状態の無い層 `src/model/`（需要・待ち・効果の評価の純粋な関数。係数を引数で受ける）を足した。`world/` は本当の係数で、`belief/` は見立ての係数で `model/` を呼ぶ。include の向き：`belief/`・`ui/` は `world/` を include しない、`model/` は `world/`・`belief/`・`ui/` を include しない。
  2. g4exlike から写すファイルの表：`docs/g4exlike-reuse.md` の行ごとに、写し先のパス・変える点（名前空間 `title`→`sm`、製品名、保存の場所 `%LOCALAPPDATA%\Super`、宇宙の場面の削除）・依存（どのファイルが何を include するか、読んで確かめた範囲で）。
  3. `build-app.ps1`・`tests/run.ps1`・`run-preview.ps1` を Super に合わせる変更点：パス、ソースの一覧、旗（`/utf-8 /MT /WX /fp:precise /DIMGUI_USE_WCHAR32`）、PCH（`src/sm_pch.h`）、切るもの（機械全体のビルドの枠・.obj の共有キャッシュ・E ドライブ）。
  4. GitHub Actions：`check.yml` に足すジョブ（`layers`・`logic-syntax`・`build-test`・`preview`）の手順を YAML の骨組みで（`actions/checkout@v4`、`actions/upload-artifact@v4`、Windows は `pwsh`）。`scripts/check_layers.py`（include の向きの検査）の仕様。
  5. 試験：`tests/` の作り（doctest、単一の実行ファイル、`TEST_CASE` の名前の付け方）、6種（S・D・P・R・G・E）の M1 の試験の骨組みの表は、司令塔の詳細設計書から集めるので、ここでは「置き場所と登録の決まり」だけ。ヘッドレス（`super.exe --headless --days N --seed S --policy keep|random`）の引数・出力（CSV と JSON）・終了コード（0・2・12）。
  6. M0 の段の分け方：M0-1〜M0-3（基本設計 B16）を、1本の PR が25ファイル・+600行まで（vendor の写しは行数に数えない）になるよう、PR ごとのファイルの一覧と完成条件（確認方法つき）にする。各段の GLM に回す部分と司令塔の部分。
  7. 未決事項の表。
- 完成条件：7節がそろい、`python3 scripts/check_docs.py` が 0 件。
- 関係するテスト：なし（文書）。preview：なし。
- やらないこと：他の文書・スクリプトを変えない。コードを書かない。
- 進め方：15ターン以内に書き始める。節ごとに保存する。ターンが尽きても書いた分は残す。
- 迷ったとき：推測で埋めず、未決事項の表に書く。
