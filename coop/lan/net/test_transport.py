"""Run python -B -m unittest coop.lan.net.test_transport from the project root."""

import os
from pathlib import Path
import socket
import struct
import time
import unittest
from unittest.mock import patch

from coop.lan.net import Guest, Host, VERSION, local_ip, transport
from coop.lan.net.plays import BURST_LIMIT, FIRST_WAIT, PLAY_INTERVAL
from coop.server.room import HEARTBEAT, IDLE_TTL, LOBBY_GRACE, Fault


IP = "127.0.0.1"
ENGINE = Path(os.getenv("DECK_COOP_ENGINE", "out/coop/static/deck_coop_engine.exe"))


class TransportTest(unittest.TestCase):
    def setUp(self):
        self.host = Host(IP, 0, "房主", ENGINE)
        self.addCleanup(self.host.close)

    def join(self, name="队友"):
        peer = Guest(IP, self.host.port, self.host.code.lower(), name)
        self.addCleanup(peer.close)
        return peer

    def rejected(self, reason, peer, op, data=None):
        with self.assertRaises(Fault) as error:
            peer.call(op, data)
        self.assertEqual(error.exception.payload["reason"], reason)
        return error.exception.payload

    def test_listener_and_frame_boundaries(self):
        self.assertTrue(all(map(local_ip, [IP, "10.0.0.1", "192.168.2.3", "172.16.23.4"])))
        self.assertFalse(any(map(local_ip, ["0.0.0.0", "203.0.113.7", "172.32.0.1", "example.org"])))
        with self.assertRaises(OSError):
            Host(IP, self.host.port, "另一房主", ENGINE)
        for raw, reason in (
            (struct.pack("!I", 4097), "too_large"),
            (struct.pack("!I", 2) + b"[]", "bad_frame"),
            (transport._encode({"version": VERSION + 1}, 4096), "version_mismatch"),
        ):
            with socket.create_connection((IP, self.host.port), 2) as sock:
                sock.sendall(raw)
                self.assertEqual(transport._receive(sock, 4096, 2)["reason"], reason)
        self.assertEqual(len(self.host.call("state")["players"]), 1)

    def test_only_local_owner_even_if_ui_pauses(self):
        guest = self.join()
        host_auth = {"token": self.host.call("state")["token"]}
        room = self.host._room
        with room.lock:
            room.seats[0].last_seen = room.touched = time.monotonic() - IDLE_TTL - 1
        view = guest.call("state", host_auth)
        self.assertEqual((view["host"], view["seat"], view["players"][0]["online"]), (0, 1, True))
        self.assertNotEqual(view["token"], host_auth["token"])
        self.rejected("host_required", guest, "start", host_auth)
        self.rejected("host_required", guest, "auto", host_auth)
        self.rejected("not_found", guest, "create")

    def test_lobby_reindex_and_expiry(self):
        first, second = self.join("甲"), self.join("乙")
        token = second.call("state")["token"]
        first._sock.shutdown(socket.SHUT_RDWR)
        first.close()
        self.assertEqual(second.call("state")["seat"], 1)
        self.assertEqual(second.call("state")["token"], token)
        room = self.host._room
        with room.lock:
            room.seats[1].last_seen -= LOBBY_GRACE + 1
        self.rejected("invalid_token", second, "state")
        replacement = self.join("乙")
        self.assertNotEqual(replacement.call("state")["token"], token)
        self.rejected("invalid_token", second, "state")

    def test_lost_join_and_action_replies(self):
        receive = transport._receive
        lost = set()

        def discard_first(sock, limit, timeout):
            message = receive(sock, limit, timeout)
            if limit == transport._RESPONSE and message["revision"] not in lost:
                lost.add(message["revision"])
                raise ConnectionResetError("模拟房主已确认动作但应答丢失")
            return message

        with patch.object(transport, "_receive", discard_first):
            guest = self.join()
            self.assertEqual(len(self.host.call("state")["players"]), 2)
            start = self.host.call("start", {"seed": 42})
            move = dict(seq=1, action=dict(kind="move", index=start["game"]["moves"][0], ticket=1))
            ack = guest.call("act", move)
        self.assertEqual(len(lost), 2)
        self.assertEqual((ack["game"]["revision"], ack["nextSeq"]), (1, 2))
        self.assertEqual(guest.call("act", move), ack)
        self.assertEqual(self.rejected("stale", guest, "act", dict(move, seq=2))["nextSeq"], 2)
        self.assertEqual(self.rejected("stale_seq", guest, "act", dict(move, seq=3))["nextSeq"], 2)

    def test_lost_play_ack_and_reconnect_after_hit(self):
        guest = self.join()
        game = self.host.call("start", {"seed": 42})["game"]
        dest = next(n["id"] for n in game["nodes"] if n["key"] == "toll")
        for peer in (self.host, guest):
            peer.call("act", dict(seq=1, action=dict(kind="move", index=dest, ticket=1)))
        self.host.call("act", dict(seq=2, action=dict(kind="interact", index=-1, ticket=3)))
        before = guest.call("state")
        play = dict(seq=2, action=dict(kind="play", index=0, target=0, ticket=before["game"]["ticket"]))
        receive = transport._receive
        lost = []

        def drop_first_ack(sock, limit, timeout):
            message = receive(sock, limit, timeout)
            if limit == transport._RESPONSE and not lost:
                lost.append(message)
                raise ConnectionResetError("模拟入队回执丢失")
            return message

        with patch.object(transport, "_receive", drop_first_ack):
            queued = guest.call("act", play)
        self.assertEqual(len(lost), 1)
        self.assertEqual(queued["revision"], before["revision"] + 1)
        self.assertEqual(len(queued["game"]["queue"]), 1)
        guest._sock.shutdown(socket.SHUT_RDWR)
        room = self.host._room
        with room.lock:
            room.refresh(room.plays.due)
        after = guest.call("act", play)
        self.assertEqual((after["nextSeq"], after["revision"]), (3, queued["revision"] + 1))
        self.assertEqual(after["game"]["enemies"][0]["hp"], before["game"]["enemies"][0]["hp"] - 6)
        self.assertEqual((after["game"]["queue"], after["game"]["resolved"]["id"]), ([], 1))
        self.assertEqual(after["token"], before["token"])

    def test_dropout_delegation_and_reconnect(self):
        guest = self.join()
        self.host.call("start", {"seed": 42})
        before = guest.call("state")
        self.assertTrue(guest.call("state", {"since": before["revision"]})["unchanged"])
        guest._sock.shutdown(socket.SHUT_RDWR)
        room = self.host._room
        with room.lock:
            room.seats[1].last_seen -= HEARTBEAT + 1
        self.assertFalse(self.host.call("state")["players"][1]["online"])
        acted = self.host.call("auto", dict(seat=1, seq=1))
        after = guest.call("state", {"since": before["revision"]})
        self.assertTrue(after["players"][1]["online"])
        self.assertEqual((after["seat"], after["token"]), (1, before["token"]))
        self.assertEqual(after["game"]["votes"], acted["game"]["votes"])
        self.rejected("online", self.host, "auto", dict(seat=1, seq=2))

    def test_shutdown_with_waiting_connections(self):
        guests = [self.join(str(i)) for i in range(3)]
        with socket.create_connection((IP, self.host.port), 2) as sock:
            sock.sendall(b"\x00")
            start = time.monotonic()
            self.host.close()
            self.assertLess(time.monotonic() - start, 2)
        replacement = Host(IP, self.host.port, "新房主", ENGINE)
        self.addCleanup(replacement.close)
        for guest in guests:
            self.rejected("room_not_found", guest, "state")
            guest.close()
        self.assertEqual(len(replacement.call("state")["players"]), 1)


