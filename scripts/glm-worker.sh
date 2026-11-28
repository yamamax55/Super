#!/usr/bin/env bash
# Run one task on a GLM worker: Claude Code backed by the Z.ai GLM Coding Plan (Linux version of g4exlike's glm-worker.ps1).
#
#   scripts/glm-worker.sh <task-id> [--read-only] [--model M] [--max-turns N] [--base REV] [--timeout MIN] [--extra-read DIR]
#
# The commander writes a self-contained request to tasks/<task-id>/worker-prompt.md first.
# Write mode (default): worktree work/glm/<task-id> on branch glm/<task-id> (from --base, default HEAD). The worker may edit files
#   there and run only the commands in scripts/glm-worker-preamble.md. It never commits or pushes; the commander reads the diff,
#   verifies it and commits.
# Read-only mode: runs in this checkout with Read, Glob and Grep only (default model glm-5.3-flash).
# --extra-read DIR lets the worker read another folder (for example the g4exlike checkout to copy from).
#
# The key comes from ZAI_API_KEY and goes only to the child process; it is never printed. The child starts from an empty
# environment (only PATH, locale, proxy and CA variables are kept), so it cannot reach the commander's plan or session.
# The JSON result is saved to work/glm/<task-id>.json; each run adds a line to work/glm/usage.tsv.
#
# Exit codes: 3 GLM unavailable (no key, less than 1,000 credits left in the 5-hour or weekly window, or a quota/rate refusal),
#             4 busy (5 runs already in progress from this checkout), 2 bad arguments, otherwise the worker's exit code.
set -u
usage() { sed -n '2,20p' "$0"; exit 2; }
[ $# -ge 1 ] || usage
task=$1; shift
[[ $task =~ ^[a-z0-9-]+$ ]] || { echo "bad task id: $task"; exit 2; }
readonly_mode=0; model=""; max_turns=80; base=HEAD; timeout_min=60; extra_read=""
while [ $# -gt 0 ]; do
  case $1 in
    --read-only) readonly_mode=1 ;;
    --model) model=$2; shift ;;
    --max-turns) max_turns=$2; shift ;;
    --base) base=$2; shift ;;
    --timeout) timeout_min=$2; shift ;;
    --extra-read) extra_read=$(cd "$2" && pwd); shift ;;
    *) usage ;;
  esac
  shift
done
[ -n "$model" ] || { [ $readonly_mode = 1 ] && model=glm-5.3-flash || model=glm-5.4; }

root=$(git rev-parse --show-toplevel)
prompt_file=$root/tasks/$task/worker-prompt.md
[ -f "$prompt_file" ] || { echo "missing $prompt_file"; exit 2; }
out_dir=$root/work/glm; run_dir=$out_dir/running; mkdir -p "$run_dir"
fallback() { echo "GLM_UNAVAILABLE: $1"; rm -f "$run_dir/$task.pid"; exit 3; }

