"""Run from the repository root with a real LAN rules executable.

python -B coop/lan/acceptance/smoke.py out/coop/static/deck_lan_engine.exe
Supply --bind with a local IPv4 address to exercise that interface on this PC.
"""

import argparse
import ipaddress
import multiprocessing
from pathlib import Path
import socket
import sys
import time
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[3]))


def run_client(pipe):
    """Only the test driver uses the pipe. Peers communicate through the LAN API."""
    from coop.lan.net import Guest, Host
    from coop.server.room import Fault

    client = None
    try:
        while True:
            op, data = pipe.recv()
            if op == "stop":
                break
            try:
                if op == "host":
                    client = Host(*data)
                    result = (client.port, client.code)
                elif op == "join":
                    client = Guest(*data)
                    result = None
                elif op == "close":
                    client.close()
                    client = None
                    result = None
                else:
                    result = client.call(op, data)
            except Fault as exc:
                pipe.send(("fault", exc.payload["reason"]))
            except OSError as exc:
                pipe.send(("socket", str(exc)))
            else:
                pipe.send(("ok", result))
    finally:
        if client is not None:
            client.close()
        pipe.close()


class Rejected(Exception):
    pass


class Client:
    def __init__(self):
        context = multiprocessing.get_context("spawn")
        self.pipe, child = context.Pipe()
        self.process = context.Process(target=run_client, args=(child,))
        self.process.start()
        child.close()

    def send(self, op, data=None):
        self.pipe.send((op, data))

    def receive(self):
        if not self.pipe.poll(15):
            raise AssertionError(f"client {self.process.pid} did not respond")
        status, data = self.pipe.recv()
        if status == "fault":
            raise Rejected(data)
        if status == "socket":
            raise OSError(data)
        return data

    def call(self, op, data=None):
        self.send(op, data)
        return self.receive()

    def stop(self):
        try:
            if self.process.is_alive():
                self.send("stop")
            self.process.join(8)
        finally:
            self.pipe.close()
            if self.process.is_alive():
                self.process.terminate()
                self.process.join(5)
        if self.process.exitcode != 0:
            raise AssertionError(f"client {self.process.pid} failed to shut down cleanly")
        self.process.close()


def action(state, kind, **fields):
    return dict(seq=state["nextSeq"],
                action=dict(kind=kind, ticket=state["game"]["ticket"], **fields))


