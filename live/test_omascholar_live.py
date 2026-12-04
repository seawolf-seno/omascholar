"""Tests for omascholar-live, against a real server. Every name here is made up."""

import importlib.machinery
import importlib.util
import json
import tempfile
import threading
import unittest
import urllib.error
import urllib.request
from http.server import ThreadingHTTPServer
from pathlib import Path

HERE = Path(__file__).resolve().parent
loader = importlib.machinery.SourceFileLoader("omascholar_live", str(HERE / "omascholar-live"))
spec = importlib.util.spec_from_loader("omascholar_live", loader)
live = importlib.util.module_from_spec(spec)
loader.exec_module(live)


class LiveServerTest(unittest.TestCase):
    def setUp(self):
        self.data = tempfile.TemporaryDirectory()
        self.classes = live.Classes(self.data.name)
        self.room = self.classes.add("English 10")
        self.server = ThreadingHTTPServer(("127.0.0.1", 0), live.handler_for(self.classes))
        self.server.daemon_threads = True
        threading.Thread(target=self.server.serve_forever, daemon=True).start()
        self.base = f"http://127.0.0.1:{self.server.server_address[1]}"

    def tearDown(self):
        self.server.shutdown()
        self.server.server_close()
        self.data.cleanup()

    def request(self, path, body=None):
        data = None if body is None else json.dumps(body).encode()
        req = urllib.request.Request(self.base + path, data=data,
                                     headers={"Content-Type": "application/json"})
        try:
            with urllib.request.urlopen(req, timeout=5) as res:
                raw = res.read()
                return res.status, json.loads(raw) if raw and res.headers["Content-Type"] == "application/json" else raw
        except urllib.error.HTTPError as error:
            error.close()
            return error.code, None

    def share(self, text, code=None, paper="abc123", student="Maya Okafor", title="Kelp"):
        return self.request(f"/share/{code or self.room.code}",
                            {"paper": paper, "student": student, "title": title, "text": text})

    def test_ops_round_trip(self):
        for old, new in [("", "Kelp."), ("Kelp is food.", "Kelp is good food!"), ("abc", "")]:
            self.assertEqual(live.apply_ops(old, live.diff_ops(old, new)), new)

    def test_students_check_the_class_code(self):
        self.assertEqual(self.request(f"/class/{self.room.code.lower()}"), (200, {"course": "English 10"}))
        self.assertEqual(self.request("/class/NOPE99")[0], 404)
        self.assertEqual(self.share("Kelp.", code="NOPE99")[0], 404)

    def test_the_teacher_sees_the_paper_and_its_history(self):
        self.assertEqual(self.share("Kelp forests")[0], 204)
        self.assertEqual(self.share("Kelp forests feed otters.")[0], 204)
        self.assertEqual(self.share("Kelp forests feed otters.")[0], 204)  # no change, no event
        status, state = self.request(f"/teacher/{self.room.key}/state")
        self.assertEqual(status, 200)
        self.assertEqual(state["course"], "English 10")
        [paper] = state["papers"]
        self.assertEqual((paper["student"], paper["text"], paper["words"]),
                         ("Maya Okafor", "Kelp forests feed otters.", 4))
        status, history = self.request(f"/teacher/{self.room.key}/history/abc123")
        self.assertEqual(len(history["events"]), 2)
        text = ""
        for event in history["events"]:
            text = live.apply_ops(text, event["ops"])
        self.assertEqual(text, "Kelp forests feed otters.")
        self.assertEqual(self.request(f"/teacher/{self.room.key}/")[0], 200)

    def test_a_wrong_teacher_key_sees_nothing(self):
        self.assertEqual(self.request("/teacher/not-the-key/state")[0], 404)

    def test_a_lot_of_text_at_once_is_noted_but_not_the_first_share(self):
        self.share("A whole paper brought in when sharing starts. " * 5)
        self.share("A whole paper brought in when sharing starts. " * 5 + "Typed.")
        self.share("A whole paper brought in when sharing starts. " * 5 + "Typed." + " Pasted words." * 10)
        events = self.request(f"/teacher/{self.room.key}/history/abc123")[1]["events"]
        self.assertEqual([e["large"] for e in events], [False, False, True])

    def test_bad_shares_are_refused(self):
        self.assertEqual(self.share("x", paper="../etc")[0], 400)
        self.assertEqual(self.share("x", student=" ")[0], 400)

    def test_history_survives_a_restart(self):
        self.share("Kelp.")
        self.share("Kelp forests.")
        again = live.Classes(self.data.name)
        room = again.by_code(self.room.code)
        self.assertEqual(room.state()["papers"][0]["text"], "Kelp forests.")
        self.assertEqual(len(room.history("abc123")["events"]), 2)

    def test_the_teacher_page_streams_changes(self):
        req = urllib.request.Request(f"{self.base}/teacher/{self.room.key}/events")
        stream = urllib.request.urlopen(req, timeout=5)
        threading.Timer(0.2, lambda: self.share("Kelp.")).start()
        line = stream.readline()
        while not line.startswith(b"data: "):
            line = stream.readline()
        message = json.loads(line[6:])
        self.assertEqual(message["paper"]["student"], "Maya Okafor")
        self.assertEqual(live.apply_ops("", message["ops"]), "Kelp.")
        stream.close()


if __name__ == "__main__":
    unittest.main()