[ -n "${ZAI_API_KEY:-}" ] || fallback "ZAI_API_KEY is not set"
quota() { curl -sS --max-time 30 -H "Authorization: $ZAI_API_KEY" https://api.z.ai/api/monitor/usage/quota/limit; }
read -r left5 week_before < <(quota | python3 -c '
import json,sys
try:
    d=json.load(sys.stdin)["data"]["limits"]; c={x["unit"]:x for x in d if x["type"]=="CREDIT_LIMIT"}
    print(c[3]["remaining"], c[6]["currentValue"])
except Exception: print("? ?")')
echo "quota: 5h remaining=$left5 week used=$week_before"
if [[ $left5 =~ ^[0-9]+$ ]] && [ "$left5" -lt 1000 ]; then fallback "less than 1000 credits left in the 5-hour window"; fi

# Concurrency: live pid markers.
alive=0
for m in "$run_dir"/*.pid; do
  [ -e "$m" ] || continue
  if kill -0 "$(cat "$m")" 2>/dev/null; then alive=$((alive+1)); [ "$(basename "$m" .pid)" = "$task" ] && { echo "task $task is already running"; exit 2; }
  else rm -f "$m"; fi
done
[ $alive -lt 5 ] || { echo "GLM_BUSY: $alive runs in progress"; exit 4; }
echo $$ > "$run_dir/$task.pid"

if [ $readonly_mode = 1 ]; then
  cwd=$root; perm=default; allowed='Read,Glob,Grep'; denied='Edit,Write,NotebookEdit,Bash,Agent,WebFetch,WebSearch'
else
  cwd=$out_dir/$task
  if [ ! -d "$cwd" ]; then git -C "$root" worktree add -q "$cwd" -b "glm/$task" "$base" || fallback "git worktree add failed"; fi
  perm=acceptEdits
  allowed='Read,Glob,Grep,Edit,Write,Bash(python3 scripts/check_docs.py),Bash(git status --short),Bash(git diff),Bash(g++ -std=c++17 -fsyntax-only:*),Bash(scripts/test-linux.sh:*),Bash(scripts/test-linux.sh)'
  denied='Agent,WebFetch,WebSearch,NotebookEdit,Bash(git commit:*),Bash(git push:*),Bash(git checkout:*),Bash(git switch:*),Bash(git worktree:*),Bash(git reset:*)'
fi
add_dir=(); [ -n "$extra_read" ] && add_dir=(--add-dir "$extra_read")

home=$out_dir/home; mkdir -p "$home"
keep=(PATH="$PATH" LANG=C.UTF-8 HOME="$home")
for v in HTTPS_PROXY https_proxy HTTP_PROXY http_proxy NO_PROXY no_proxy SSL_CERT_FILE NODE_EXTRA_CA_CERTS REQUESTS_CA_BUNDLE; do
  [ -n "${!v:-}" ] && keep+=("$v=${!v}")
done
result=$out_dir/$task.json
started=$(date '+%F %T'); t0=$(date +%s)
{ cat "$root/scripts/glm-worker-preamble.md"; echo; cat "$prompt_file"; } | (cd "$cwd" && env -i "${keep[@]}" \
  ANTHROPIC_BASE_URL=https://api.z.ai/api/anthropic ANTHROPIC_AUTH_TOKEN="$ZAI_API_KEY" \
  ANTHROPIC_DEFAULT_OPUS_MODEL="$model" ANTHROPIC_DEFAULT_SONNET_MODEL="$model" ANTHROPIC_DEFAULT_HAIKU_MODEL=glm-5.3-flash \
  API_TIMEOUT_MS=3000000 CLAUDE_CODE_DISABLE_NONESSENTIAL_TRAFFIC=1 DISABLE_TELEMETRY=1 CLAUDE_CONFIG_DIR="$home/.claude" \
  timeout "${timeout_min}m" claude -p --model "$model" --output-format json --max-turns "$max_turns" \
    --strict-mcp-config --setting-sources project,local --no-session-persistence --permission-mode "$perm" \
    --allowedTools "$allowed" --disallowedTools "$denied" "${add_dir[@]}") > "$result" 2> "$out_dir/$task.stderr"
code=$?
minutes=$(( ($(date +%s)-t0)/60 ))
echo "task=$task mode=$([ $readonly_mode = 1 ] && echo read-only || echo write) model=$model exit=$code minutes=$minutes"
echo "cwd=$cwd"; echo "result=$result"
[ -s "$out_dir/$task.stderr" ] && { echo "stderr:"; tail -20 "$out_dir/$task.stderr"; }
python3 - "$result" <<'PY'
import json,sys
try: j=json.load(open(sys.argv[1],encoding="utf-8"))
except Exception: print("Could not parse the JSON result; see the saved file."); sys.exit()
print(f"is_error={j.get('is_error')} turns={j.get('num_turns')} subtype={j.get('subtype')}")
print("--- report ---"); print(j.get("result",""))
PY
read -r _ week_after < <(quota | python3 -c '
import json,sys
try:
    d=json.load(sys.stdin)["data"]["limits"]; c={x["unit"]:x for x in d if x["type"]=="CREDIT_LIMIT"}
    print(c[3]["remaining"], c[6]["currentValue"])
except Exception: print("? ?")')
turns=$(python3 -c 'import json,sys;print(json.load(open(sys.argv[1])).get("num_turns","?"))' "$result" 2>/dev/null || echo '?')
ledger=$out_dir/usage.tsv
[ -f "$ledger" ] || printf 'start\tend\ttask\tmode\tmodel\tturns\tminutes\tweek_before\tweek_after\texit\n' > "$ledger"
printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$started" "$(date '+%F %T')" "$task" "$([ $readonly_mode = 1 ] && echo read-only || echo write)" \
  "$model" "$turns" "$minutes" "$week_before" "$week_after" "$code" >> "$ledger"
echo "week used: $week_before -> $week_after ledger=$ledger"
rm -f "$run_dir/$task.pid"
if [ $code -ne 0 ] && grep -qiE '429|1113|1302|1305|1308|rate limit|quota|Insufficient balance' "$result" "$out_dir/$task.stderr" 2>/dev/null; then
  fallback "the API refused the run for quota or rate limits"
fi
exit $code
