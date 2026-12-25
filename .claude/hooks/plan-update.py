#!/usr/bin/env python3
"""Claude Code hook: a plan session updates its plan before it asks or stops.

Usage (from .claude/settings.json, PreToolUse on AskUserQuestion and Stop):
    python3 "$CLAUDE_PROJECT_DIR/.claude/hooks/plan-update.py"
Test by hand:
    echo '{"hook_event_name":"Stop","transcript_path":"<session>.jsonl"}' | python3 .claude/hooks/plan-update.py

A session counts as a plan session when one of the user's prompts names a
plans/*.md file, or when the session has edited or written one. In such a
session (see CLAUDE.md, "Plans"):

- AskUserQuestion is refused unless a plans/*.md file changed after the user's
  last input (a prompt, or the answer to an earlier question).
- Stopping is refused when the turn used tools, or got an answer to a question,
  but no plans/*.md file changed after the user's last input (prompt or answer).
  A turn that only talks passes, and so does the
  second Stop after a refusal (stop_hook_active), so a session cannot loop.

"Changed" is the file's mtime, so edits made with Bash or tools/stage-edit.py
count too. The plans are those of the project and of the folder the session
works in, which can be a worktree with plans of its own. The hook never fails a session on its own errors: it lets it pass.
"""
import json
import os
import re
import sys
from datetime import datetime
from pathlib import Path

PLAN_RE = re.compile(r"plans/[\w.-]+\.md")
WRITE_TOOLS = {"Edit", "Write", "NotebookEdit", "MultiEdit"}


def ts(entry):
    t = entry.get("timestamp")
    if not t:
        return None
    try:
        return datetime.fromisoformat(t.replace("Z", "+00:00")).timestamp()
    except ValueError:
        return None


def blocks(entry):
    c = (entry.get("message") or {}).get("content")
    if isinstance(c, str):
        return [{"type": "text", "text": c}]
    return c if isinstance(c, list) else []


def scan(transcript):
    """Return (plan_session, last_input_time, tools_since_input)."""
    plan_session = False
    last_input = None
    tools_since = 0
    ask_ids = set()
    for line in open(transcript, encoding="utf-8"):
        try:
            e = json.loads(line)
        except ValueError:
            continue
        kind = e.get("type")
        if kind == "user" and not e.get("isMeta"):
            bl = blocks(e)
            results = [b for b in bl if b.get("type") == "tool_result"]
            if not results:
                text = " ".join(b.get("text", "") for b in bl if b.get("type") == "text")
                if text.strip():
                    if PLAN_RE.search(text):
                        plan_session = True
                    last_input, tools_since = ts(e), 0
            elif any(r.get("tool_use_id") in ask_ids for r in results):
                # an answer is input too, and one the plan must record
                last_input, tools_since = ts(e), 1
        elif kind == "assistant":
            for b in blocks(e):
                if b.get("type") != "tool_use":
                    continue
                tools_since += 1
                name, inp = b.get("name", ""), b.get("input") or {}
                if name == "AskUserQuestion":
                    ask_ids.add(b.get("id"))
                if name in WRITE_TOOLS and PLAN_RE.search(
                        str(inp.get("file_path") or inp.get("notebook_path") or "")):
                    plan_session = True
    return plan_session, last_input, tools_since


def plan_roots(cwd):
    """The project's folder and the checkout that CWD is in (a worktree)."""
    roots = {Path(d).resolve() for d in (os.environ.get("CLAUDE_PROJECT_DIR"),) if d}
    here = Path(cwd or ".").resolve()
    for folder in (here, *here.parents):
        if (folder / ".git").exists():  # a folder, or a worktree's file
            roots.add(folder)
            break
    return roots


def newest_plan_mtime(roots):
    times = [p.stat().st_mtime for root in roots for p in (root / "plans").glob("*.md")]
    return max(times, default=0.0)


REMINDER = (
    "Before asking or stopping, update the plan file (CLAUDE.md, 'Plans'): its status line and "
    "task table, what was done and checked since the last update, and the open question with its "
    "options, or the answer the user gave. No plans/*.md file has changed since the user's last input.")


def main():
    data = json.load(sys.stdin)
    event = data.get("hook_event_name")
    transcript = data.get("transcript_path")
    if not transcript or not os.path.exists(transcript):
        return
    if event == "Stop" and data.get("stop_hook_active"):
        return
    plan_session, last_input, tools_since = scan(transcript)
    if not plan_session or last_input is None:
        return
    if newest_plan_mtime(plan_roots(data.get("cwd"))) > last_input:
        return
    if event == "PreToolUse":
        print(json.dumps({"hookSpecificOutput": {
            "hookEventName": "PreToolUse",
            "permissionDecision": "deny",
            "permissionDecisionReason": REMINDER + " Update the plan, then ask again."}}))
    elif event == "Stop" and tools_since > 0:
        print(json.dumps({"decision": "block", "reason": REMINDER}))


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:  # never break a session because of this hook
        print(f"plan-update hook: {exc}", file=sys.stderr)
