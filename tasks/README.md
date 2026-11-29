# tasks：タスク別の記録

複数ファイルにまたがる作業、中断・再開の可能性がある作業の記録置き場です。ルールの正本は `AGENTS.md` §5。

```
tasks/
  _template/            ひな形（コピーして使う）
  <task-id>/
    task.md             目的・完成条件・範囲・制約
    progress.md         作業場所・変更ファイル・工程・判断・未解決・次の一手
    checks.md           確認結果（版つき）・レビュー指摘と対応・未検証事項
    reviews/claude-*.md 独立レビュー（サブエージェント）の出力。
    worker-prompt.md    GLM の作業員への依頼文（AGENTS.md §8）。回さないタスクでは消す
    reports/<作業名>.md  作業者（サブエージェント・GLM の作業員）の最後の報告そのまま
```

## 始め方

```bash
cp -r tasks/_template tasks/<task-id>
```

Claude Code では `/dev-cycle <task-id> <依頼内容>` がこれを含めて実行します。

## 更新のタイミング
- 実装の区切り（1つの完成条件を満たした、方針を変えた）ごとに `progress.md`。
- 確認を実行するたびに `checks.md`（版を必ず書く）。
- 中断する前に `progress.md` の「次の一手」。

## 再開するとき
別セッションで次のように依頼します。

```
/dev-cycle <task-id> resume
```

スキルが使えない環境では次の文で十分です。

```
tasks/<task-id>/ の task.md・progress.md・checks.md を読み、git status と git log で実際のコードと照合してから、progress.md の「次の一手」から再開してください。記録とコードが食い違えばコードを正とし記録を直してください。版が変わった後の検証結果は再取得してください。
```

## 長時間タスク（/goal）

Claude Code の `/goal <条件>` は、毎ターン後に小さなモデルが「条件を満たしたか」を判定し、満たすまで作業を続けます。

- 条件は **実際の成果物と実行結果** で書く。判定モデルはツールを実行せず、会話に出た内容だけを見るので、Claude は判定に必要な証拠（Actions の run の結果、`git rev-parse HEAD`、checks.md の判定表）を会話に貼る。
- 例：
  ```
  /goal tasks/stockout-substitute/checks.md の「完成条件の判定（最終版）」がすべて「達成」で、その根拠の行の版が現在の git rev-parse HEAD と一致し、その版の Actions の run が全部緑であることを会話に示していること。必須条件が満たせないと判明したら、理由を progress.md に書いて停止する。
  ```
- `/goal` で状態確認、`/goal clear` で停止。
- **文章の停止条件はモデルの判断であり、厳密な上限ではない。** 回数・費用を厳密に制限したいときはヘッドレスで実行する：
  ```bash
  claude -p "/goal <条件>" --max-turns 40 --max-budget-usd 5 --permission-mode acceptEdits
  ```
  `--max-budget-usd` は API 呼び出しの推定費用に基づく上限で、Claude の定額プラン（Max）の利用枠に対して効くかは公式に明記されていない（未確認）。`--max-turns` は契約形態に関係なくターン数を制限する。
- 切り離せる長時間の独立タスクは、サブエージェントを worktree で分けて任せ（Agent ツールの `isolation: "worktree"`）、結果は Claude が検証する。
