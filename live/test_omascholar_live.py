"""Tests for omascholar-live, against a real server. Every name here is made up."""

import importlib.machinery
import importlib.util
import json
import os
import socket
import subprocess
import tempfile
import time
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
        self.serving = threading.Thread(target=self.server.serve_forever, daemon=True)
        self.serving.start()
        self.base = f"http://127.0.0.1:{self.server.server_address[1]}"

    def tearDown(self):
        self.server.shutdown()
        self.server.server_close()
        self.data.cleanup()

    def request(self, path, body=None, method=None, headers=None):
        data = None if body is None else json.dumps(body).encode()
        req = urllib.request.Request(self.base + path, data=data, method=method,
                                     headers={"Content-Type": "application/json", **(headers or {})})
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

    # Teacher notes

    def note(self, start, end, quote, text="Say more about this.", paper="abc123"):
        return self.request(f"/teacher/{self.room.key}/notes/{paper}",
                            {"start": start, "end": end, "quote": quote, "note": text})

    def student_notes(self, paper="abc123", code=None):
        return self.request(f"/notes/{code or self.room.code}/{paper}")

    def test_map_pos_keeps_notes_on_their_words(self):
        # "Kelp feeds otters." with a note on "feeds" (5..10)
        def moved(old, new):
            ops = live.diff_ops(old, new)
            start = live.map_pos(5, ops)
            return new[start:max(start, live.map_pos(10, ops, end=True))]
        old = "Kelp feeds otters."
        self.assertEqual(moved(old, "Giant kelp feeds otters."), "feeds")      # before
        self.assertEqual(moved(old, "Kelp feeds sea otters."), "feeds")        # after
        self.assertEqual(moved(old, "Kelp  feeds otters."), "feeds")           # right before
        self.assertEqual(moved(old, "Kelp feeds, otters."), "feeds")           # right after
        self.assertEqual(moved(old, "Kelp really feeds otters."), "feeds")
        self.assertEqual(moved(old, "Kelp fed otters."), "fed")                # rewritten inside
        self.assertEqual(moved(old, "Kelp otters."), "")                       # deleted

    def test_a_teacher_note_reaches_the_student_and_follows_the_words(self):
        self.share("Kelp feeds otters.")
        status, note = self.note(5, 10, "feeds", "Which otters? Name a species.")
        self.assertEqual(status, 201)
        self.assertEqual((note["start"], note["end"], note["quote"]), (5, 10, "feeds"))

        status, body = self.student_notes()
        self.assertEqual(status, 200)
        self.assertEqual(body["text"], live.hashlib.sha1(b"Kelp feeds otters.").hexdigest()[:16])
        [seen] = body["notes"]
        self.assertEqual((seen["note"], seen["start"], seen["end"]), ("Which otters? Name a species.", 5, 10))

        # The student keeps writing; the note stays on "feeds".
        self.share("Giant kelp feeds sea otters.")
        [seen] = self.student_notes()[1]["notes"]
        self.assertEqual("Giant kelp feeds sea otters."[seen["start"]:seen["end"]], "feeds")
        [paper] = self.request(f"/teacher/{self.room.key}/state")[1]["papers"]
        self.assertEqual(paper["notes"][0]["start"], seen["start"])

        # It's still there after the server restarts.
        room = live.Classes(self.data.name).by_code(self.room.code)
        [kept] = room.notes_for_student("abc123")["notes"]
        self.assertEqual((kept["start"], kept["end"]), (seen["start"], seen["end"]))

        # The teacher takes it back.
        url = f"/teacher/{self.room.key}/notes/abc123/{note['id']}"
        self.assertEqual(self.request(url, method="DELETE")[0], 204)
        self.assertEqual(self.student_notes()[1]["notes"], [])
        self.assertEqual(self.request(url, method="DELETE")[0], 404)

    def test_positions_count_like_the_browser_and_omascholar(self):
        # An emoji is one character to Python and two UTF-16 units to JS and Qt.
        self.share("Otters 🦦 eat urchins.")
        u16 = "Otters 🦦 eat urchins.".encode("utf-16-le")
        start = len("Otters 🦦 ".encode("utf-16-le")) // 2
        self.assertEqual(self.note(start, start + 3, "eat")[0], 201)
        [seen] = self.student_notes()[1]["notes"]
        self.assertEqual(u16[seen["start"] * 2:seen["end"] * 2].decode("utf-16-le"), "eat")
        self.share("Otters 🦦🦦 eat urchins.")
        [seen] = self.student_notes()[1]["notes"]
        u16 = "Otters 🦦🦦 eat urchins.".encode("utf-16-le")
        self.assertEqual(u16[seen["start"] * 2:seen["end"] * 2].decode("utf-16-le"), "eat")
        # Replay ops count the same way: applied in UTF-16, as the browser does.
        self.share("Otters 🦦🦦 eat sea urchins.")
        def units(text):
            raw = text.encode("utf-16-le")
            return [raw[i:i + 2] for i in range(0, len(raw), 2)]
        text = []
        for event in self.request(f"/teacher/{self.room.key}/history/abc123")[1]["events"]:
            for a, b, _, ins in sorted(event["ops"], key=lambda op: op[0], reverse=True):
                text[a:b] = units(ins)
        self.assertEqual(b"".join(text).decode("utf-16-le"), "Otters 🦦🦦 eat sea urchins.")

    def test_a_note_on_words_that_moved_is_refused(self):
        self.share("Kelp feeds otters.")
        self.assertEqual(self.note(0, 4, "Giant")[0], 409)
        self.assertEqual(self.note(5, 99, "feeds")[0], 409)
        self.assertEqual(self.note(5, 10, "feeds", text="  ")[0], 400)
        self.assertEqual(self.note(5, 10, "feeds", paper="nope")[0], 409)

    def test_only_the_teacher_writes_notes(self):
        self.share("Kelp feeds otters.")
        status = self.request(f"/teacher/not-the-key/notes/abc123",
                              {"start": 5, "end": 10, "quote": "feeds", "note": "Hi"})[0]
        self.assertEqual(status, 404)
        self.assertEqual(self.student_notes(code="NOPE99")[0], 404)
        self.assertEqual(self.student_notes(paper="unknown")[1], {"text": None, "notes": []})

    def test_the_teacher_page_hears_about_notes(self):
        self.share("Kelp feeds otters.")
        stream = urllib.request.urlopen(f"{self.base}/teacher/{self.room.key}/events", timeout=5)
        threading.Timer(0.2, lambda: self.note(5, 10, "feeds")).start()
        line = stream.readline()
        while not line.startswith(b"data: "):
            line = stream.readline()
        message = json.loads(line[6:])
        self.assertEqual(message["notes"], "abc123")
        self.assertEqual(message["list"][0]["quote"], "feeds")
        stream.close()

    # Omascholar Class: the teacher's home page

    def test_only_the_teachers_own_browser_is_local(self):
        self.assertTrue(live.is_local("127.0.0.1", "127.0.0.1:8765", 8765))
        self.assertTrue(live.is_local("::1", "localhost:8765", 8765))
        self.assertFalse(live.is_local("192.168.1.20", "127.0.0.1:8765", 8765))  # a student
        self.assertFalse(live.is_local("127.0.0.1", "evil.example:8765", 8765))  # DNS rebinding
        self.assertFalse(live.is_local("127.0.0.1", None, 8765))

    def test_the_home_page_lists_classes_on_this_laptop_only(self):
        status, page = self.request("/")
        self.assertEqual(status, 200)
        self.assertIn(b"Make class", page)
        status, home = self.request("/api/home")
        self.assertEqual(status, 200)
        [room] = home["classes"]
        self.assertEqual((room["course"], room["code"]), ("English 10", self.room.code))
        self.assertEqual(room["link"], f"/teacher/{self.room.key}/")
        self.assertIn(home["firewall"], ("open", "closed", "none"))
        # Reached by another name, it's not the teacher's own browser.
        self.assertEqual(self.request("/", headers={"Host": "evil.example"})[0], 404)
        self.assertEqual(self.request("/api/home", headers={"Host": "evil.example"})[0], 404)

    def test_a_teacher_makes_a_class_with_a_button(self):
        self.assertEqual(self.request("/api/classes", {"course": "History 9"})[0], 404)  # no page header
        page = {"X-Omascholar": "1"}
        self.assertEqual(self.request("/api/classes", {"course": "  "}, headers=page)[0], 400)
        self.assertEqual(self.request("/api/classes", {"course": "x" * 81}, headers=page)[0], 400)
        status, made = self.request("/api/classes", {"course": " History   9 "}, headers=page)
        self.assertEqual(status, 201)
        self.assertEqual(made["course"], "History 9")
        self.assertEqual(self.request(f"/class/{made['code']}"), (200, {"course": "History 9"}))
        self.assertEqual(self.request(made["link"] + "state")[0], 200)
        self.assertEqual(len(live.Classes(self.data.name).rooms), 2)  # kept

    def test_the_class_page_says_how_students_join(self):
        state = self.request(f"/teacher/{self.room.key}/state")[1]
        self.assertTrue(state["home"])
        address = live.lan_address()
        self.assertEqual(state["join"], address and f"{address}:{self.server.server_port}")

    def test_the_home_page_stops_the_server(self):
        self.assertEqual(self.request("/api/stop", {}, headers={"X-Omascholar": "1"})[0], 204)
        self.serving.join(5)
        self.assertFalse(self.serving.is_alive())