class LanTest(unittest.TestCase):
    def new_client(self):
        client = Client()
        self.addCleanup(client.stop)
        return client

    def setUp(self):
        self.host = self.new_client()
        self.port, self.code = self.host.call("host", (self.bind, 0, "房主", self.engine))
        self.party = [self.host]

    def join(self, name):
        guest = self.new_client()
        guest.call("join", (self.bind, self.port, self.code, name))
        self.party.append(guest)
        return guest

    def start(self, size):
        self.host.call("start", dict(chapter=1, seed=42))
        self.assertEqual(len({c.process.pid for c in self.party}), size)
        for i, client in enumerate(self.party):
            state = client.call("state")
            self.assertEqual((state["host"], state["seat"], state["game"]["seat"]), (0, i, i))
            self.assertEqual((state["chapter"], state["seed"], state["game"]["phase"]), (1, "42", "map"))
            self.assertEqual(len(state["game"]["players"]), size)
            self.assertEqual([p["online"] for p in state["players"]], [True] * size)

    def test_two_players_and_lobby(self):
        with self.assertRaisesRegex(Rejected, "^not_ready$"):
            self.host.call("start")
        wrong_code = ("A" if self.code[0] != "A" else "B") + self.code[1:]
        probe = self.new_client()
        with self.assertRaisesRegex(Rejected, "^room_not_found$"):
            probe.call("join", (self.bind, self.port, wrong_code, "旁观者"))
        probe.call("join", (self.bind, self.port, self.code, "临时队友"))
        self.assertTrue(probe.call("leave")["left"])
        probe.call("close")
        self.assertEqual(len(self.host.call("state")["players"]), 1)
        guest = self.join("队友甲")
        with self.assertRaisesRegex(Rejected, "^host_required$"):
            guest.call("start", dict(seed=42, chapter=1))
        self.assertFalse(self.host.call("state")["started"])
        self.start(2)

    def test_three_players_and_host_shutdown(self):
        watcher = self.join("队友甲")
        returning = self.join("队友乙")
        self.start(3)
        if self.heartbeat:
            self.check_reconnect(watcher, returning)
        self.host.call("close")
        for guest in self.party[1:]:
            with self.assertRaises((OSError, Rejected)):
                guest.call("state")
        with socket.socket() as sock:
            sock.settimeout(2)
            self.assertNotEqual(sock.connect_ex((self.bind, self.port)), 0)

    def check_reconnect(self, watcher, returning):
        from coop.server.room import HEARTBEAT

        before = returning.call("state")
        # A rejected operation drops the TCP connection but does not leave the room.
        with self.assertRaisesRegex(Rejected, "^host_required$"):
            returning.call("start")
        deadline = time.monotonic() + HEARTBEAT + 2
        while True:
            state = watcher.call("state")
            self.assertEqual(state["host"], 0)
            self.assertTrue(state["players"][0]["online"])
            if not state["players"][2]["online"]:
                break
            self.assertLess(time.monotonic(), deadline, "inactive seat stayed online")
            time.sleep(0.5)
        delegated = self.host.call("auto", dict(seq=self.host.call("state")["nextSeq"], seat=2))
        self.assertIn(delegated["game"]["votes"][2], before["game"]["moves"])
        restored = returning.call("state")
        self.assertEqual((restored["host"], restored["seat"], restored["game"]["seat"]), (0, 2, 2))
        self.assertTrue(restored["players"][2]["online"])
        self.assertEqual(restored["game"]["votes"], delegated["game"]["votes"])
        with self.assertRaisesRegex(Rejected, "^online$"):
            self.host.call("auto", dict(seq=delegated["nextSeq"], seat=2))

    def test_four_players_and_battle(self):
        for name in ("队友甲", "队友乙", "队友丙"):
            self.join(name)
        probe = self.new_client()
        with self.assertRaisesRegex(Rejected, "^room_full$"):
            probe.call("join", (self.bind, self.port, self.code, "第五人"))
        self.start(4)
        opening = self.host.call("state")
        with self.assertRaisesRegex(Rejected, "^online$"):
            self.host.call("auto", dict(seq=opening["nextSeq"], seat=1))
        dest = next(n["id"] for n in opening["game"]["nodes"] if n["key"] == "toll")
        self.assertIn(dest, opening["game"]["moves"])
        forged = action(self.party[1].call("state"), "move", index=dest)
        with self.assertRaisesRegex(Rejected, "^bad_action$"):
            self.party[1].call("act", dict(forged, seat=0))
        self.assertEqual(self.party[1].call("state")["seat"], 1)
        for i, client in enumerate(self.party):
            vote = action(client.call("state"), "move", index=dest)
            result = client.call("act", vote)["game"]
            self.assertEqual(result["revision"], i + 1)
            if i < 3:
                self.assertEqual((result["ap"], result["current"]), (10, opening["game"]["current"]))
                self.assertEqual(result["votes"], [dest] * (i + 1) + [-1] * (3 - i))
        self.assertEqual((result["ap"], result["current"]), (9, dest))
        guest = self.party[1]
        challenge = action(guest.call("state"), "interact", index=result["interactions"][0]["id"])
        guest.call("act", challenge)

        states = [client.call("state") for client in self.party]
        strikes, hands = [], []
        for i, state in enumerate(states):
            game = state["game"]
            self.assertEqual((game["phase"], game["seat"], game["enemies"][0]["hp"]), ("battle", i, 72))
            self.assertEqual((game["queue"], game["resolved"]), ([], None))
            self.assertNotIn("views", state)
            for player in game["players"] + state["players"]:
                self.assertFalse({"hand", "deck", "token"} & player.keys())
            indices = [c["id"] for c in game["hand"] if c["name"] == "打击" and c["legal"]][:2]
            self.assertEqual(len(indices), 2)
            strikes.append(indices)
            hands.append([(c["name"], c.get("acquired")) for c in game["hand"] if c["id"] not in indices])
            self.assertEqual((len(game["hand"]), game["players"][i]["energy"]), (5, 3))

        # Race four independent processes twice using the original hand.
        # Only the host can assign the order, which may differ from send order.
        order = {}
        before = states[0]["revision"]
        for batch in range(2):
            actions = [action(state, "play", index=strikes[i][batch], target=0)
                       for i, state in enumerate(states)]
            for client, play in zip(self.party, actions):
                play["seq"] += batch
                client.send("act", play)
            for i, client in enumerate(self.party):
                ack = client.receive()
                game = ack["game"]
                self.assertEqual(ack["nextSeq"], actions[i]["seq"] + 1)
                self.assertEqual(game["ticket"], states[i]["game"]["ticket"])
                self.assertEqual((game["enemies"][0]["hp"], game["resolved"]), (72, None))
                self.assertEqual([(p["handCount"], p["energy"]) for p in game["players"]], [(5, 3)] * 4)
                last = game["queue"][-1]
                self.assertEqual((last["seat"], last["index"]), (i, strikes[i][batch]))
                self.assertEqual((last["kind"], last["upgraded"], last["cost"], last["target"]),
                                 (0, False, 1, 0))
                self.assertTrue(all(c["index"] == -1 for c in game["queue"] if c["seat"] != i))
                order[last["id"]] = (i, strikes[i][batch] - batch)
            # A dropped acknowledgement must not reserve a second copy.
            retry = guest.call("act", actions[1])
            self.assertEqual(retry["revision"], before + (batch + 1) * 4)

        self.assertEqual(sorted(order), list(range(1, 9)))
        revision = before + 8
        deadline = time.monotonic() + 12
        health = [72]
        for number in range(1, 9):
            # Poll at desktop cadence. A revision change must deliver the
            # individual result even to a client who never played that card.
            while True:
                self.assertLess(time.monotonic(), deadline, "host stopped settling cards")
                current = self.host.call("state", {"since": revision})
                if not current.get("unchanged"):
                    break
                time.sleep(.06)
            revision += 1
            self.assertEqual(current["revision"], revision)
            game = current["game"]
            self.assertEqual(game["revision"], states[0]["game"]["revision"] + number)
            health.append(game["enemies"][0]["hp"])
            seat, index = order[number]
            card = game["resolved"]
            self.assertEqual((card["id"], card["seat"], card["ok"], card["reason"]), (number, seat, True, ""))
            self.assertEqual(card["index"], index if seat == 0 else -1)
            self.assertEqual([c["id"] for c in game["queue"]], list(range(number + 1, 9)))
            own = self.party[seat].call("state")["game"]["resolved"]
            self.assertEqual((own["id"], own["index"]), (number, index))
        self.assertEqual(health, [72, 66, 60, 54, 48, 42, 36, 30, 24])
        print(f"FIFO 8 plays, enemy HP {health}", flush=True)
        # Even after the hand and ticket change, resending the last seq is safe.
        self.assertEqual(guest.call("act", actions[1])["revision"], revision)
        for i, client in enumerate(self.party):
            game = client.call("state")["game"]
            self.assertEqual((game["enemies"][0]["hp"], game["queue"]), (24, []))
            self.assertEqual(game["revision"], states[i]["game"]["revision"] + 8)
            self.assertEqual([(c["name"], c.get("acquired")) for c in game["hand"]], hands[i])
            self.assertEqual([(p["handCount"], p["energy"]) for p in game["players"]], [(3, 1)] * 4)

        for i, client in enumerate(self.party):
            end = action(client.call("state"), "end")
            game = client.call("act", end)["game"]
            self.assertEqual(game["turn"], 1 if i < 3 else 2)
            if i < 3:
                self.assertEqual([p["hp"] for p in game["players"]], [80] * 4)
        self.party[3].call("act", end)
        for client in self.party:
            current = client.call("state")["game"]
            self.assertEqual((current["revision"], current["turn"]), (game["revision"], 2))
            self.assertEqual([p["hp"] for p in current["players"]], [72, 73, 80, 80])

        self.party[3].call("close")
        state = self.host.call("state")
        self.assertFalse(state["players"][3]["online"])
        with self.assertRaisesRegex(Rejected, "^already_started$"):
            probe.call("join", (self.bind, self.port, self.code, "替补"))
        with self.assertRaisesRegex(Rejected, "^host_required$"):
            guest.call("auto", dict(seq=guest.call("state")["nextSeq"], seat=3))
        auto = dict(seq=state["nextSeq"], seat=3)
        self.host.call("auto", auto)
        retry = self.host.call("auto", auto)
        self.assertEqual(retry["game"]["revision"], game["revision"] + 1)
        self.assertEqual(guest.call("state")["game"]["revision"], retry["game"]["revision"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("engine", type=Path)
    parser.add_argument("--bind", type=ipaddress.IPv4Address, default="127.0.0.1")
    parser.add_argument("--heartbeat", action="store_true",
                        help="also wait for a real heartbeat timeout, then resume the same seat")
    args = parser.parse_args()
    if not args.engine.is_file():
        parser.error("expected a path to deck_lan_engine or deck_coop_engine")
    if args.bind.is_unspecified or args.bind.is_multicast:
        parser.error("specify a single local IPv4 address")
    LanTest.bind = str(args.bind)
    LanTest.engine = args.engine.resolve()
    LanTest.heartbeat = args.heartbeat
    print(f"LAN acceptance on one machine, bind {LanTest.bind}", flush=True)
    unittest.main(argv=[sys.argv[0]], verbosity=2)
