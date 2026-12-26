"""Run python -B coop/lan/projection/check_replays.py <deck_lan_engine> <read_test>."""

import json
from pathlib import Path
import re
import subprocess
import sys


def campaign(engine, reader, count, seed, chapter):
    frames = bytearray()
    with subprocess.Popen([str(engine)], stdin=subprocess.PIPE, stdout=subprocess.PIPE) as child:
        def request(command):
            child.stdin.write((command + "\n").encode())
            child.stdin.flush()
            frame = child.stdout.readline()
            reply = json.loads(frame)
            if not reply.get("ok"):
                raise ValueError(command, reply)
            frames.extend(frame)
            return reply["views"][0]

        game = request(f"start {count} {seed} {chapter}")
        for _ in range(720):
            phase = game["phase"]
            if phase in ("won", "lost"):
                break
            for i, player in enumerate(game["players"]):
                if phase == "battle" and (player["down"] or player["ended"]):
                    continue
                if phase == "map" and game["votes"][i] >= 0:
                    continue
                if phase == "choice" and player["ready"]:
                    continue
                game = request(f"act {i} auto -1 -1 -1 -1")
                break
            else:
                raise ValueError("No available seat", phase)
        else:
            raise TimeoutError("Campaign did not complete")
    report = subprocess.check_output([str(reader)], input=frames, timeout=60).decode("utf-8")
    print(f"Chapter {chapter}, {count} players, seed {seed}, {phase}: {report.strip()}", flush=True)
    return tuple(map(int, re.findall(r"\d+", report)))


if __name__ == "__main__":
    engine_path, reader_path = map(Path, sys.argv[1:])
    totals = [0, 0, 0]
    for start in (1, 2, 3):
        for seats in (2, 3, 4):
            for initial in (1, 3, 42):
                values = campaign(engine_path.resolve(), reader_path.resolve(), seats, initial, start)
                totals = [x + y for x, y in zip(totals, values)]
    print("{} snapshots, {} battle views, {} reward views".format(*totals))