class PlayQueueTest(unittest.TestCase):
    """Drive the real rules child with deterministic poll times, without sleeps."""

    def setUp(self):
        self.room = transport._LanRoom("P1", [os.fspath(ENGINE)])
        self.addCleanup(self.room.close)
        self.now = time.monotonic() + 60
        for name in ("P2", "P3", "P4"):
            self.room.dispatch("join", {"name": name}, self.now)
        self.call(0, "start", seed=42)
        for seat in range(4):
            self.act(seat, "move", 5)
        self.act(1, "interact")

    def call(self, seat, op="state", **data):
        data["token"] = self.room.seats[seat].token
        return self.room.dispatch(op, data, self.now)

    def act(self, seat, kind="play", index=-1, target=-1, **overrides):
        action = dict(kind=kind, index=index, target=target, ticket=self.room.views[seat]["ticket"])
        action.update(overrides)
        return self.call(seat, "act", seq=self.room.seats[seat].seq + 1, action=action)

    def settle(self):
        self.now = self.room.plays.due
        return self.call(0)["game"]

    def test_reservations_validation_and_snapshot_isolation(self):
        original = self.call(0)
        original["game"]["hand"][0]["name"] = "改写本地副本"
        for fields, reason in (({"target": 19}, "illegal"), ({"ally": 1}, "illegal"),
                               ({"ticket": 0}, "stale"), ({"index": -1}, "illegal")):
            with self.assertRaises(Fault) as exc:
                self.act(0, **dict({"index": 0, "target": 0}, **fields))
            self.assertEqual(exc.exception.payload["reason"], reason)
        first = self.act(0, index=0, target=0)
        self.assertEqual(first["game"]["queue"][0]["name"], "打击")
        self.assertEqual(first["revision"], original["revision"] + 1)
        both = self.act(0, index=1, target=0)
        for kind, index, reason in (("play", 0, "already_queued"), ("play", 2, "insufficient_energy"),
                                    ("end", -1, "queue_busy"), ("potion", 0, "queue_busy")):
            with self.assertRaises(Fault) as exc:
                self.act(0, kind, index, 0)
            self.assertEqual(exc.exception.payload["reason"], reason)
            self.assertEqual(exc.exception.payload["nextSeq"], both["nextSeq"])
        self.assertTrue(self.call(0, since=both["revision"])["unchanged"])
        self.assertEqual(self.settle()["queue"][0]["index"], 0)
        self.assertEqual(both["game"]["queue"][1]["index"], 1)
        self.assertEqual(both["game"]["enemies"][0]["hp"], 72)
        self.assertIsNone(both["game"]["resolved"])
        self.room._stop_worker()  # Recover only committed C++ history.
        hit = self.settle()
        self.assertEqual((hit["players"][0]["energy"], hit["enemies"][0]["hp"]), (0, 58))
        self.assertEqual(hit["resolved"]["index"], 0)
        self.assertEqual(hit["resolved"]["name"], "痛击")

    def test_burst_cap_single_step_and_no_starvation(self):
        start = self.now
        self.act(0, index=0, target=0)
        self.assertAlmostEqual(self.room.plays.due, start + FIRST_WAIT)
        self.now += .6
        self.act(0, index=2, target=0)
        self.now += .6
        self.act(1, index=0, target=0)
        self.assertAlmostEqual(self.room.plays.due, start + BURST_LIMIT)
        self.now += 5  # Even a long stall cannot collapse several hits together.
        game = self.call(0)["game"]
        self.assertEqual([p["id"] for p in game["queue"]], [2, 3])
        deadline = self.now + PLAY_INTERVAL
        self.assertAlmostEqual(self.room.plays.due, deadline)
        for seat in range(4):
            self.assertEqual(self.call(seat)["game"]["resolved"]["id"], 1)
        self.now += .1
        self.act(2, index=2, target=0)
        self.assertAlmostEqual(self.room.plays.due, deadline)
        self.assertEqual(self.settle()["resolved"]["id"], 2)

    def test_stale_ticket_changed_copy_and_forced_discard(self):
        self.act(0, index=0, target=0)
        self.act(0, index=2, target=0)
        queue = self.room.plays
        play = queue.pending[0]
        game = self.call(0)["game"]
        with self.assertRaises(Fault):
            play.checked_command(dict(game, ticket=game["ticket"] + 1))
        # Even an identical-looking replacement is not the submitted copy.
        game["hand"][0]["acquired"] = 999
        with self.assertRaises(Fault):
            play.checked_command(game)
        # Simulate a C++ result that consumed all other cards (Fiend Fire).
        game["hand"].clear()
        game["ticket"] += 1
        queue.finish(game, self.now, "")
        queue.publish(game)
        self.assertEqual(game["queue"][0]["index"], -1)
        with self.assertRaises(Fault):
            queue.pending[0].checked_command(game)

    def test_x_cost_reserves_all_remaining_energy(self):
        game = self.call(0)["game"]
        queue = self.room.plays
        game["hand"][2].update(cost=-1, aim="all", name="旋风斩", kind=17)
        queue.enqueue(game, 0, 0, -1, game["ticket"], self.now)
        queue.enqueue(game, 2, -1, -1, game["ticket"], self.now)
        with self.assertRaises(Fault) as exc:
            queue.enqueue(game, 3, 0, -1, game["ticket"], self.now)
        self.assertEqual(exc.exception.payload["reason"], "insufficient_energy")
        queue.finish(dict(game, turn=game["turn"] + 1), self.now, "")
        self.assertFalse(queue.pending)

    def test_dead_target_is_skipped_and_victory_clears_pending_cards(self):
        def strikes(seats, target):
            for seat in seats:
                hand = self.room.views[seat]["hand"]
                for index in [c["id"] for c in hand if c["name"] == "打击"][:2]:
                    self.act(seat, index=index, target=target)

        def drain_and_end():
            while self.room.plays.pending:
                self.settle()
            for seat in range(4):
                self.act(seat, "end")

        strikes(range(4), 0)
        drain_and_end()
        strikes(range(2), 0)
        self.act(2, index=0, target=0)  # Earlier strikes will have killed this target.
        self.act(2, index=1, target=1)  # The same hand's next index must stay put.
        for index in (1, 2, 3):
            self.act(3, index=index, target=1)
        for _ in range(4):
            self.settle()
        before = self.call(2)
        self.now = self.room.plays.due
        skipped = self.call(2, since=before["revision"])
        game = skipped["game"]
        self.assertEqual(skipped["revision"], before["revision"] + 1)
        self.assertEqual(game["revision"], before["game"]["revision"])
        self.assertEqual(game["hand"], before["game"]["hand"])
        self.assertFalse(game["resolved"]["ok"])
        self.assertTrue(game["resolved"]["reason"])
        self.assertEqual((game["queue"][0]["index"], game["players"][2]["energy"]), (1, 3))
        self.assertEqual(self.settle()["enemies"][1]["hp"], 67)
        self.act(2, index=0, target=1)
        drain_and_end()
        strikes(range(4), 1)
        for _ in range(3):
            self.settle()
        self.assertGreater(len(self.room.plays.pending), 1)
        won = self.settle()
        self.assertEqual((won["phase"], won["screen"], won["queue"]), ("choice", "战利品", []))
        self.assertTrue(won["resolved"]["ok"])
        self.now += 10
        self.assertEqual(self.call(0)["game"], won)
