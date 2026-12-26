"""Headless integration. Drives the same private snapshots used by the web UI."""
import json
import subprocess
import sys


def check(ok, msg):
    if not ok:
        raise AssertionError(msg)


def test(exe, count, chapter):
    with subprocess.Popen([exe], text=True, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                          encoding="utf-8") as child:
        def send(record, fail=None):
            child.stdin.write(record + "\n")
            child.stdin.flush()
            reply = json.loads(child.stdout.readline())
            if fail:
                check(not reply["ok"] and reply["reason"] == fail, reply.get("error", fail))
                return
            check(reply["ok"], reply.get("error", record))
            states = reply["views"]
            check(len(states) == count, "wrong number of snapshots")
            common = ("revision", "chapter", "phase", "current", "ap", "votes", "players",
                      "enemies", "turn", "nodes", "edges")
            for seat, s in enumerate(states):
                check(s["seat"] == seat and all(s[k] == states[0][k] for k in common), "diverged")
                check(len(s["hand"]) == s["players"][seat]["handCount"], "hand")
                check(len(s.get("draw", [])) == s["drawCount"], "draw pile")
                check(len(s.get("discard", [])) == s["discardCount"], "discard pile")
                check(not any("hand" in p or "deck" in p for p in s["players"]), "hand leak")
            return states

        send("start 5 42 1", "protocol")
        states = send(f"start {count} 42 {chapter}")
        old = states[0]
        check(old["phase"] == "map" and old["ap"] == 10, "opening")
        check(len(old["nodes"]) == (26 if chapter == 3 else 25), "chapter")
        send("act 4 move 1 -1 -1 1", "seat")
        send("act 0 move 2147483647 -1 -1 1", "illegal")
        dest = old["moves"][0]
        # These commands were decided concurrently from the same map.
        accepted = [f"act {i} move {dest} -1 -1 {s['ticket']}" for i, s in enumerate(states)]
        for i, vote in enumerate(accepted):
            states = send(vote)
            first = states[0]
            if i < count - 1:
                check(first["current"] == old["current"] and first["ap"] == old["ap"], "early move")
            send(vote, "stale")
        check(states[0]["current"] == dest and states[0]["ap"] == old["ap"] - 1, "party charge")
        # Every command below uses the seat's latest ticket. Old commands
        # from the previous turn/phase must not spend new cards.
        def action(i, kind, index=-1, target=-1, ally=-1):
            return f"act {i} {kind} {index} {target} {ally} {states[i]['ticket']}"

        for _ in range(40):
            s = states[0]
            if s["phase"] == "battle":
                break
            if s["phase"] == "choice":
                i = next(i for i, p in enumerate(s["players"]) if not p["ready"])
            elif s["interactions"]:
                states = send(action(0, "interact", s["interactions"][0]["id"]))
                continue
            else:
                i = next(i for i, v in enumerate(s["votes"]) if v < 0)
            states = send(action(i, "auto"))
        check(states[0]["phase"] == "battle", "must enter combat")
        opening = states
        submissions = []
        for i, s in enumerate(states):
            target = next(e["id"] for e in s["enemies"] if e["selectable"])
            card = next(c for c in s["hand"] if c["legal"])
            submissions.append(action(i, "play", card["id"], target if card["aim"] == "enemy" else -1))
        for i, cmd in enumerate(submissions):
            states = send(cmd)
            send(cmd, "stale")
            check(states[i]["ticket"] != opening[i]["ticket"], "missing ticket update")
            for j in range(i + 1, count):
                check(states[j]["hand"] == opening[j]["hand"], "wrong owner")
        old_turn = states[0]["turn"]
        for i in range(count):
            end = action(i, "end")
            states = send(end)
            send(end, "stale")
            check(states[0]["turn"] == old_turn + int(i == count - 1), "enemy acted early or twice")
            if i < count - 1:
                send(action(i, "play", 0, 0), "illegal")
        child.stdin.close()
        check(child.wait(timeout=10) == 0, "unclean exit")
        print(f"OK chapter {chapter} / {count} seats / simultaneous commands")


if __name__ == "__main__":
    for size in (2, 3, 4):
        for act in (1, 2, 3):
            test(sys.argv[1], size, act)
