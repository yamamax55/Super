# g4exlike から使う資産 v0.2

- 取り込み元：yamamax55/g4exlike の origin/main `7015f66`（2026-11-27）。
- 方式：写す（要件定義書 §9.3 の案 A。未決定 D2）。写したファイルは、この表に取り込み元の版と、Super で変えた点を書く。g4exlike で直した不具合を持ってくるときも、ここに行を足す。
- 写す順は M0 の計画（未作成）で決める。下の表は候補。

| 順 | g4exlike のファイル | 行数（概算） | Super での扱い | 状態 |
|---|---|---|---|---|
| 1 | `prototypes/dxlib-title/vendor/`（imgui・implot・directxtk・json.hpp・VERSIONS.md・LICENSE.MIT）、`tests/vendor/doctest/` | — | そのまま。DirectXTK は SpriteBatch を足す | 未 |
| 2 | `d3d_device.*`・`app_main.cpp`・`ui_style.*`・`crash_handler.*`・`crash_log.*`・`display_settings.h` | 約 1,000 | 製品名・窓の題・保存の場所を差し替え | 未 |
| 3 | `capture_ui.*`・`ui_layout_check.*` | 約 4,800 | 場面の表を作り直す。宇宙の場面は消す | 未 |
| 4 | `battle_random.*`・`game_calendar.h` | 約 240 | 名前を世界の乱数・暦に変える | 未 |
| 5 | `save_reader.*`、`strategic_world_store.cpp` の版の検査の部分 | 約 300（選んで） | 形を流用、中身は書き直す | 未 |
| 6 | `ontology.*`・`ontology_data_refs.*`・`ontology_maker.h` | 約 750 | 型と関係の表を入れ替える | 未 |
| 7 | `why_record.h`・`why_breakdown.*` | 約 250 | 値の ID を店の値に替え、一般化 | 未 |
| 8 | `company_books.*`・`margin_math.*` | 約 400 | 店の損益に合わせる | 未 |
| 8b | `economy_core.*`・`commodity_market.*`・`bom.*`、小売の会社の設計書（`docs/g4exlike-retail-companies-detailed-design.md`） | 約 1,400 | 写さず、仕入れ値の動き・品の構成・小売の規則の考え方だけを参考にする（基本設計 §6・§10） | 参考 |
| 9 | `sound_out.*`・`sound_synth.*`・`audio_director.*`・`music_score.*` | 約 600 | 鳴らし方だけ。曲は作り直す | 未 |
| 10 | `asset_manifest.*` | 約 370 | そのまま。素材の一覧は空から | 未 |
| 11 | `guide_encyclopedia.*`・`guide_tips.*`・`guide_terms.*`・`notice_ledger.*` | 未計測 | 事典・こつ・知らせ | 未 |
| 12 | `headless_cli.*`・`headless_run.*` | 約 770 | N 日を回す形だけ流用 | 未 |
| 13 | `tests/run.ps1`・`prototypes/dxlib-title/build-app.ps1`・`scripts/*.ps1`・`scripts/review-prompt.md` | — | パス・名前・ソースの一覧を Super に合わせる | 未 |
| 14 | `AGENTS.md`・`CLAUDE.md`・`tasks/README.md`・`tasks/_template/`・`.claude/skills/dev-cycle/` | — | 宇宙戦略に固有の行を消して写す（未決定 D8） | 未 |

使わないもの：艦隊・会戦・政治・人事・宗教・金融市場の規則のコード、宇宙の素材（艦・紋章・肖像・背景）、宇宙のデータ（`campaign.json` ほか）。
