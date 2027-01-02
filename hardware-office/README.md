# Hardware Office

Shows the nine `hardware-team` Claude Code agents as employees in cubicles, live.
Click a desk for its current task, activity, files written and final report.

## Start it

- **Mac:** double-click `Hardware Office.command`
- **Windows:** double-click `Hardware Office.bat`
- **Anything:** `python3 hardware_office.py` (add `--demo` for a made-up sample day)

Needs Python 3.9 or later, nothing else. If a Mac blocks the double-click, run the
`python3` line in Terminal instead. It stops by itself 15 minutes after its window closes.

## What the desks mean

| Desk | Meaning |
|---|---|
| Working, Thinking | Running now |
| Gone quiet | No news for a while. It may be waiting for a permission prompt, which transcripts don't record |
| Needs you | Ended with an error, a question, or open datasheet requests |
| Finished | Done in the last 8 hours |
| Stopped | Interrupted, or silent for 45 minutes |
| Away | No recent work |

## Good to know

- It reads the transcripts Claude Code saves in `~/.claude/projects` and never changes them.
  Use `--claude-dir` if yours are elsewhere, such as inside WSL.
- Only agents run **on this computer** appear. Claude Code cloud sessions save theirs in the cloud.
- The page is served to this computer only, and nothing is sent anywhere.

Tests: `python3 -m unittest` in this folder.
