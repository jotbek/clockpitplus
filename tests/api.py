"""Exercise two local Clockpit+ simulator sessions without touching GPIO."""

import http.client
import json
import os
import secrets
import socket
import struct
import subprocess
import tempfile
import time
import unittest
import zlib
from contextlib import contextmanager
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
HOST = "127.0.0.1"
PROXY_ORIGIN = "https://clockpit.invalid"  # Header only, never contacted.
KEY = "X-Clockpit-Plus-Key"
BLACK = bytes(64 * 64 * 3)


class SimulatorAPI(unittest.TestCase):
    @contextmanager
    def simulator(self, directory, proxy=False, game=False):
        with socket.socket() as sock:
            sock.bind((HOST, 0))
            self.port = sock.getsockname()[1]
        self.origin = f"http://{HOST}:{self.port}"
        self.headers = {}
        self.settings = directory / "settings.json"
        env = os.environ.copy()
        env.pop("CLOCKPIT_TOKEN_FILE", None)
        env.pop("CLOCKPIT_ORIGIN", None)
        env.pop("CLOCKPIT_GAME_DIR", None)
        if game:
            env.update(CLOCKPIT_GAME_DIR=os.environ["CLOCKPIT_TEST_GAME"], STATE_DIRECTORY=str(directory))
        if proxy:
            self.origin = PROXY_ORIGIN
            token = directory / "token"
            self.headers[KEY] = secrets.token_hex(32)
            token.write_text(self.headers[KEY] + "\n", encoding="ascii")
            env.update(CLOCKPIT_TOKEN_FILE=str(token), CLOCKPIT_ORIGIN=self.origin)
        cmd = ["./build/clockpitplus", "--simulate", "--port", str(self.port),
               "--state", str(self.settings)]
        process = subprocess.Popen(cmd, cwd=ROOT, env=env)
        try:
            deadline = time.monotonic() + 20
            while True:
                if process.poll() is not None:
                    self.fail(f"Simulator exited during startup ({process.returncode})")
                try:
                    self.state()
                    break
                except ConnectionRefusedError:
                    if time.monotonic() >= deadline:
                        self.fail("Simulator did not become ready")
                    time.sleep(.05)
            yield
        finally:
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=8)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()
                    self.fail("Simulator did not stop on SIGTERM")
        self.assertEqual(process.returncode, 0, "Simulator shutdown")

    def request(self, path, payload=None, status=200, **overrides):
        headers = self.headers.copy()
        method = "GET" if payload is None else "POST"
        if method == "POST":
            headers.update({"Origin": self.origin, "Content-Type": "application/json"})
            if not isinstance(payload, bytes):
                payload = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        for key, value in overrides.items():
            if value is None:
                headers.pop(key, None)
            else:
                headers[key] = value
        conn = http.client.HTTPConnection(HOST, self.port, timeout=5)
        try:
            conn.request(method, path, payload, headers)
            response = conn.getresponse()
            body = response.read()
            self.assertEqual(response.status, status, f"{method} {path}: {body[:100]!r}")
            if response.getheader("Content-Type", "").startswith("application/json"):
                return json.loads(body)
            return body
        finally:
            conn.close()

    def state(self):
        return self.request("/api/state")

    def change(self, **settings):
        result = self.request("/api/set", settings)
        for field, value in settings.items():
            if field == "clock":
                for key, expected in value.items():
                    self.assertEqual(result[field][key], expected, "clock." + key)
            elif field != "action":
                self.assertEqual(result[field], value, field)
        return result

    def frame(self, path="/api/frame"):
        data = self.request(path)
        self.assertIsInstance(data, bytes)
        self.assertEqual(len(data), len(BLACK), path)
        return data

    def wait_frame(self, matches, description):
        # State changes are acknowledged before the rendering thread publishes.
        deadline = time.monotonic() + 3
        while time.monotonic() < deadline:
            frame = self.frame()
            if matches(frame):
                return frame
            time.sleep(.02)
        self.fail(f"Timed out waiting for {description}")

    def catalog(self):
        info = self.state()
        self.assertFalse(info["proxy"])
        self.assertEqual(info["classic_url"], "")
        self.assertEqual(info["stats"]["driver"], "Simulator")
        self.assertIsNone(info["stats"]["scan_hz"])
        self.assertIs(info["stats"]["panel_fault"], False)
        self.assertIs(info["stats"]["panel_waiting"], False)
        self.assertEqual(info["stats"]["scan_errors"], 0)
        self.assertIsNone(info["stats"]["input_v"])
        html = self.request("/")
        self.assertIn(b'<html lang="en">', html)
        self.assertIn(b'id="editClock"', html)
        self.assertIn(b'src="clock.js"', html)
        self.assertIn(b'id="openYouTube"', html)
        self.assertIn(b'src="youtube.js"', html)
        for path in ("/app.js", "/app.css", "/studio.js", "/youtube.js", "/media.js", "/clock.js"):
            self.assertTrue(self.request(path), path)
        modules = info["modules"]
        ids = {module["id"] for module in modules}
        self.assertEqual(len(ids), len(modules))
        actions = {module["action"] for module in modules}
        self.assertEqual(len(actions), len(ids))
        self.assertFalse(actions & {"", "prev", "next", "stop_studio", "restart"})
        self.assertGreaterEqual(len(ids), 35)
        self.assertTrue({"rush", "dragon", "express", "reactor", "pinball"}.issubset(ids))
        self.assertTrue({"eclipse","reef","skyline","koi","planet","clockwork","butterfly","lighthouse","solar"}.issubset(ids))
        self.request("/api/thumb/unknown", status=404)
        self.change(power=False)
        previous = self.wait_frame(lambda f: f == BLACK, "power off")
        for module in modules:
            name = module["id"]
            self.assertTrue(module["pl"] and module["en"], name)
            if name == "telemetry":
                self.assertEqual(module["pl"], "Device stats")
                self.assertEqual(module["en"], "Device stats")
            self.assertTrue(any(self.frame("/api/thumb/" + name)), name)
            self.assertEqual(self.change(id=name, paused=True)["effect_remaining_ms"], 0)
            previous = self.wait_frame(lambda f: f != previous and any(f), name)
            effect = module["effect"]
            self.assertTrue(effect["en"] and effect["pl"], name)
            self.assertGreaterEqual(effect["ms"], 4000)
            self.request("/api/set", {"action": sorted(actions - {module["action"]})[0]}, 400)
            self.assertEqual(self.state()["effect_remaining_ms"], 0)
            response = self.change(action=module["action"])
            self.assertEqual(response["effect_remaining_ms"], effect["ms"])
            self.assertEqual(response["id"], name)
        self.change(id="clock")
        self.assertEqual(self.change(action="next")["id"], modules[1]["id"])
        self.assertEqual(self.change(action="prev")["id"], "clock")

    def playback(self):
        self.change(id="rainbow")
        first = self.frame()
        second = self.wait_frame(lambda f: f != first, "first rainbow frame")
        self.wait_frame(lambda f: f != second, "rainbow motion")
        self.change(paused=True)
        time.sleep(.08)
        frozen = self.frame()
        time.sleep(.14)
        self.assertTrue(self.frame() == frozen, "Preview changed while paused")

        message = {"text": "ŁÓDŹ", "color": "#de8537", "duration": 10}
        self.assertGreater(self.request("/api/studio", message)["studio_remaining"], 0)
        ink = bytes.fromhex("de8537")
        text = self.wait_frame(lambda f: f != frozen and ink in f, "UTF-8 message")
        self.assertTrue(all(text[i:i+3] in (b"\x00\x00\x00", ink)
                            for i in range(0, len(text), 3)))
        for invalid in ({"text": ""}, {"text": "x"*97}, {"color": "#gg0000"},
                        {"duration": 4}, {"frames": []}):
            self.request("/api/studio", {**message, **invalid}, 400)
        self.assertTrue(self.frame() == text, "Invalid clip interrupted the message")
        self.assertEqual(self.change(action="stop_studio")["studio_remaining"], 0)
        self.wait_frame(lambda f: f == frozen, "message restore")

        # Asymmetric pixels detect a row/column swap or incorrect RGB order.
        images = [bytearray(BLACK), bytearray(BLACK)]
        images[0][9:12] = bytes.fromhex("a020f0")
        images[1][-12:-9] = bytes.fromhex("c8ff08")
        pixels = {"frames": [image.hex() for image in images], "delay_ms": 180, "duration": 10}
        for invalid in ({"frames": ["abc"]}, {"frames": ["ff"*12287+"xz"]}, {"delay_ms": 0}):
            self.request("/api/studio", {**pixels, **invalid}, 400)
        self.request("/api/studio", pixels)
        for i in (0, 1, 0):
            self.wait_frame(lambda f: f == images[i], f"studio frame {i}")
        self.change(action="stop_studio")
        self.wait_frame(lambda f: f == frozen, "pixel restore")
        self.change(paused=False)
        self.wait_frame(lambda f: f != frozen, "resumed animation")

    def validation(self):
        self.assertEqual(self.change(id="santree")["id"], "santree")
        self.change(action="sparkle")
        self.request("/api/set", {"action": "portal"}, 400)
        expected = dict(id="maze", brightness=37, speed=1.75, rotation=270,
                        power=False, paused=True, overlay=True, slideshow=20,
                        auto_effect=30, effect_overrides={"solar": 0, "maze": 11}, aquarium_mix=False,
                        playlist=["maze", "aurora"], clock=self.state()["clock"], details=self.state()["details"])
        self.change(**expected)
        self.request("/api/state", status=403, Host="clockpit.invalid")
        for headers in ({"Origin": None}, {"Origin": PROXY_ORIGIN}, {"Content-Type": "text/plain"}):
            self.request("/api/set", {"brightness": 55}, 403, **headers)
        for invalid in (b"{", {}, {"id": "missing"}, {"id": "clock", "brightness": 511},
                        {"brightness": -1}, {"brightness": 256.5},
                        {"speed": .24}, {"speed": 3.01}, {"rotation": 45}, {"overlay": 1},
                        {"playlist": ["maze", "maze"]}, {"playlist": ["missing"]},
                        {"slideshow": 4}, {"action": "boost"}, {"action": "sparkle"}, {"unknown": True}):
            self.request("/api/set", invalid, 400)
        state = self.state()
        self.assertEqual({key: state[key] for key in expected}, expected)
        self.assertEqual(json.loads(self.settings.read_text(encoding="utf-8")),
                         {**expected, "weather_location": None})
        return expected

    def test_media(self):
        with tempfile.TemporaryDirectory(prefix="clockpit-media-") as temp:
            with self.simulator(Path(temp), proxy=True):
                start = "/api/media/start"
                chunk = "/api/media/chunk"
                finish = "/api/media/finish"
                cancel = "/api/media/cancel"
                binary = {"Content-Type": "application/octet-stream"}
                config = dict(frames=10, fps=5, duration=20)
                self.change(id="rainbow", paused=True)
                self.request("/api/studio", {"frames": [BLACK.hex()], "delay_ms": 200, "duration": 30})
                self.wait_frame(lambda f: f == BLACK, "prior clip")
                for bad in (dict(frames=0), dict(frames=301), dict(frames=151),
                            dict(duration=601), dict(duration=4), dict(fps=0), dict(fps=31),
                            dict(fps=2.5), dict(path="file")):
                    self.request(start, {**config, **bad}, 400)
                self.request(start, config, 403, Origin=None)
                self.request(start, b"test", 403, **binary)
                self.request(chunk, b"{}", 403)
                upload = self.request(start, config)
                self.assertEqual(upload["chunk"], 8)
                key = {"id": upload["id"]}
                rgb = [bytes([i, 0, 0]) * 4095 + bytes([i, 12, 19]) for i in range(10)]

                def packet(offset, frames):
                    return key["id"].encode() + offset.to_bytes(2, "big") + b"".join(frames)

                first = packet(0, rgb[:8])
                self.request(chunk, first, 403, **binary, Origin=None)
                self.request(chunk, first, 403, **binary, **{KEY: None})
                for invalid in (b"xx", first[:-1], packet(0, []), packet(0, rgb[:9]),
                                packet(1, rgb[:1]), packet(256, rgb[:1])):
                    self.request(chunk, invalid, 409, **binary)
                self.assertEqual(self.request(chunk, first, **binary)["received"], 8)
                self.request(chunk, first, 409, **binary)
                self.request(finish, key, 409)
                self.request(chunk, packet(8, rgb[:3]), 409, **binary)
                self.assertEqual(self.frame(), BLACK)
                self.assertEqual(self.request(chunk, packet(8, rgb[8:]), **binary)["received"], 10)
                self.assertEqual(self.frame(), BLACK)
                result = self.request(finish, key)
                self.assertEqual((result["studio_frames"], result["studio_fps"]), (10, 5))
                self.request(finish, key, 409)
                for i in (0, 2, 8, 0):
                    self.wait_frame(lambda f: f == rgb[i], "multi-chunk loop")
                stale = self.request(start, config)
                latest = self.request(start, config)
                self.request(cancel, {"id": stale["id"]}, 409)
                self.request(cancel, {"id": latest["id"]})
                self.request(finish, {"id": latest["id"]}, 409)
                self.assertEqual(self.state()["studio_frames"], 10)
                self.change(action="stop_studio")
                self.wait_frame(lambda f: f not in rgb and any(f), "scene restored")
                still = self.request(start, dict(frames=1, fps=1, duration=5))
                key = {"id": still["id"]}
                self.request(chunk, packet(0, rgb[:1]), **binary)
                self.change(id="tunnel")
                self.request(finish, key, 409)
                self.assertEqual(self.state()["studio_remaining"], 0)

    def test_preview_batches(self):
        with tempfile.TemporaryDirectory() as temp:
            with self.simulator(Path(temp), proxy=True):
                self.assertEqual(self.state()["preview_hz"], 25)
                self.request("/api/preview", status=403, **{KEY: None})
                for bad in ("-1", "3.5", "oops", "5x", "18446744073709551616"):
                    self.request("/api/preview?after=" + bad, status=400)
                self.change(id="clock", paused=True, clock={"face": "orbit"})
                time.sleep(.09)
                still = self.frame()
                self.assertEqual(len(still), 12288)
                self.assertEqual(self.request("/api/preview"), still)
                compressed = self.request("/api/preview?after=0&deflate=1")
                self.assertEqual(zlib.decompress(compressed), still)
                self.change(id="solar", paused=False)
                time.sleep(.09)
                conn = http.client.HTTPConnection(HOST, self.port, timeout=5)
                try:
                    conn.request("GET", "/api/preview", headers=self.headers)
                    reply = conn.getresponse()
                    self.assertEqual(reply.getheader("X-Preview-Reset"), "1")
                    cursor = int(reply.getheader("X-Preview-Sequence"))
                    self.assertEqual(len(reply.read()), 12288)
                finally:
                    conn.close()
                time.sleep(.16)
                batch = self.request(f"/api/preview?after={cursor}")
                self.assertEqual(len(batch) % 12288, 0)
                self.assertTrue(2 <= len(batch) // 12288 <= 8)
                self.assertNotEqual(batch[:12288], batch[-12288:])
                self.change(power=False)
                self.wait_frame(lambda rgb: rgb == BLACK, "black after power off")
                self.assertEqual(self.request(f"/api/preview?after={cursor}"), BLACK)

    def test_atlas(self):
        path, frame = "/api/atlas", "/api/atlas/frame"
        binary = {"Content-Type": "application/octet-stream"}
        start = {"op": "start"}
        with tempfile.TemporaryDirectory(prefix="clockpit-atlas-") as temp:
            with self.simulator(Path(temp)):
                self.request(path, start, 409)
                self.request(path, start, 403, Origin=None)
                self.request(path, {"op": "url", "url": "https://example.com"}, 400)
                self.change(id="aurora", paused=True, overlay=True)
                self.request(path, start, 409)
                self.change(paused=False)
                before = self.settings.read_bytes()
                owner = self.request(path, start)
                self.assertEqual(len(owner["id"]), 32)
                self.request(path, start, 409)
                self.assertNotIn(owner["id"], json.dumps(self.state()))
                self.request(path, dict(owner, op="pin"), 409)
                self.request(path, {"op": "keep", "id": "bad"}, 409)
                self.request(path, dict(owner, op="keep"))
                rgb = bytes(i % 191 for i in range(len(BLACK)))
                header = owner["id"].encode() + (5).to_bytes(4, "big")
                packet = header + rgb
                self.request(frame, packet, 403)
                self.request(frame, packet, 403, Origin=None, **binary)
                self.request(frame, packet[:-1], 409, **binary)
                self.request(frame, packet+b"x", 409, **binary)
                self.assertEqual(self.request(frame, packet, **binary), {"seq": 5})
                self.request(frame, packet, 409, **binary)
                self.request(frame, header[:32] + (4).to_bytes(4, "big") + rgb, 409, **binary)
                self.wait_frame(lambda f: f == rgb, "live map")
                self.request(path, dict(owner, op="pin"))
                self.assertEqual(self.state()["atlas"], {"live": False, "pinned": True})
                self.assertEqual(self.frame(), rgb)
                other = self.request(path, start)
                self.request(path, dict(owner, op="close"), 409)
                self.request(path, dict(other, op="close"))
                self.assertEqual(before, self.settings.read_bytes())
                self.assertEqual(self.frame(), rgb)
                self.change(action="restart")
                self.assertFalse(self.state()["atlas"]["pinned"])
                self.wait_frame(lambda f: f != rgb and f != BLACK, "offline tour")
                new = self.request(path, start)
                self.change(id="clock")
                self.request(path, dict(new, op="keep"), 409)
                self.request(frame, new["id"].encode()+packet[32:], 409, **binary)
                self.assertEqual(self.state()["id"], "clock")

    def test_aquarium(self):
        with tempfile.TemporaryDirectory(prefix="clockpit-aquarium-") as temp:
            path = Path(temp)
            with self.simulator(path):
                self.assertIs(self.state()["aquarium_mix"], True)
                self.change(id="clockwork", aquarium_mix=False, auto_effect=10)
                for bad in (None, "no", 1, []):
                    self.request("/api/set", {"aquarium_mix": bad}, 400)
                for action in ("pearl", "feed", "turtles", "jellies", "shark"):
                    response = self.change(action=action)
                    self.assertEqual(response["aquarium_event"], action)
                    self.assertGreater(response["effect_remaining_ms"], 0)
                    self.assertGreater(response["auto_remaining_ms"], 9000)
                self.assertNotIn("aquarium_event", self.change(id="clock"))
                for action in ("pearl", "feed", "turtles", "jellies", "shark"):
                    self.request("/api/set", {"action": action}, 400)
                self.assertEqual(self.state()["id"], "clock")
            with self.simulator(path):
                self.assertIs(self.state()["aquarium_mix"], False)
                self.assertNotIn("aquarium_event", self.state())

    def test_pond(self):
        with tempfile.TemporaryDirectory(prefix="clockpit-pond-") as temp:
            with self.simulator(Path(temp)):
                self.change(id="koi", auto_effect=30)
                self.assertNotIn("pond_event", self.state())
                for action in ("dragonfly", "frog", "fry", "moonlight", "feed"):
                    response = self.change(action=action)
                    self.assertEqual(response["pond_event"], action)
                    self.assertNotIn("aquarium_event", response)
                    self.assertGreater(response["auto_remaining_ms"], 29000)
                for rotation in (0, 90, 180, 270):
                    response = self.request("/api/set", {"rotation": rotation, "action": "feed", "bait": [0, 63]})
                    self.assertEqual(response["rotation"], rotation)
                    self.assertEqual(response["pond_event"], "feed")
                    self.assertNotIn("bait", response)
                for bad in (None, {}, [5], [1, 2, 3], [7, -1], [64, 12], [1.5, 23], [2, True]):
                    self.request("/api/set", {"action": "feed", "bait": bad}, 400)
                self.request("/api/set", {"action": "frog", "bait": [12, 57]}, 400)
                self.request("/api/set", {"action": "shark"}, 400)
                self.assertNotIn("pond_event", self.change(id="clockwork"))
                for invalid in ({"action": "fry"}, {"action": "feed", "bait": [0, 63]}):
                    self.request("/api/set", invalid, 400)
                self.assertEqual(self.change(action="feed")["aquarium_event"], "feed")

    def test_dragon_focus(self):
        with tempfile.TemporaryDirectory(prefix="clockpit-focus-") as temp:
            with self.simulator(Path(temp)):
                self.change(id="dragon")
                for rotation in (0, 90, 180, 270):
                    r = self.request("/api/set", {"action": "firebreath", "rotation": rotation, "focus": [1, 62]})
                    self.assertEqual(r["rotation"], rotation)
                    self.assertGreater(r["effect_remaining_ms"], 0)
                    self.assertNotIn("focus", r)
                for bad in (None, {}, [5], [1, 2, 3], [7, -1], [64, 12], [1.5, 23], [2, True]):
                    self.request("/api/set", {"action": "firebreath", "focus": bad}, 400)
                self.request("/api/set", {"action": "firebreath", "bait": [2, 3]}, 400)
                self.request("/api/set", {"focus": [2, 3]}, 400)
                self.change(id="koi")
                self.request("/api/set", {"action": "feed", "focus": [9, 3]}, 400)
                self.request("/api/set", {"action": "feed", "focus": [9, 3], "bait": [5, 9]}, 400)
                self.request("/api/set", {"action": "firebreath", "focus": [2, 9]}, 400)

    def test_auto_effects(self):
        with tempfile.TemporaryDirectory(prefix="clockpit-api-") as temp:
            path = Path(temp)
            with self.simulator(path):
                initial = self.state()
                self.assertEqual((initial["auto_effect"], initial["effect_overrides"]), (0, {}))
                for bad in (-1, 1, 4, 3601, 5.1, "10", True, None):
                    self.request("/api/set", {"auto_effect": bad}, 400)
                    self.request("/api/set", {"effect_overrides": {"clock": bad}}, 400)
                for bad in ({"invalid": 5}, [], None, 100):
                    self.request("/api/set", {"effect_overrides": bad}, 400)
                self.assertEqual(self.state()["auto_effect"], 0)
                self.change(id="clock", auto_effect=30, effect_overrides={"clock": 0, "solar": 5})
                self.assertEqual(self.state()["auto_remaining_ms"], 0)
                self.assertEqual(self.change(id="solar", paused=True)["auto_remaining_ms"], 5000)
            with self.simulator(path):
                s = self.state()
                self.assertEqual((s["auto_effect"], s["effect_overrides"]), (30, {"clock": 0, "solar": 5}))
                self.assertEqual(self.change(effect_overrides={})["auto_remaining_ms"], 30000)
                self.assertEqual(self.change(auto_effect=3600)["auto_remaining_ms"], 3600000)

    def test_extended_brightness(self):
        with tempfile.TemporaryDirectory(prefix="clockpit-api-") as temp:
            directory = Path(temp)
            with self.simulator(directory):
                self.assertEqual(self.state()["brightness_max"], 510)
                self.change(power=False)
                self.wait_frame(lambda f: f == BLACK, "black before brightness test")
                self.change(id="rainbow", paused=True)
                frame = self.wait_frame(any, "rainbow")
                for level in (0, 39, 255, 256, 383, 510):
                    self.change(brightness=level)
                    self.assertEqual(self.state()["brightness"], level)
                    self.wait_frame(lambda f: f == frame, "unscaled RGB preview")
            with self.simulator(directory):
                self.assertEqual(self.state()["brightness"], 510)

    def test_calendar_and_weather(self):
        with tempfile.TemporaryDirectory(prefix="clockpit-api-") as temp:
            directory = Path(temp)
            saved = directory / "settings.json"
            # Start paused in this scene. A selection response alone does
            # not mean the display thread has published its first frame.
            saved.write_text('{"id":"butterfly","paused":true,"overlay":false}', encoding="ascii")
            with self.simulator(directory):
                s = self.state()
                base = self.wait_frame(any, "scene before widgets")
                self.assertEqual(s["weather"], {"name": "", "status": "off"})
                self.assertFalse(s["details"]["date"]["enabled"])
                self.assertTrue(s["details"]["date"]["face"])
                old = saved.read_bytes()
                style = dict(layer="weather", overlay=False, details={"weather": {"enabled": True}})
                reading = {"weather_code": 71, "temperature_2m": -8, "is_day": 0, "time": int(time.time())}
                preview = self.request("/api/clock-preview", {**style, "sample": reading})
                self.assertEqual(len(preview), len(BLACK))
                self.assertNotEqual(base, preview)
                self.assertEqual(base, self.frame())
                self.assertEqual(saved.read_bytes(), old)
                for bad in [{"layer": "sun"}, {"sample": {}}, {"sample": {**reading, "time": 0}},
                            {"sample": {**reading, "weather_code": 101}}]:
                    self.request("/api/clock-preview", {**style, **bad}, 400)
                for bad in [{"format": "weekly"}, {"units": "K"}, {"date": {"x": -1}},
                            {"date": {"auto": 1}}, {"weather": {"size": 0}},
                            {"weather": {"opacity": 101}}, {"weather": {"remote": True}}]:
                    self.request("/api/set", {"details": bad, "brightness": 77}, 400)
                    self.request("/api/clock-preview", {**style, "details": bad}, 400)
                city = {"name": "Łódź, PL", "lat": 51.75932, "lon": 19.45618}
                for bad in [{}, {"name": "a"}, {**city, "name": "\n"}, {**city, "lon": 181},
                            {**city, "lat": -91}, {**city, "lon": "14"}, {**city, "url": "invalid"}]:
                    self.request("/api/set", {"weather_location": bad}, 400)
                self.assertEqual(saved.read_bytes(), old)
                # Leave weather off for this offline test, including on restart.
                fields = {"date": {"enabled": True, "auto": False, "x": 0, "y": 0},
                          "units": "F", "format": "mdy"}
                s = self.request("/api/set", {"details": fields, "weather_location": city})
                self.assertNotIn("weather_location", s)
                self.assertEqual(s["weather"], {"name": city["name"], "status": "off"})
                location = json.loads(saved.read_text())["weather_location"]
                self.assertEqual(location, {**city, "lat": 51.76, "lon": 19.46})
                self.wait_frame(lambda frame: frame != base, "date without time")
                self.request("/api/set", {"details": {"date": {"enabled": False}}})
                self.wait_frame(lambda frame: frame == base, "no stale date pixels")
            with self.simulator(directory):
                s = self.state()
                self.assertEqual(s["weather"]["name"], city["name"])
                self.assertEqual(s["details"]["format"], "mdy")
                self.assertEqual(s["details"]["units"], "F")
                s = self.request("/api/set", {"weather_location": None})
                self.assertEqual(s["weather"]["name"], "")
                self.assertNotIn(city["name"], saved.read_text())

    def test_clock_design(self):
        with tempfile.TemporaryDirectory(prefix="clockpit-api-") as temp:
            directory = Path(temp)
            # Migrate settings written before clock styles were added.
            path = directory / "settings.json"
            path.write_text('{"id":"rainbow","paused":true,"brightness":39}', encoding="ascii")
            with self.simulator(directory):
                initial = self.state()
                self.assertEqual(initial["id"], "rainbow")
                self.assertEqual(initial["brightness"], 39)
                self.assertEqual(initial["clock"]["layout"], "auto")
                self.assertEqual(initial["clock"]["face"], "horizon")
                self.assertFalse(initial["overlay"])
                base = self.wait_frame(any, "initial scene")
                saved = path.read_bytes()
                style = dict(layout="stacked", font="segment", size=2, x=100,
                             y=0, opacity=73, backdrop=42, face="horizon")
                preview = self.request("/api/clock-preview", style)
                self.assertEqual(len(preview), len(BLACK))
                self.assertNotEqual(preview, base)
                self.assertEqual(self.request("/api/clock-preview", {"opacity": 0}), base)
                self.assertEqual(self.frame(), base)
                self.assertEqual(path.read_bytes(), saved)
                self.assertEqual(self.state()["clock"], initial["clock"])
                for bad in (None, {}, {"size": 5}, {"size": True}, {"x": -1},
                            {"y": 101}, {"opacity": 50.5}, {"backdrop": -1},
                            {"layout": "cut"}, {"font": "missing"}, {"face": "other"},
                            {"face": True}, {"typo": 0}):
                    self.request("/api/set", {"clock": bad, "brightness": 77}, 400)
                    self.request("/api/clock-preview", json.dumps(bad).encode(), 400)
                self.assertEqual(path.read_bytes(), saved)
                self.request("/api/clock-preview", style, 403, Origin=None)
                self.assertEqual(self.change(clock=style, overlay=True)["clock"], style)
                self.wait_frame(lambda frame: frame == preview, "preview/paused panel parity")
                style.update(x=0, font="mono")
                self.assertEqual(self.change(clock={"x": 0, "font": "mono"})["clock"], style)
                self.change(overlay=False)
                self.wait_frame(lambda frame: frame == base, "remove overlay without trails")
                config = json.loads(path.read_text(encoding="utf-8"))
                self.assertEqual(config["positions"], {"rainbow": {"time": {"layout": "stacked", "x": 0, "y": 0}}})
                self.assertEqual(config["clock"], {**style, "layout": "auto", "x": 50, "y": 50})
            with self.simulator(directory):
                self.assertEqual(self.state()["clock"], style)
                self.assertEqual(self.state()["brightness"], 39)
                self.change(id="clock", paused=True)
                self.wait_frame(lambda frame: frame != base and any(frame), "standalone clock")
                self.change(clock={"opacity": 0})
                self.wait_frame(lambda frame: frame == BLACK, "fully transparent clock")
                self.change(clock={"opacity": 100})
                self.wait_frame(any, "visible standalone clock")
                faces = set()
                for face in ("horizon", "orbit", "classic", "metro"):
                    previous = path.read_bytes()
                    preview = self.request("/api/clock-preview", {"face": face})
                    self.assertEqual(path.read_bytes(), previous)
                    self.change(clock={"face": face})
                    self.wait_frame(lambda rgb: rgb == preview, "face preview matches paused panel")
                    faces.add(preview)
                self.assertEqual(len(faces), 4)
            with self.simulator(directory):
                shared = {**style, "opacity": 100, "face": "metro"}
                self.assertEqual(self.state()["clock"], {**shared, "layout": "auto", "x": 50, "y": 50})
                self.assertEqual(self.change(id="rainbow")["clock"], shared)

    def test_module_positions(self):
        with tempfile.TemporaryDirectory(prefix="clockpit-positions-") as temp:
            directory = Path(temp)
            path = directory / "settings.json"
            default = dict(time=dict(layout="inline", x=100, y=0),
                           date=dict(auto=False, x=6, y=95), weather=dict(auto=True, x=100, y=0))
            koi = dict(time=dict(layout="stacked", x=0, y=50),
                       date=dict(auto=False, x=98, y=100), weather=dict(auto=False, x=5, y=5))
            maze = dict(time=dict(layout="auto", x=100, y=0), date=dict(auto=True, x=6, y=95))
            # A pre-upgrade file can already contain custom global coordinates.
            path.write_text(json.dumps(dict(id="koi", paused=True, overlay=True,
                clock=default["time"], details={"date": {**default["date"], "enabled": True},
                                                "weather": default["weather"]})))

            def placement(s):
                return {layer: {k: (s["clock"] if layer == "time" else s["details"][layer])[k]
                                for k in values} for layer, values in default.items()}

            with self.simulator(directory):
                initial = self.state()
                self.assertEqual(initial["position_defaults"], default)
                self.assertEqual(initial["positions"], {})
                self.assertEqual(placement(initial), default)
                baseline = self.wait_frame(any, "old layout")
                draft = {**koi["time"], "position_module": "koi", "details": {
                    "date": koi["date"], "weather": koi["weather"]}}
                preview = self.request("/api/clock-preview", draft)
                self.assertNotEqual(baseline, preview)
                s = self.request("/api/set", {"clock": koi["time"], "details": draft["details"]})
                self.assertEqual(s["positions"], {"koi": koi})
                self.assertEqual(placement(s), koi)
                self.wait_frame(lambda rgb: rgb == preview, "saved placement matches the draft")
                self.assertEqual(self.request("/api/clock-preview", {"layer": "time"}), preview)
                s = self.request("/api/set", {"id": "maze", "paused": True, "clock": {"layout": "auto"},
                                              "details": {"date": {"auto": True}}})
                self.assertEqual(placement(s), {**default, **maze})
                self.assertEqual(s["positions"], {"koi": koi, "maze": maze})
                self.wait_frame(lambda rgb: rgb != preview, "second scene")
                original = self.frame()
                # Another controller or the slideshow advanced while the editor was open.
                offscreen = self.request("/api/clock-preview", {"position_module": "koi", "overlay": False,
                                                               "details": {"date": {"enabled": False}}})
                self.assertEqual(offscreen, self.frame("/api/thumb/koi"))
                self.assertEqual(self.frame(), original)
                s = self.request("/api/set", {"position_module": "koi", "details": {"date": default["date"]}})
                del koi["date"]
                self.assertEqual(s["id"], "maze")
                self.assertTrue(s["paused"])
                self.assertEqual(placement(s), {**default, **maze})
                self.assertEqual(s["positions"], {"koi": koi, "maze": maze})
                self.assertEqual(self.frame(), original)
                self.change(clock={"font": "segment", "opacity": 82})
                saved = path.read_bytes()
                for bad in [{"position_module": "missing", "clock": {"x": 1}},
                            {"position_module": "koi"}, {"positions": []},
                            {"position_module": "koi", "positions": {}, "clock": {"x": 10}},
                            {"positions": {"unknown": koi}}, {"positions": {"koi": {}}},
                            {"positions": {"koi": {"other": {}}}},
                            {"positions": {"koi": {"time": {"layout": "auto", "y": 10}}}},
                            {"positions": {"koi": {"date": {**default["date"], "auto": 0}}}},
                            {"positions": {"koi": {"time": {**default["time"], "layout": "other"}}}},
                            {"positions": {"koi": {"weather": {**default["weather"], "x": 101}}}},
                            {"positions": {"koi": {"date": {**default["date"], "enabled": False}}}}]:
                    self.request("/api/set", {**bad, "brightness": 77}, 400)
                self.request("/api/clock-preview", {"position_module": "missing"}, 400)
                self.assertEqual(path.read_bytes(), saved)
                self.assertEqual(self.state()["brightness"], initial["brightness"])
            with self.simulator(directory, proxy=True):
                s = self.state()
                self.assertEqual(s["positions"], {"koi": koi, "maze": maze})
                self.assertEqual(placement(s), {**default, **maze})
                self.assertEqual(placement(self.change(action="prev")), default)
                self.assertEqual(placement(self.change(action="next")), {**default, **maze})
                s = self.change(id="koi")
                self.assertEqual(placement(s), {**default, **koi})
                self.assertEqual(s["clock"]["font"], "segment")
                self.assertEqual(s["clock"]["opacity"], 82)
                self.assertEqual(placement(self.change(id="tunnel")), default)
                # Removing the last customization returns to inherited placement.
                s = self.request("/api/set", {"position_module": "koi", "clock": default["time"],
                                              "details": {"weather": default["weather"]}})
                self.assertEqual(s["positions"], {"maze": maze})
                self.assertEqual(self.request("/api/set", {"positions": {}})["positions"], {})
                restored = self.request("/api/set", json.loads(saved))
                self.assertEqual(restored["position_defaults"], default)
                self.assertEqual(restored["positions"], {"koi": koi, "maze": maze})
                self.assertEqual(placement(restored), {**default, **maze})

    def test_full_position_backup(self):
        with tempfile.TemporaryDirectory(prefix="clockpit-layouts-") as temp:
            directory = Path(temp)
            with self.simulator(directory):
                modules = self.state()["modules"]
                table = {}
                for i, m in enumerate(modules):
                    if m["group"] == "device":
                        continue
                    fields = {"time": dict(layout="inline", x=i + 1, y=100 - i)}
                    if m["id"] != "clock":
                        fields["date"] = dict(auto=False, x=100 - i, y=i + 2)
                        fields["weather"] = dict(auto=False, x=i + 3, y=0)
                    table[m["id"]] = fields
                result = self.request("/api/set", {"id": "koi", "positions": table})
                self.assertEqual(result["positions"], table)
                self.assertEqual(result["clock"]["x"], table["koi"]["time"]["x"])
                self.assertEqual(result["details"]["weather"]["x"], table["koi"]["weather"]["x"])
                previous = self.settings.read_bytes()
                self.request("/api/set", {"positions": {**table, "telemetry": table["koi"]}}, 400)
                self.assertEqual(previous, self.settings.read_bytes())
            with self.simulator(directory):
                self.assertEqual(self.state()["positions"], table)
                for module, layers in table.items():
                    s = self.change(id=module)
                    for layer, fields in layers.items():
                        style = s["clock"] if layer == "time" else s["details"][layer]
                        self.assertEqual({k: style[k] for k in fields}, fields, module)
                self.assertEqual(self.state()["positions"], table)

    def test_failed_save_keeps_playback_until_retry(self):
        with tempfile.TemporaryDirectory(prefix="clockpit-api-") as temp:
            # Missing parent reliably fails even when the tests run as root.
            directory = Path(temp) / "missing"
            with self.simulator(directory):
                before = self.request("/api/studio", {"text": "OK", "duration": 30})
                changes = {"id": "maze", "brightness": 37, "paused": True}
                self.request("/api/set", changes, 500)
                state = self.state()
                for key in changes:
                    self.assertEqual(state[key], before[key], key)
                self.assertGreater(state["studio_remaining"], 0)
                self.assertFalse(self.settings.exists())

                directory.mkdir()
                self.assertEqual(self.change(**changes)["studio_remaining"], 0)
                saved = json.loads(self.settings.read_text(encoding="utf-8"))
                for key, value in changes.items():
                    self.assertEqual(saved[key], value, key)

    def test_game_disabled(self):
        with tempfile.TemporaryDirectory() as tmp:
            with self.simulator(Path(tmp), proxy=True):
                self.assertEqual(self.state()["game"]["title"], "")
                self.request("/api/game", {"op": "start"}, 403, Origin=None)
                self.request("/api/game", {"op": "start"}, 404)
                self.request("/api/game", {"op": "start", "file": "other.wad"}, 400)
                self.request("/api/game", {"op": "stop", "id": "stale"}, 409)
                self.request("/api/game", {"op": "input", "id": "x"*512}, 400)

    @unittest.skipUnless(os.environ.get("CLOCKPIT_TEST_GAME"), "optional local game core and IWAD")
    def test_game_controller(self):
        with tempfile.TemporaryDirectory() as tmp:
            with self.simulator(Path(tmp), proxy=True, game=True):
                game = "/api/game"
                profile = self.change(id="clockwork", brightness=169, paused=True, slideshow=5,
                                      rotation=90, auto_effect=7, speed=1.5)
                baseline = self.settings.read_bytes()
                self.assertTrue(profile["game"]["title"])
                self.request(game, {"op": "start"}, 403, **{KEY: "no"})
                owner = self.request(game, {"op": "start"})
                self.assertEqual(owner["rate"], 16000)
                self.assertNotIn(owner["id"], json.dumps(self.state()))
                self.request(game, {"op": "start"}, 409)
                self.request(game, {"op": "stop", "id": "no"}, 409)
                data = dict(op="sync", id=owner["id"], seq=1, held=0, pressed=0,
                            paused=False, quality=1, sound=True, after=0)
                for bad in (dict(quality=3), dict(after=-1), dict(seq=False), dict(pressed=65536),
                            dict(turn=-101), dict(turn=101), dict(turn=True), dict(aim=65536),
                            dict(edges={}), dict(edges=[[1, 512]]), dict(seq=10, edges=[[2, 512]]*7),
                            dict(seq=5, edges=[[2, 0]]), dict(seq=7, edges=[[3, 65536]]),
                            dict(contrast=-1), dict(contrast=101), dict(contrast=True), dict(contrast=3, tone=1),
                            dict(framing=-1), dict(framing=3), dict(framing=1.5),
                            dict(held=-1), dict(sound="1"), dict(paused=1), dict(tone=3), dict(other=0)):
                    self.request(game, {**data, **bad}, 400)
                self.request(game, {**data, "id": "no"}, 409)
                deadline = time.monotonic() + 6
                unique, sound, cursor = set(), False, 0
                while time.monotonic() < deadline:
                    # Fire after the weapon has been raised, then turn.
                    data.update(held=0 if cursor < 12 else 1 << (9 if cursor < 56 else 7),
                                after=cursor, seq=data["seq"]+1)
                    payload = self.request(game, data)
                    magic, reset, cursor, samples, count, w, h = struct.unpack_from("<HHIHHHH", payload)
                    self.assertEqual((magic, w, h), (0x5043, 160, 100))
                    self.assertEqual(len(payload), 16+4*samples+count*(512+w*h))
                    self.assertLessEqual(count, 4)
                    sound |= any(payload[16:16+samples*4])
                    if cursor:
                        unique.add(zlib.crc32(self.frame()))
                    if cursor > 74 and sound and len(unique) >= 6:
                        break
                    time.sleep(.075)
                self.assertGreater(cursor, 74)
                self.assertTrue(sound)
                self.assertGreaterEqual(len(unique), 6)
                data.update(seq=data["seq"]+1, held=0, quality=2, sound=False, after=0)
                payload = self.request(game, data)
                self.assertEqual(struct.unpack_from("<HHHH", payload, 8), (0, 1, 320, 200))
                self.assertEqual(len(payload), 16+512+320*200)
                data.update(seq=data["seq"]+1, paused=True, quality=0)
                self.assertEqual(len(self.request(game, data)), 16)
                self.request(game, {**data, "op": "input", "seq": 1, "paused": False}, 204)
                time.sleep(.2)
                self.assertTrue(self.state()["game"]["paused"])
                stopped = self.frame()
                time.sleep(.2)
                self.assertEqual(stopped, self.frame())
                data.update(seq=data["seq"]+1, contrast=100)
                self.request(game, data)
                time.sleep(.09)
                self.assertNotEqual(stopped, self.frame())
                data.update(seq=data["seq"]+1, contrast=38)
                self.request(game, data)
                time.sleep(.09)
                self.assertEqual(stopped, self.frame())
                self.request(game, {"op": "stop", "id": owner["id"]}, 204)
                time.sleep(.18)
                self.assertFalse(self.state()["game"]["active"])
                self.assertEqual(baseline, self.settings.read_bytes())
                second = self.request(game, {"op": "start"})
                self.assertNotEqual(second["id"], owner["id"])
                self.request(game, data, 409)
                self.change(id="solar")
                self.assertFalse(self.state()["game"]["active"])
                time.sleep(.2)
                self.request(game, {"op": "start"})
                time.sleep(10.3)
                current = self.state()
                self.assertFalse(current["game"]["active"])
                self.assertEqual(current["id"], "solar")

    def test_api(self):
        with tempfile.TemporaryDirectory(prefix="clockpit-api-") as temp:
            directory = Path(temp)
            with self.simulator(directory):
                self.catalog()
                self.playback()
                expected = self.validation()
            with self.simulator(directory, proxy=True):
                state = self.state()
                self.assertTrue(state["proxy"])
                self.assertEqual(state["classic_url"], "/")
                self.assertEqual({key: state[key] for key in expected}, expected)
                self.request("/", status=403, **{KEY: None})
                self.request("/api/state", status=403, **{KEY: "x"*64})
                self.request("/api/set", {"power": True}, 403, Origin=None)
                self.request("/api/set", {"power": True}, 403, Origin="https://other.invalid")
                self.assertFalse(self.state()["power"])
                self.change(power=True)
                self.request("/api/logout", {}, 204)


    @unittest.skipUnless(os.environ.get("CLOCKPIT_TEST_GAME"), "optional local game core and IWAD")
    def test_game_stream(self):
        with tempfile.TemporaryDirectory() as tmp:
            with self.simulator(Path(tmp), proxy=True, game=True):
                path = "/api/game"
                owner = self.request(path, {"op": "start"})
                feed = dict(op="stream", id=owner["id"], after=0, quality=2, sound=True)
                self.request(path, {**feed, "id": "different"}, 409)
                self.request(path, {**feed, "id": "different"}, 403, **{KEY: "no"})
                for bad in (dict(after=-1), dict(quality=5), dict(sound="yes"), dict(held=1)):
                    self.request(path, {**feed, **bad}, 400)
                headers = {**self.headers, "Origin": self.origin, "Content-Type": "application/json"}
                conn = http.client.HTTPConnection(HOST, self.port, timeout=5)
                try:
                    conn.request("POST", path+"?deflate=1", json.dumps(feed), headers)
                    response = conn.getresponse()
                    self.assertEqual(response.status, 200)
                    self.assertEqual(response.getheader("X-Accel-Buffering"), "no")
                    self.assertEqual(response.getheader("Content-Encoding"), "deflate")
                    self.assertTrue(response.chunked)
                    codec, buf = zlib.decompressobj(), bytearray()

                    def read(n):
                        while len(buf) < n:
                            chunk = response.read1(65536)
                            self.assertTrue(chunk, "stream ended early")
                            buf.extend(codec.decompress(chunk))
                        data = bytes(buf[:n])
                        del buf[:n]
                        return data

                    ack, cursor, seen, detail, pcm = 0, 0, 0, 0, 0
                    for seq in range(1, 21):
                        self.request(path, dict(op="input", id=owner["id"], seq=seq, pressed=0,
                                                held=0, paused=False, contrast=35), 204)
                        length, _, ack, hp, armor, ammo, version = struct.unpack("<IHHhhhH", read(16))
                        self.assertEqual(version, 1)
                        self.assertLess(length, 144*1024)
                        frame = read(length)
                        magic, _, tick, samples, count, w, h = struct.unpack_from("<HHIHHHH", frame)
                        self.assertEqual(magic, 0x5043)
                        self.assertGreater(tick, cursor)
                        cursor = tick
                        self.assertIn(count, (0, 1))
                        self.assertEqual(length, 16+4*samples+count*(512+w*h))
                        if count:
                            self.assertEqual((w, h), (320, 200))
                            detail += 1
                        if samples:
                            pcm += 1
                        if hp > 0 and armor >= 0 and ammo >= 0:
                            seen += 1
                    self.assertGreater(ack, 0)
                    self.assertGreater(seen, 8)
                    self.assertGreater(detail, 2)
                    self.assertGreater(pcm, detail)
                    self.request(path, dict(op="stop", id=owner["id"]), 204)
                    codec.decompress(response.read())
                    self.assertTrue(codec.eof)
                finally:
                    conn.close()


if __name__ == "__main__":
    unittest.main()