class LauncherTest(unittest.TestCase):
    """omascholar-class, with the password prompt, browser and notices stood in for."""

    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        root = Path(self.dir.name)
        self.data, self.bin, self.log = root / "data", root / "bin", root / "log"
        self.bin.mkdir()
        stubs = {
            "systemctl": "exit 0",                      # ufw is on
            "pkexec": f'echo "pkexec $*" >> {self.log}',
            "xdg-open": f'echo "open $*" >> {self.log}',
            "notify-send": f'echo "notice $*" >> {self.log}',
            "systemd-run": "exit 1",                    # so the server starts with setsid
        }
        for name, body in stubs.items():
            (self.bin / name).write_text(f"#!/bin/bash\n{body}\n")
            (self.bin / name).chmod(0o755)
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            self.port = probe.getsockname()[1]
        self.env = {**os.environ, "PATH": f"{self.bin}:{os.environ['PATH']}",
                    "OMASCHOLAR_LIVE_PORT": str(self.port), "OMASCHOLAR_LIVE_DATA": str(self.data)}

    def tearDown(self):
        req = urllib.request.Request(f"http://127.0.0.1:{self.port}/api/stop", data=b"{}",
                                     headers={"X-Omascholar": "1"})
        try:
            urllib.request.urlopen(req, timeout=5).close()
        except OSError:
            pass
        self.dir.cleanup()

    def launch(self):
        return subprocess.run([str(HERE / "omascholar-class")], env=self.env, timeout=30,
                              capture_output=True, text=True)

    def logged(self):
        deadline = time.time() + 5
        while time.time() < deadline:
            if self.log.exists() and "open " in self.log.read_text():
                break
            time.sleep(0.05)
        lines = self.log.read_text().splitlines()
        self.log.unlink()
        return lines

    def test_one_press_opens_the_firewall_starts_the_server_and_opens_the_page(self):
        self.assertEqual(self.launch().returncode, 0)
        self.assertEqual(self.logged(), [f"pkexec ufw allow {self.port}/tcp comment Omascholar Class",
                                         f"open http://127.0.0.1:{self.port}/"])
        with urllib.request.urlopen(f"http://127.0.0.1:{self.port}/api/home", timeout=5) as res:
            self.assertEqual(json.loads(res.read())["firewall"], "open")

        # The next time: no password, the same server, the page again.
        self.assertEqual(self.launch().returncode, 0)
        self.assertEqual(self.logged(), [f"open http://127.0.0.1:{self.port}/"])

    def test_a_refused_password_still_opens_the_page_and_says_why(self):
        (self.bin / "pkexec").write_text("#!/bin/bash\nexit 126\n")
        self.assertEqual(self.launch().returncode, 0)
        lines = self.logged()
        self.assertTrue(lines[0].startswith("notice ") and "Students can't reach" in lines[0])
        self.assertEqual(lines[-1], f"open http://127.0.0.1:{self.port}/")
        self.assertFalse((self.data / "firewall-open").exists())


if __name__ == "__main__":
    unittest.main()
