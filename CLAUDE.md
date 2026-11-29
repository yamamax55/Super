# CLAUDE.md

共通の開発ルールは AGENTS.md にあります（ルールの正本）。ここには Claude Code 固有の運用だけを書きます。

@AGENTS.md

## Claude Code 固有の運用

- 標準フロー（仕様確認→実装→検証→独立レビュー→修正→記録）は `/dev-cycle` スキルで実行する（`.claude/skills/dev-cycle/SKILL.md`）。
- 独立レビューは、実装の文脈を持たない新しいサブエージェント（Agent ツール、`general-purpose`）に `scripts/review-prompt.md` を渡して行う。レビュー担当にはファイルを変更させず、前後の `git rev-parse HEAD` と `git diff | sha256sum` の一致で確かめる。
- 画面の確認は Claude が行う：Actions の preview の成果物（PNG）を取り寄せ、Read で開いて目視する。他者に委任しない。preview が動かないときは原因を調べて直し、直るまで該当の完成条件を完了扱いにしない。
- GLM の作業員（AGENTS.md §8）は Agent ツールのサブエージェントでは動かせない（`model` に GLM を指定できない）。必ず `scripts/glm-worker.sh` で別プロセスとして起動する。
- 並行実装を委譲するときは、担当ファイル・入力・出力・完成条件を先に `tasks/<id>/task.md` と `worker-prompt.md` に書き、作業場所を分ける（GLM は `work/glm/<id>` の worktree、サブエージェントは `isolation: "worktree"`）。同じファイルを2者で同時に編集しない。委譲先の成果は自分で検証する。
- セッションは作業の区切りで替える：1つのタスク（`tasks/<id>`）かマイルストーンの1工程が終わったとき、または文脈が約20万トークンを超えたとき（目安）。替える前に `tasks/<id>/progress.md` の「未解決」と「次の一手」を最新にし、新しいセッションは `/dev-cycle <id> resume` か、その `progress.md` を読んで始める。
- Gemini のセカンドオピニオンとレッドチームは、ユーザーの指示（2026-11-28「Gemini相談は今はなしで」）で止めている。再開はユーザーの指示で行う。止めている間も、新しい設計では「既存のコードに一番無難になじむ案」だけで決めず、代わりの案を1つ以上並べて比べ、`progress.md` に採った理由を書く。
- 繰り返し起きた問題・成功した手順は、AGENTS.md（ルール）か `.claude/skills/`（手順）に反映し、`tasks/<id>/progress.md` に反映したことを書く。
