#!/usr/bin/env python3
"""Hardware Office: watch the hardware-team Claude Code agents at their desks.

Reads the transcripts Claude Code already saves on this computer. It never
writes to them, and the page is served to this computer only.
Needs Python 3.9 or later and nothing else.
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import threading
import time
import urllib.request
import webbrowser
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

PORT = 4519
HERE = Path(__file__).resolve().parent
ROLES = ("datasheet", "schematic-reviewer", "bom", "pcb-layout", "cad-designer",
         "firmware-interface", "firmware-developer", "bringup-test", "requirements-change")

# Seconds of silence before a run is called quiet, then abandoned. A transcript
# does not record permission prompts, so silence is the only sign of one.
QUIET_TOOL = 45         # most tools finish in seconds
QUIET_SLOW = 180        # commands, web pages and model replies can take minutes
ABANDONED = 45 * 60
SLOW_TOOLS = {"Bash", "PowerShell", "WebFetch", "WebSearch", "Agent", "Task"}
EXIT_AFTER = 15 * 60    # stop once no window has asked for news for this long


def role_of(agent_type):
    """'hardware-team:bom' or a copied 'bom' -> 'bom'; other agents -> None."""
    name = str(agent_type or "").rsplit(":", 1)[-1]
    return name if name in ROLES else None


def stamp(text):
    try:
        return datetime.fromisoformat(str(text).replace("Z", "+00:00")).timestamp()
    except ValueError:
        return None


def clip(text, n):
    text = " ".join(str(text).split())
    return text if len(text) <= n else text[: n - 1] + "…"


def describe(name, args):
    """A tool call in plain words."""
    args = args if isinstance(args, dict) else {}
    path = args.get("file_path") or args.get("notebook_path") or ""
    base = re.split(r"[\\/]", str(path))[-1]
    if name in ("Bash", "PowerShell"):
        return clip(args.get("description") or args.get("command") or "Running a command", 120)
    if name == "Read":
        return f"Reading {base}"
    if name in ("Write", "NotebookEdit"):
        return f"Writing {base}"
    if name == "Edit":
        return f"Editing {base}"
    if name in ("Grep", "Glob"):
        return clip(f"Searching files for {args.get('pattern', '')}", 120)
    if name == "WebSearch":
        return clip(f"Searching the web for {args.get('query', '')}", 120)
    if name == "WebFetch":
        return f"Reading {urlparse(str(args.get('url', ''))).netloc or 'a web page'}"
    return f"Using {name}"


def open_requests(report):
    """True if a report ends with datasheet requests that are still open."""
    parts = re.split(r"datasheet requests", report, flags=re.I)
    if len(parts) < 2:
        return False
    for line in parts[-1].splitlines():
        words = re.sub(r"^[\s*#:\-–—.\d)|]+|[\s*.:|]+$", "", line)
        if words:
            return not re.match(r"(none|no\b|n/?a\b|nothing)", words, re.I)
    return False


class Run:
    """One assignment: a single subagent transcript, read incrementally."""

    def __init__(self, meta_path, role, meta):
        self.path = meta_path.with_name(meta_path.name[: -len(".meta.json")] + ".jsonl")
        self.id = self.path.stem
        self.role = role
        self.task = clip(meta.get("description") or "Untitled task", 160)
        self.reset()

    def reset(self):
        self.offset = 0
        self.project = ""
        self.started = self.updated = None
        self.ended = None           # None while open, else done / error / stopped
        self.pending = {}           # tool_use id -> (tool name, description)
        self.steps = self.errors = 0
        self.log = []
        self.files = []
        self.report = ""

    def refresh(self):
        try:
            size = self.path.stat().st_size
            if size < self.offset:
                self.reset()
            if size == self.offset:
                return
            with open(self.path, "rb") as f:
                f.seek(self.offset)
                data = f.read()
        except OSError:
            return
        end = data.rfind(b"\n") + 1     # the last line may be half written
        self.offset += end
        for line in data[:end].splitlines():
            try:
                record = json.loads(line)
            except ValueError:
                continue
            if isinstance(record, dict) and record.get("type") in ("user", "assistant"):
                self.add(record)

    def note(self, when, kind, text):
        self.log.append({"t": when, "kind": kind, "text": text})
        del self.log[:-80]

    def add(self, record):
        when = stamp(record.get("timestamp")) or self.updated or time.time()
        message = record.get("message")
        message = message if isinstance(message, dict) else {}
        content = message.get("content")
        if isinstance(content, str):
            content = [{"type": "text", "text": content}]
        content = [b for b in content or [] if isinstance(b, dict)]
        if record.get("cwd") and not self.project:
            self.project = re.split(r"[\\/]", str(record["cwd"]).rstrip("\\/"))[-1]
        self.updated = when
        if record["type"] == "user":
            self.add_user(when, content)
        else:
            self.add_assistant(when, content, message, record)

    def add_user(self, when, content):
        results = [b for b in content if b.get("type") == "tool_result"]
        for block in results:
            _, text = self.pending.pop(block.get("tool_use_id"), ("", ""))
            if block.get("is_error"):
                self.errors += 1
                self.note(when, "error", f"Didn't work: {text or 'a step'}")
        text = " ".join(str(b.get("text", "")) for b in content if b.get("type") == "text")
        if "[Request interrupted by user" in text:
            self.ended = "stopped"
            self.pending.clear()
            self.note(when, "error", "You stopped this task")
        elif not results:
            if self.started is None or self.ended:    # first prompt, or sent more work
                self.note(when, "start", "Picked up more work" if self.started else "Started")
                self.started = when
            self.ended = None
            self.pending.clear()
        else:
            self.ended = None

    def add_assistant(self, when, content, message, record):
        self.started = self.started or when
        for block in content:
            if block.get("type") == "tool_use":
                name = str(block.get("name"))
                args = block.get("input")
                text = describe(name, args)
                self.pending[block.get("id")] = (name, text)
                self.steps += 1
                self.note(when, "tool", text)
                if name in ("Write", "Edit", "NotebookEdit") and isinstance(args, dict):
                    path = args.get("file_path") or args.get("notebook_path")
                    if path and path not in self.files:
                        self.files.append(path)
            elif block.get("type") == "text" and str(block.get("text", "")).strip():
                self.report = str(block["text"]).strip()
                self.note(when, "say", clip(self.report, 240))
        if record.get("isApiErrorMessage"):
            self.ended = "error"
        elif message.get("stop_reason") in ("end_turn", "stop_sequence", "max_tokens", "refusal"):
            self.ended = "done" if message["stop_reason"] in ("end_turn", "stop_sequence") else "error"
            self.pending.clear()
        else:
            self.ended = None

    def state(self, now):
        """(state, one plain sentence about it)"""
        if self.ended == "stopped":
            return "stopped", "You stopped this task"
        if self.ended == "error":
            return "needs", "Hit an error and couldn't finish"
        if self.ended == "done":
            if open_requests(self.report):
                return "needs", "Blocked until the datasheet agent answers a request"
            if self.report.rstrip(" *_").endswith("?"):
                return "needs", "Finished with a question for you"
            return "done", "Finished"
        quiet = now - (self.updated or now)
        if quiet > ABANDONED:
            return "stopped", "Left unfinished"
        if self.pending:
            name, text = list(self.pending.values())[-1]
            if quiet > (QUIET_SLOW if name in SLOW_TOOLS else QUIET_TOOL):
                return "quiet", f"No news since: {text}. It may be waiting for your permission"
            return "working", text
        if quiet > QUIET_SLOW:
            return "quiet", "No news for a while"
        return "thinking", "Thinking"

    def summary(self, now):
        state, note = self.state(now)
        return {"id": self.id, "role": self.role, "task": self.task, "project": self.project,
                "state": state, "note": note, "started": self.started, "updated": self.updated,
                "steps": self.steps, "errors": self.errors}

    def detail(self, now):
        return dict(self.summary(now), log=self.log, files=self.files,
                    report=self.report[:20000] if self.ended else "")


class Office:
    def __init__(self, claude_dir):
        self.projects = Path(claude_dir) / "projects"
        self.runs = {}              # meta path -> Run, or None for other agents
        self.lock = threading.Lock()

    def scan(self):
        for meta_path in self.projects.glob("*/*/subagents/**/agent-*.meta.json"):
            if meta_path not in self.runs:
                try:
                    meta = json.loads(meta_path.read_text("utf-8"))
                except (OSError, ValueError):
                    continue        # half written; try again next time
                role = role_of(meta.get("agentType")) if isinstance(meta, dict) else None
                self.runs[meta_path] = Run(meta_path, role, meta) if role else None
        found = [r for r in self.runs.values() if r]
        for run in found:
            run.refresh()
        return [r for r in found if r.updated]

    def overview(self):
        with self.lock:
            now = time.time()
            runs = sorted(self.scan(), key=lambda r: r.updated, reverse=True)
            out = {role: [] for role in ROLES}
            for run in runs:
                if len(out[run.role]) < 20:
                    out[run.role].append(run.summary(now))
            return {"now": now, "found": self.projects.is_dir(), "agents": out}

    def detail(self, run_id):
        with self.lock:
            for run in self.runs.values():
                if run and run.id == run_id:
                    run.refresh()
                    return run.detail(time.time())
        return None


class Demo:
    """A made-up day, so the office can be seen before any agent has run."""
    DAY = (  # role, state, minutes ago started, minutes ago updated, task, note, steps, errors
        ("datasheet", "working", 6, 0, "Extract TMP117 limits and registers", "Reading tmp117.pdf", 14, 0),
        ("schematic-reviewer", "needs", 32, 9, "Review the rev A netlist",
         "Blocked until the datasheet agent answers a request", 27, 1),
        ("bom", "done", 75, 52, "Check the BOM for 200 boards", "Finished", 41, 2),
        ("pcb-layout", "working", 18, 0, "Place the power section", "Run design rule check", 33, 0),
        ("cad-designer", "thinking", 4, 0, "Case for the sensor board", "Thinking", 6, 0),
        ("firmware-interface", "done", 130, 118, "Compare the netlist with pins.h", "Finished", 12, 0),
        ("firmware-developer", "quiet", 11, 3, "Log temperature every second",
         "No news since: Build the firmware. It may be waiting for your permission", 19, 1),
        ("bringup-test", "done", 3000, 2980, "Write the rev A bring-up plan", "Finished", 22, 0),
    )

    def overview(self):
        now = time.time()
        out = {role: [] for role in ROLES}
        for role, state, a, b, task, note, steps, errors in self.DAY:
            out[role].append({"id": "demo-" + role, "role": role, "task": task, "project": "sensor-board",
                              "state": state, "note": note, "started": now - a * 60,
                              "updated": now - b * 60, "steps": steps, "errors": errors})
        return {"now": now, "found": True, "demo": True, "agents": out}

    def detail(self, run_id):
        for runs in self.overview()["agents"].values():
            for run in runs:
                if run["id"] == run_id:
                    closed = run["state"] in ("done", "needs")
                    log = [{"t": run["started"], "kind": "start", "text": "Started"},
                           {"t": run["updated"], "kind": "say" if closed else "tool", "text": run["note"]}]
                    return dict(run, log=log, files=[],
                                report="Sample report. A real one appears here when an agent finishes." if closed else "")
        return None


def make_handler(office, port):
    demo = Demo()
    hosts = {f"127.0.0.1:{port}", f"localhost:{port}"}

    class Handler(BaseHTTPRequestHandler):
        last_seen = time.time()

        def log_message(self, *args):
            pass

        def reply(self, code, body, kind="application/json"):
            body = body if isinstance(body, bytes) else json.dumps(body).encode()
            self.send_response(code)
            self.send_header("Content-Type", kind + "; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.send_header("X-Content-Type-Options", "nosniff")
            self.send_header("Cross-Origin-Resource-Policy", "same-origin")
            self.send_header("Content-Security-Policy",
                             "default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; "
                             "img-src data:; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'")
            self.end_headers()
            self.wfile.write(body)

        def do_GET(self):
            # Another website must not be able to read transcripts through this port.
            if self.headers.get("Host") not in hosts:
                return self.reply(403, {"error": "wrong host"})
            Handler.last_seen = time.time()
            url = urlparse(self.path)
            query = parse_qs(url.query, keep_blank_values=True)
            source = demo if "demo" in query else office
            if url.path == "/":
                return self.reply(200, (HERE / "office.html").read_bytes(), "text/html")
            if url.path == "/api/ping":
                return self.reply(200, {"app": "hardware-office"})
            if url.path == "/api/office":
                return self.reply(200, source.overview())
            if url.path == "/api/run":
                found = source.detail(query.get("id", [""])[0])
                return self.reply(200 if found else 404, found or {"error": "not found"})
            self.reply(404, {"error": "not found"})

    return Handler


def already_running(port):
    try:
        opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
        with opener.open(f"http://127.0.0.1:{port}/api/ping", timeout=1) as r:
            return json.load(r).get("app") == "hardware-office"
    except (OSError, ValueError, AttributeError):
        return False


def open_window(url):
    """Open a plain app window with Chrome, Edge or Brave, else a browser tab."""
    if sys.platform == "darwin":
        options = [f"{root}/{a}.app/Contents/MacOS/{a}"
                   for root in ("/Applications", str(Path.home() / "Applications"))
                   for a in ("Google Chrome", "Microsoft Edge", "Brave Browser")]
    elif os.name == "nt":
        roots = [os.environ.get(v) for v in ("ProgramFiles", "ProgramFiles(x86)", "LocalAppData")]
        options = [os.path.join(r, *p) for p in (("Google", "Chrome", "Application", "chrome.exe"),
                                                 ("Microsoft", "Edge", "Application", "msedge.exe"))
                   for r in roots if r]
    else:
        options = [shutil.which(n) or "" for n in
                   ("google-chrome", "chromium", "chromium-browser", "microsoft-edge", "brave-browser")]
    for exe in options:
        if exe and os.path.isfile(exe):
            try:
                subprocess.Popen([exe, f"--app={url}", "--window-size=1280,900"],
                                 stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                return
            except OSError:
                continue
    webbrowser.open(url)


def main():
    p = argparse.ArgumentParser(description="Watch your hardware-team agents at their desks.")
    p.add_argument("--claude-dir", default=os.environ.get("CLAUDE_CONFIG_DIR") or str(Path.home() / ".claude"),
                   help="Claude Code's folder (default: ~/.claude)")
    p.add_argument("--port", type=int, default=PORT)
    p.add_argument("--demo", action="store_true", help="open on a made-up sample day")
    p.add_argument("--no-window", action="store_true", help="don't open a window")
    args = p.parse_args()
    url = f"http://127.0.0.1:{args.port}/" + ("?demo" if args.demo else "")

    if already_running(args.port):
        print("Hardware Office is already running; opening its window.")
        if not args.no_window:
            open_window(url)
        return
    handler = make_handler(Office(Path(args.claude_dir).expanduser()), args.port)
    ThreadingHTTPServer.allow_reuse_address = os.name != "nt"
    try:
        server = ThreadingHTTPServer(("127.0.0.1", args.port), handler)
    except OSError as e:
        sys.exit(f"Port {args.port} is in use by another program ({e}). Try --port {args.port + 1}")
    server.daemon_threads = True
    threading.Thread(target=server.serve_forever, daemon=True).start()
    print(f"Hardware Office is open at {url}\nClose this window or press Ctrl+C to stop it.")
    if not args.no_window:
        open_window(url)
    try:
        while time.time() - handler.last_seen < EXIT_AFTER:
            time.sleep(5)
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
