"""Run python coop/server/test_gateway.py <deck_coop_engine> against a real HTTP listener."""

from concurrent.futures import ThreadPoolExecutor
from http.client import HTTPConnection
import json
from pathlib import Path
import sys
import threading
import unittest

if __package__:
    from .gateway import ENGINE, Rooms, Server, origin
else:
    from gateway import ENGINE, Rooms, Server, origin


class GatewayTest(unittest.TestCase):
    def setUp(self):
        if not ENGINE.is_file():
            self.fail("Build deck_coop_engine and pass the executable path first")
        self.now = 1000
        self.rooms = Rooms([str(ENGINE)], clock=lambda: self.now)
        self.server = Server(("127.0.0.1", 0), self.rooms)
        self.thread = threading.Thread(target=self.server.serve_forever, args=(0.05,))
        self.thread.start()
        self.addCleanup(self.stop)

    def stop(self):
        self.server.shutdown()
        self.thread.join(timeout=5)
        self.server.server_close()

    def http(self, method, path, data=None, headers=None, status=200):
        conn = HTTPConnection(*self.server.server_address, timeout=12)
        try:
            body = json.dumps(data).encode() if isinstance(data, dict) else data
            conn.request(method, path, body, {"Content-Type": "application/json", **(headers or {})})
            response = conn.getresponse()
            payload = response.read()
            self.assertEqual(response.status, status, payload[:180])
            if response.headers.get_content_type() != "application/json":
                return payload
            self.assertEqual(response.headers.get("Cache-Control"), "no-store")
            result = json.loads(payload)
            self.assertEqual(result["ok"], status == 200)
            return result
        finally:
            conn.close()

    def api(self, op, auth=None, status=200, **data):
        return self.http("POST", "/api/" + op, {**(auth or {}), **data}, status=status)

    @staticmethod
    def auth(result):
        return {"code": result["code"], "token": result["token"]}

    def room(self, number=4, chapter=1):
        a = self.auth(self.api("create", name="旅人甲"))
        party = [a] + [self.auth(self.api("join", name="队友" + str(i), code=a["code"]))
                       for i in range(1, number)]
        self.api("start", a, seed="42", chapter=chapter)
        return party

    def parallel(self, args):
        barrier = threading.Barrier(len(args), timeout=5)

        def post(job):
            auth, data = job
            barrier.wait()
            return self.api("act", auth, **data)

        with ThreadPoolExecutor(len(args)) as executor:
            return list(executor.map(post, args))

    def action(self, auth, kind, index=-1, target=-1):
        s = self.api("state", auth)
        return dict(seq=s["nextSeq"], action=dict(kind=kind, index=index, target=target,
                                                   ticket=s["game"]["ticket"]))

    def test_request_boundaries(self):
        with self.assertRaises(OSError):
            with Server(self.server.server_address, Rooms([str(ENGINE)])):
                self.fail("A second process must not share the live gateway endpoint")
        self.assertIn(b"<!doctype html", self.http("GET", "/").lower())
        for path in ["/../server/room.py", "/%2e%2e/server/gateway.py",
                     "/%2e%2e/outside.json", "/art/..%5croom.py", "/.env", "/art/map4.png"]:
            self.http("GET", path, status=404)
        self.http("POST", "/api/create", dict(name="guest"), {"Origin": "http://foreign.invalid"}, 403)
        self.http("POST", "/api/create", dict(name="guest"), {"Sec-Fetch-Site": "cross-site"}, 403)
        self.http("POST", "/api/create", b"{}", {"Content-Type": "text/plain"}, 415)
        self.http("POST", "/api/create", b"{", status=400)
        self.http("POST", "/api/create", b"x" * 4097, status=413)
        self.api("create", status=400, name=" \n")
        self.api("create", status=400, name="x" * 17)
        self.server.public_origin = origin("https://game.example.org")
        self.http("POST", "/api/create", dict(name="guest"),
                  {"Origin": "https://game.example.org", "Host": "internal:8765"})
        self.http("POST", "/api/create", dict(name="guest"),
                  {"Origin": "https://game.example.org.fake"}, 403)

    def test_lobby_and_auth(self):
        a = self.auth(self.api("create", name="A", password="山路"))
        self.api("start", a, 409)
        code = a["code"]
        self.api("join", status=403, code=code, name="B", password="x")
        self.api("join", status=409, code=code, name="a", password="山路")
        b, c, d = [self.auth(self.api("join", code=code.lower(), name=n, password="山路"))
                   for n in ("B", "C", "D")]
        self.api("join", status=409, name="E", code=code, password="山路")
        self.api("start", b, 403)
        self.api("state", status=401, token="forged", code=code)
        self.api("leave", a)
        self.api("state", a, 401)
        self.assertEqual(self.api("state", b)["host"], 0)
        self.assertEqual(self.api("state", c)["seat"], 1)
        self.assertEqual(self.api("state", d)["seat"], 2)
        self.api("start", b, 400, seed="42\nact 1 end 0 0 0 0")
        result = self.api("start", b, seed=42)
        self.assertEqual(result["seed"], "42")
        self.assertEqual(self.api("start", b, seed=77)["seed"], "42")
        self.assertEqual(self.http("POST", "/api/state", {"code": code},
                                   {"Authorization": "Bearer " + d["token"]})["seat"], 2)
        self.api("join", status=409, code=code, name="E")

    def test_concurrent_play_and_retries(self):
        party = self.room()
        host = party[0]
        opening = self.api("state", host)["game"]
        dest = opening["moves"][0]
        jobs = [(a, self.action(a, "move", dest)) for a in party]
        self.api("act", host, 400, **jobs[0][1], seat=1)
        self.api("act", host, 400, seq=1, action={"kind": "auto", "ticket": 1})
        self.api("act", host, 400, seq=1, action={"kind": "move", "index": True, "ticket": 1})
        self.api("act", host, 400, seq=1, action={"kind": "move", "index": dest, "seat": 2})
        self.api("act", host, 409, seq=5, action=jobs[0][1]["action"])
        # Simultaneous retry of the same envelope must not consume two actions.
        moves = self.parallel(jobs + [jobs[0]])
        self.assertTrue(all(r["nextSeq"] == 2 for r in moves))
        s = self.api("state", host)["game"]
        self.assertEqual((s["current"], s["ap"], s["revision"]), (dest, opening["ap"] - 1, 4))
        self.assertEqual(self.api("act", host, 409, seq=2,
                                  action=jobs[0][1]["action"])["reason"], "stale")
        if s["interactions"]:
            self.api("act", host, **self.action(host, "interact", s["interactions"][0]["id"]))
        cards = []
        for i, auth in enumerate(party):
            snap = self.api("state", auth)
            g = snap["game"]
            self.assertEqual((g["phase"], g["seat"]), ("battle", i))
            self.assertNotIn("views", snap)
            self.assertFalse(any("hand" in p or "deck" in p or "token" in p for p in g["players"]))
            self.assertFalse(any("token" in p for p in snap["players"]))
            self.assertEqual(snap["token"], auth["token"])
            card = next(it for it in g["hand"] if it["legal"])
            cards.append((auth, self.action(auth, "play", card["id"],
                                            0 if card["aim"] == "enemy" else -1)))
        results = self.parallel(cards + [cards[2]])
        final = self.api("state", host)["game"]
        self.assertEqual(final["revision"], g["revision"] + 4)
        self.assertEqual([p["handCount"] for p in final["players"]], [4] * 4)
        self.assertEqual({r["game"]["ticket"] for r in results if r["seat"] == 2},
                         {cards[2][1]["action"]["ticket"] + 1})
        for auth in party:
            self.assertEqual(self.api("state", auth)["game"]["enemies"], final["enemies"])
        responses = self.parallel([(a, self.action(a, "end")) for a in party])
        self.assertEqual(sorted(r["game"]["turn"] for r in responses), [1, 1, 1, 2])

    def test_reconnect_fallback_and_room_isolation(self):
        a, b = self.room(2)
        other, _ = self.room(2, chapter=3)
        self.api("state", status=401, code=other["code"], token=a["token"])
        self.api("auto", a, 409, seat=1, seq=1)
        self.now += 10
        self.api("state", b)
        self.now += 6
        s = self.api("state", b)
        self.assertFalse(s["players"][0]["online"])
        self.assertEqual(s["host"], 1)
        moved = self.api("auto", b, seat=0, seq=1)
        self.assertGreaterEqual(moved["game"]["votes"][0], 0)
        self.assertEqual(self.api("auto", b, seat=0, seq=1), moved)
        restored = self.api("state", a)
        self.assertEqual(restored["seat"], 0)
        self.assertTrue(restored["players"][0]["online"])
        self.api("auto", b, 409, seat=0, seq=2)
        self.api("leave", b)
        self.assertEqual(self.api("state", a)["host"], 0)
        self.assertEqual(self.api("state", b)["seat"], 1)
        self.assertEqual(self.api("state", other)["game"]["revision"], 0)
        self.now += 1801
        self.rooms.sweep()
        self.assertFalse(self.rooms.by_code)
        self.api("state", a, 404)

    def test_private_rewards_and_rejoin_map(self):
        party = self.room()
        host = party[0]
        initial = self.api("state", host)["game"]
        dest = initial["moves"][0]
        for a in party:
            s = self.api("act", a, **self.action(a, "move", dest))
        slot = s["game"]["interactions"][0]["id"]
        self.api("act", host, **self.action(host, "interact", slot))
        # Play ordinary cards through four authenticated connections. No engine test hooks.
        for step in range(120):
            i = step % 4
            snapshot = self.api("state", party[i])
            g = snapshot["game"]
            if g["phase"] != "battle":
                break
            if g["players"][i]["ended"]:
                continue
            valid = [c for c in g["hand"] if c["legal"]]
            if valid:
                card = next((c for c in valid if c["aim"] == "enemy"), valid[0])
                target = next(e["id"] for e in g["enemies"] if e["selectable"])
                action = dict(kind="play", index=card["id"],
                              target=target if card["aim"] == "enemy" else -1)
            else:
                action = dict(kind="end")
            self.api("act", party[i], seq=snapshot["nextSeq"], action=dict(action, ticket=g["ticket"]))
        self.assertEqual(g["phase"], "choice")
        jobs = []
        for i, a in enumerate(party):
            before = self.api("state", a)["game"]
            self.assertEqual(before["players"][i]["gold"],
                             initial["players"][i]["gold"] + before["loot"]["gold"])
            # Take the first, second, third reward respectively. The final player skips.
            jobs.append((a, self.action(a, "choice", before["choices"][i]["id"])))
        self.parallel(jobs + [jobs[1]])
        for i, a in enumerate(party):
            after = self.api("state", a)["game"]
            self.assertEqual((after["phase"], after["ap"], after["current"]), ("map", 9, dest))
            self.assertEqual(after["revision"], g["revision"] + 4)
            self.assertEqual(len(after["deck"]), len(initial["deck"]) + (i != 3))

    def test_child_failure_and_recovery(self):
        a, b = self.room(2)
        initial = self.api("state", a)
        beat = self.api("state", a, since=initial["revision"])
        self.assertTrue(beat["unchanged"])
        self.assertNotIn("game", beat)
        dest = initial["game"]["moves"][0]
        self.api("act", a, **self.action(a, "move", dest))
        changed = self.api("state", b, since=initial["revision"])
        self.assertEqual(changed["game"]["votes"][0], dest)
        game = self.rooms.by_code[a["code"]]
        game.engine.child.kill()
        game.engine.child.wait(timeout=3)
        envelope = self.action(b, "move", dest)
        self.api("act", b, 502, **envelope)
        restored = self.api("act", b, **envelope)
        self.assertEqual(restored["game"]["revision"], 2)
        self.assertEqual(restored["game"]["ap"], initial["game"]["ap"] - 1)


if __name__ == "__main__":
    if len(sys.argv) > 1 and not sys.argv[1].startswith("-"):
        ENGINE = Path(sys.argv.pop(1)).resolve()
    unittest.main()
