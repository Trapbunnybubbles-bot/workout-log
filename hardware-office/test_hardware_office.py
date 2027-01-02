"""Run with: python3 -m unittest (from this folder)"""
import json
import tempfile
import threading
import time
import unittest
import urllib.error
import urllib.request
from datetime import datetime, timezone
from http.server import ThreadingHTTPServer
from pathlib import Path

from hardware_office import Office, make_handler


def iso(ago):
    return datetime.fromtimestamp(time.time() - ago, timezone.utc).isoformat().replace("+00:00", "Z")


def user(ago, content):
    return {"type": "user", "timestamp": iso(ago), "cwd": "C:\\work\\board", "message": {"content": content}}


def says(ago, text, **extra):
    return dict({"type": "assistant", "timestamp": iso(ago),
                 "message": {"content": [{"type": "text", "text": text}], "stop_reason": "end_turn"}}, **extra)


def uses(ago, tool, tool_id="a"):
    return {"type": "assistant", "timestamp": iso(ago), "message": {"stop_reason": "tool_use", "content": [
        {"type": "tool_use", "id": tool_id, "name": tool, "input": {"file_path": "C:\\work\\y.json"}}]}}


class Transcripts(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.dir = self.root / "projects/p/s/subagents"
        self.dir.mkdir(parents=True)

    def write(self, *records, agent="hardware-team:bom"):
        (self.dir / "agent-1.meta.json").write_text(json.dumps({"agentType": agent, "description": "Task"}))
        lines = "".join(json.dumps(r) + "\n" for r in records)
        (self.dir / "agent-1.jsonl").write_text(lines + '{"type":"assis')   # last line half written

    def check(self, state, *records):
        self.write(*records)
        run = Office(self.root).overview()["agents"]["bom"][0]
        self.assertEqual(run["state"], state, run)
        return run

    def test_working(self):
        run = self.check("working", user(20, "go"), uses(5, "Edit"))
        self.assertEqual((run["note"], run["project"]), ("Editing y.json", "board"))

    def test_quiet_depends_on_tool(self):
        self.check("quiet", user(200, "go"), uses(100, "Edit"))
        self.check("working", user(200, "go"), uses(100, "Bash"))

    def test_abandoned_and_interrupted(self):
        self.check("stopped", user(9999, "go"), uses(9000, "Bash"))
        self.check("stopped", user(9, "go"), uses(8, "Bash"), user(5, "[Request interrupted by user for tool use]"))

    def test_finished(self):
        self.check("done", user(9, "go"), says(5, "Report\n\n**Datasheet requests:** None."))

    def test_needs_you(self):
        self.check("needs", user(9, "go"), says(5, "Report\n\n## Datasheet requests\n\n1. TMP117 VIH"))
        self.check("needs", user(9, "go"), says(5, "Which package?"))
        self.check("needs", user(9, "go"), says(5, "API Error", isApiErrorMessage=True))

    def test_more_work_after_finishing(self):
        self.check("thinking", user(50, "go"), says(9, "Done."), user(3, "one more thing"))

    def test_reads_only_what_is_new(self):
        office = Office(self.root)
        self.write(user(9, "go"), uses(8, "Read"))
        office.overview()
        self.write(user(9, "go"), uses(8, "Read"), says(1, "Done."))
        run = office.overview()["agents"]["bom"][0]
        self.assertEqual((run["state"], run["steps"]), ("done", 1))

    def test_ignores_other_agents(self):
        self.write(user(9, "go"), agent="Explore")
        self.assertFalse(any(Office(self.root).overview()["agents"].values()))


class Server(unittest.TestCase):
    def setUp(self):
        self.server = ThreadingHTTPServer(("127.0.0.1", 0), None)
        self.port = self.server.server_address[1]
        self.server.RequestHandlerClass = make_handler(Office("/nowhere"), self.port)
        threading.Thread(target=self.server.serve_forever, daemon=True).start()
        self.addCleanup(self.server.server_close)
        self.addCleanup(self.server.shutdown)

    def get(self, path, **headers):
        opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
        with opener.open(urllib.request.Request(f"http://127.0.0.1:{self.port}{path}", headers=headers)) as r:
            return json.load(r)

    def test_sample_day_is_separate_from_real_data(self):
        self.assertTrue(self.get("/api/office?demo")["demo"])
        self.assertNotIn("demo", self.get("/api/office"))

    def test_refuses_other_hosts(self):
        with self.assertRaises(urllib.error.HTTPError) as e:
            self.get("/api/office", Host="evil.example")
        self.assertEqual(e.exception.code, 403)
        e.exception.close()


if __name__ == "__main__":
    unittest.main()
