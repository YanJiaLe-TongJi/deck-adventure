"""Play a Solver recording through the chapter window and compare every saved state."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import tempfile

from game_window import game_window


def run(game, region, seed, evidence):
    with tempfile.TemporaryDirectory(prefix="deck-gui-") as work:
        base = Path(work)
        env = dict(os.environ, LOCALAPPDATA=work)
        recording = base / "winning.act1"
        solver = game.with_name("deck_act1.exe")
        subprocess.run([solver, "solve", str(seed), region, recording], check=True)
        control = recording.read_text().splitlines()
        steps = [tuple(map(int, line.split())) for line in control[1:-1]]
        save = base / "DeckAdventure" / "chapter-v1.save"
        with game_window(game, evidence, ["--gui-test"], env=env) as w:
            w.observe(["ACT1 MENU"])
            if region == "docks":
                w.click(550, 245)
            if seed != 42:
                w.click(445, 177)
                for digit in str(seed):
                    w.key(ord(digit))
                w.key(13)
            w.screenshot("menu")
            w.click(466, 110)
            w.observe(["NEOW"])
            initial = save.read_text().splitlines()
            assert initial[0] == control[0], initial
            w.click(475, 343)
            w.observe(["ACT1 DECK"])
            w.click(247, 297)
            w.screenshot("relic")
            w.key(ord("D"))
            w.observe(["NEOW"])
            w.click(381, 276 - 46 - 52 * steps[0][1] + 22)
            w.observe(["ACT1 MAP"])
            assert save.read_text().splitlines()[-2] == control[1]
            w.screenshot("map")
            _, column, _, _ = steps[1]
            w.click(225 + column * 61, 43)
            w.observe(["ACT1 FIGHT"])
            assert save.read_text().splitlines()[-2] == control[2]
            w.screenshot("battle")
            w.key(ord("I"))
            w.observe(["ACT1 DECK"])
            w.key(ord("I"))
            w.observe(["ACT1 FIGHT"])
            if region == "grove":
                saved = save.read_bytes()
                w.key(27)
                w.key(ord("S"))
                w.observe(["replay="])
                w.key(ord("P"))
                for _ in range(len(steps) + 1):
                    if "ACT1 WON" in w.read():
                        break
                    w.key(32)
                w.observe(["ACT1 WON", f"replay={len(steps)}/{len(steps)}"])
                assert save.read_bytes() == saved, "Watching a win overwrote the live run"
                w.key(27)
                w.key(ord("C"))
                w.observe(["ACT1 FIGHT", "floor=2"])
        # Closing the actual game and restarting must preserve this exact fight.
        with game_window(game, evidence, ["--gui-test"], env=env) as w:
            w.observe(["ACT1 MENU"])
            w.click(480, 75)
            w.observe(["ACT1 FIGHT", "floor=2"])
            captured = set()
            for step, (kind, index, target, _) in enumerate(steps[2:], start=3):
                state = w.read()
                screen = state.split("ACT1 ")[1].split()[0]
                floor = int(re.search(r"floor=(\d+)", state)[1])
                if screen in {"EVENT", "REWARD", "REST", "SHOP", "TREASURE"} and screen not in captured:
                    w.screenshot(screen.lower())
                    captured.add(screen)
                if floor == 17 and "boss" not in captured:
                    w.screenshot("boss")
                    captured.add("boss")
                if kind == 0:
                    w.click(225 + index * 61, 43 + (floor - 1) * 16)
                elif kind == 1:
                    if index >= 6 and screen != "SHOP":
                        for _ in range(index // 6):
                            w.click(415, 40)
                    w.key(ord(str(index + 1 if screen == "SHOP" else index % 6 + 1)))
                elif kind == 2:
                    if target >= 0:
                        for _ in range(5):
                            if f"target={target} " in w.read():
                                break
                            w.key(9)
                        assert f"target={target} " in w.read(), (step, w.read())
                    if step == 3 and index < 5:
                        w.click(45 + index * 102, 75)
                    else:
                        w.key(ord(str((index + 1) % 10)))
                elif kind == 4:
                    if target >= 0:
                        for _ in range(5):
                            if f"target={target} " in w.read():
                                break
                            w.key(9)
                    w.key(ord("Q"))
                    w.key(ord(str(index + 1)))
                else:
                    w.key(32)
                actual = save.read_text().splitlines()[-2].split()
                assert actual[-1] == control[step].split()[-1], (step, actual, control[step], w.read())
            w.observe(["ACT1 WON", "floor=17"])
            w.screenshot("victory")
            print("GUI PASS", region, seed, len(steps), "steps, manual input, resume and victory")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("region", choices=["grove", "docks"])
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--evidence", type=Path)
    args = parser.parse_args()
    run(args.game.resolve(), args.region, args.seed, args.evidence)
