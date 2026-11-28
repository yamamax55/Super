# requirements 進み具合

- ブランチ：`ccr-fb1175e3-1lw37w`（Super）
- 変更ファイル：`README.md`・`docs/requirements.md`・`docs/g4exlike-reuse.md`・`tasks/requirements/*`

## 完了工程
- 2026-11-28：g4exlike（origin/main 7015f66）を調べ、要件定義書 v0.1 と資産の一覧 v0.1 を作った。

## 判断と理由
- 「もし〜なら」の見込みは、プレイヤーの仮説の図で計算し、真の世界では計算しない。答えが漏れると因果を見抜く遊びが消えるため。
- 客は客層ごとの集計で計算する案にした（決定性・性能・試験のしやすさ）。D3 として未決定に残す。
- 取り込みは「写す」を推奨（g4exlike を止めない）。D2 として未決定に残す。
- Gemini の相談は、このセッション（Linux のクラウドの箱）では Antigravity CLI を動かせないため、相談文 `gemini-brief.md` を作り、ユーザーに実行を頼む（CLAUDE.md の「使えないとき」）。

- 2026-11-28：ユーザーの指示「Git hub actionを使って」で、`.github/workflows/check.yml`（文書の検査と Windows の実行環境のツールチェーンの記録）と `scripts/check_docs.py` を足した。要件定義書 v0.1a。

- 2026-11-28：`check.yml` の初回（run 46154051070、`380ee8f`）が合格。`windows-latest` は `win25-vs2026`：Visual Studio Enterprise 2026 18.12、MSVC 19.52.37029、Windows SDK 10.0.26100.0。

## 未解決
- Gemini のセカンドオピニオン（3つの問い）。
- 未決事項 D1〜D9（要件定義書 §11）。
- 検証は GitHub Actions に決まった。残りの D7：GLM の作業員を Actions で動かすか（`ZAI_API_KEY` の secret が要る）。

## 次の一手
1. ユーザーの Windows の機械で `gemini-brief.md` を Gemini に相談し、答えを `reviews/` に置く。
2. 答えと比較表を作り、要件定義書 v0.2 にする。
3. M0（基盤の取り込み）の計画と `worker-prompt.md` を作り、GLM に回す。
